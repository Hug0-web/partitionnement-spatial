/*
 * Banc de mesures.
 *
 * Chaque mesure est répétée jusqu'à durer au moins 10 ms, puis divisée
 * par le nombre de répétitions : les opérations très courtes restent
 * mesurables. On fait 3 séries et on garde la plus rapide.
 *
 * Piège évité : rejouer des milliers de fois exactement les mêmes données
 * rend les petites tailles jusqu'à 3,6 fois trop rapides (le processeur
 * apprend la suite des branchements et garde tout en cache ; mesuré pour
 * la construction du kd-tree à 500 objets). La construction et les
 * collisions sont donc mesurées sur 8 variantes de la scène (la scène de
 * départ déplacée de 0 à 7 pas), prises à tour de rôle, comme les images
 * successives d'un jeu. Les requêtes sont centrées sur des objets tirés au hasard,
 * comme un personnage qui cherche ce qui l'entoure :
 *   zone rectangulaire 20 × 20, zone circulaire de rayon 10, k = 10.
 */
#include "bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "algos.h"
#include "grille.h"
#include "kdtree.h"
#include "monde.h"
#include "parallele.h"

#define DUREE_MIN_MS   10.0
#define NB_SERIES      3
#define NB_VARIANTES   8
#define NB_REQUETES    1000
#define ZONE_COTE      20.0f
#define CERCLE_RAYON   10.0f
#define K_VOISINS      10

typedef struct {
    double construction_ms, rect_us, cercle_us, kppv_us, paires_ms, maj_ms;
    double resultats_rect;     /* nombre moyen d'objets par zone rectangulaire */
    size_t memoire, nb_paires;
} Mesure;

/* Centres des requêtes : des objets tirés au hasard. */
static void centres_requetes(const Monde *m, uint32_t graine, float *cx, float *cy)
{
    alea_graine(graine ^ 0x9e3779b9u);
    for (int q = 0; q < NB_REQUETES; q++) {
        int i = m->n > 0 ? (int)(alea() % (uint32_t)m->n) : 0;
        cx[q] = m->n > 0 ? m->obj[i].x : 0;
        cy[q] = m->n > 0 ? m->obj[i].y : 0;
    }
}

/* Remet dans m la variante numéro v de la scène de départ. */
static void preparer_variante(Monde *m, const Objet *depart, int v)
{
    memcpy(m->obj, depart, (size_t)m->n * sizeof *depart);
    for (int pas = 0; pas < v % NB_VARIANTES; pas++) monde_deplacer(m);
}

static double min2(double a, double b)
{
    return a < b ? a : b;
}

static void mesurer(const Algo *a, const Scenario *sc, Mesure *r)
{
    Monde m;
    monde_generer(&m, sc);
    static float cx[NB_REQUETES], cy[NB_REQUETES];
    centres_requetes(&m, sc->graine, cx, cy);
    ListeInt l = {0};
    ListePaires p = {0};
    int ids[K_VOISINS];
    float d2[K_VOISINS];
    double t0, total;
    int reps;
    Objet *depart = xmalloc((size_t)(m.n > 0 ? m.n : 1) * sizeof *depart);
    memcpy(depart, m.obj, (size_t)m.n * sizeof *depart);
    void *s = a->construire(&m);
    r->memoire = a->memoire(s);
    r->construction_ms = r->rect_us = r->cercle_us = r->kppv_us = r->paires_ms = r->maj_ms = INFINITY;

    /* Chaque mesure est faite en NB_SERIES séries ; on garde la plus
     * rapide, la moins perturbée par le reste du système. */
    for (int serie = 0; serie < NB_SERIES; serie++) {
        /* Construction (la libération n'est pas chronométrée). */
        total = 0;
        reps = 0;
        do {
            preparer_variante(&m, depart, reps);
            t0 = chrono_ms();
            void *tmp = a->construire(&m);
            total += chrono_ms() - t0;
            a->liberer(tmp);
            reps++;
        } while (total < DUREE_MIN_MS && reps < 100000);
        r->construction_ms = min2(r->construction_ms, total / reps);
        preparer_variante(&m, depart, 0);   /* les requêtes portent sur la scène de départ */

        /* Zones rectangulaires. */
        size_t nb_res = 0;
        reps = 0;
        t0 = chrono_ms();
        do {
            nb_res = 0;
            for (int q = 0; q < NB_REQUETES; q++) {
                Rect z = { cx[q] - ZONE_COTE / 2, cy[q] - ZONE_COTE / 2,
                           cx[q] + ZONE_COTE / 2, cy[q] + ZONE_COTE / 2 };
                l.n = 0;
                a->requete_rect(s, &m, z, &l);
                nb_res += l.n;
            }
            reps++;
        } while (chrono_ms() - t0 < DUREE_MIN_MS);
        r->rect_us = min2(r->rect_us, (chrono_ms() - t0) * 1000.0 / ((double)reps * NB_REQUETES));
        r->resultats_rect = (double)nb_res / NB_REQUETES;

        /* Zones circulaires. */
        reps = 0;
        t0 = chrono_ms();
        do {
            for (int q = 0; q < NB_REQUETES; q++) {
                l.n = 0;
                a->requete_cercle(s, &m, cx[q], cy[q], CERCLE_RAYON, &l);
            }
            reps++;
        } while (chrono_ms() - t0 < DUREE_MIN_MS);
        r->cercle_us = min2(r->cercle_us, (chrono_ms() - t0) * 1000.0 / ((double)reps * NB_REQUETES));

        /* k plus proches voisins (le point de requête est un objet : il
         * fait partie de ses propres voisins, comme pour la force brute). */
        reps = 0;
        t0 = chrono_ms();
        do {
            for (int q = 0; q < NB_REQUETES; q++) a->kppv(s, &m, cx[q], cy[q], K_VOISINS, ids, d2);
            reps++;
        } while (chrono_ms() - t0 < DUREE_MIN_MS);
        r->kppv_us = min2(r->kppv_us, (chrono_ms() - t0) * 1000.0 / ((double)reps * NB_REQUETES));

        /* Toutes les paires en collision, sur les variantes à tour de rôle
         * (chaque variante a sa structure, construite hors chronomètre). */
        total = 0;
        reps = 0;
        do {
            preparer_variante(&m, depart, reps);
            void *tmp = a->construire(&m);
            p.n = 0;
            t0 = chrono_ms();
            a->paires(tmp, &m, 0, 1, &p);
            total += chrono_ms() - t0;
            a->liberer(tmp);
            if (reps % NB_VARIANTES == 0) r->nb_paires = p.n;   /* scène de départ */
            reps++;
        } while (total < DUREE_MIN_MS);
        r->paires_ms = min2(r->paires_ms, total / reps);
        preparer_variante(&m, depart, 0);
    }

    /* Mise à jour après un pas de simulation (le déplacement lui-même
     * n'est pas chronométré). En dernier : elle modifie la scène. */
    for (int serie = 0; serie < NB_SERIES; serie++) {
        total = 0;
        reps = 0;
        do {
            monde_deplacer(&m);
            t0 = chrono_ms();
            a->mettre_a_jour(s, &m);
            total += chrono_ms() - t0;
            reps++;
        } while (total < DUREE_MIN_MS && reps < 200);
        r->maj_ms = min2(r->maj_ms, total / reps);
    }

    a->liberer(s);
    free(depart);
    liste_liberer(&l);
    paires_liberer(&p);
    monde_liberer(&m);
}

static FILE *ouvrir_csv(const char *chemin, const char *entete)
{
    FILE *f = fopen(chemin, "w");
    if (f == NULL) {
        fprintf(stderr, "Impossible d'écrire %s\n", chemin);
        exit(1);
    }
    fprintf(f, "%s\n", entete);
    return f;
}

void bench_principal(void)
{
    static const int tailles_n[] = { 500, 1000, 2000, 5000, 10000, 20000, 50000 };
    const int nb_tailles = (int)(sizeof tailles_n / sizeof tailles_n[0]);
    FILE *csv = ouvrir_csv("resultats/mesures.csv",
                           "repartition,tailles,n,algo,construction_ms,rect_us,cercle_us,kppv_us,"
                           "paires_ms,maj_ms,memoire_ko,nb_paires,resultats_rect");

    for (int rep = 0; rep < 2; rep++) {
        for (int t = 0; t < 2; t++) {
            printf("\n=== Répartition %s, tailles %s ===\n",
                   nom_repartition((Repartition)rep), nom_tailles((Tailles)t));
            printf("%7s  %-19s %11s %9s %9s %9s %11s %9s %10s %8s\n", "n", "algorithme",
                   "constr(ms)", "rect(µs)", "cercle(µs)", "kppv(µs)", "paires(ms)",
                   "maj(ms)", "mém.(Ko)", "paires");
            for (int ti = 0; ti < nb_tailles; ti++) {
                Scenario sc = { tailles_n[ti], (Repartition)rep, (Tailles)t, 0.5f,
                                1000u + (uint32_t)(ti * 4 + rep * 2 + t), 1.0f };
                size_t nb_paires_ref = 0;
                for (int a = 0; a < NB_ALGOS; a++) {
                    Mesure r;
                    mesurer(TOUS_LES_ALGOS[a], &sc, &r);
                    if (a == 0) nb_paires_ref = r.nb_paires;
                    printf("%7d  %-19s %11.4f %9.3f %9.3f %9.3f %11.3f %9.4f %10.1f %8zu%s\n",
                           sc.n, TOUS_LES_ALGOS[a]->nom, r.construction_ms, r.rect_us,
                           r.cercle_us, r.kppv_us, r.paires_ms, r.maj_ms, r.memoire / 1024.0,
                           r.nb_paires, r.nb_paires != nb_paires_ref ? "  (DIFFÉRENT !)" : "");
                    fprintf(csv, "%s,%s,%d,%s,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.3f,%zu,%.3f\n",
                            nom_repartition(sc.repart), nom_tailles(sc.tailles), sc.n,
                            TOUS_LES_ALGOS[a]->nom, r.construction_ms, r.rect_us, r.cercle_us,
                            r.kppv_us, r.paires_ms, r.maj_ms, r.memoire / 1024.0,
                            r.nb_paires, r.resultats_rect);
                    fflush(stdout);
                }
            }
        }
    }
    fclose(csv);
    printf("\nRésultats écrits dans resultats/mesures.csv\n");
}

void bench_dynamique(void)
{
    enum { NB_PAS = 300, N_DYN = 10000 };
    FILE *csv = ouvrir_csv("resultats/dynamique.csv",
                           "repartition,tailles,algo,pas,maj_ms,paires_ms,nb_paires");
    static const struct { Repartition r; Tailles t; } scenes[] = {
        { REPART_UNIFORME, TAILLE_HOMOGENE }, { REPART_AMAS, TAILLE_VARIABLE }
    };

    for (int sci = 0; sci < 2; sci++) {
        Scenario sc = { N_DYN, scenes[sci].r, scenes[sci].t, 0.5f, 2024u, 1.0f };
        printf("\n=== Scène dynamique : %d objets, %s, %s, %d pas (vitesse max 0,5 par pas) ===\n",
               sc.n, nom_repartition(sc.repart), nom_tailles(sc.tailles), NB_PAS);
        printf("La force brute n'est pas incluse : %d objets demandent environ 5·10⁷ tests par pas.\n", N_DYN);
        printf("%-19s %13s %13s %15s %15s %13s %10s\n", "algorithme", "maj (ms)", "paires (ms)",
               "paires pas 1-10", "pas 291-300", "total/pas", "reconstr.");
        /* On saute la force brute (indice 0). */
        for (int a = 1; a < NB_ALGOS; a++) {
            const Algo *al = TOUS_LES_ALGOS[a];
            Monde m;
            monde_generer(&m, &sc);
            void *s = al->construire(&m);
            ListePaires p = {0};
            double somme_maj = 0, somme_paires = 0, debut = 0, fin = 0;
            for (int pas = 1; pas <= NB_PAS; pas++) {
                monde_deplacer(&m);
                double t0 = chrono_ms();
                al->mettre_a_jour(s, &m);
                double t1 = chrono_ms();
                p.n = 0;
                al->paires(s, &m, 0, 1, &p);
                double t2 = chrono_ms();
                somme_maj += t1 - t0;
                somme_paires += t2 - t1;
                if (pas <= 10) debut += t2 - t1;
                if (pas > NB_PAS - 10) fin += t2 - t1;
                fprintf(csv, "%s,%s,%s,%d,%.6f,%.6f,%zu\n", nom_repartition(sc.repart),
                        nom_tailles(sc.tailles), al->nom, pas, t1 - t0, t2 - t1, p.n);
            }
            char reconstr[16] = "";
            if (al == &ALGO_KDTREE_HYBRIDE)
                snprintf(reconstr, sizeof reconstr, "%d", ((const KdTree *)s)->nb_reconstructions);
            if (al == &ALGO_KDTREE_RECONSTRUIT) snprintf(reconstr, sizeof reconstr, "%d", NB_PAS);
            printf("%-19s %13.3f %13.3f %15.3f %15.3f %13.3f %10s\n", al->nom, somme_maj / NB_PAS,
                   somme_paires / NB_PAS, debut / 10, fin / 10, (somme_maj + somme_paires) / NB_PAS,
                   reconstr);
            fflush(stdout);
            al->liberer(s);
            paires_liberer(&p);
            monde_liberer(&m);
        }
    }
    fclose(csv);
    printf("\nRésultats écrits dans resultats/dynamique.csv\n");

    /* Seuil du kd-tree hybride : on reconstruit quand la somme des aires
     * des feuilles dépasse seuil × celle de la dernière construction. */
    static const float seuils[] = { 1.05f, 1.1f, 1.25f, 1.5f, 2.0f, 3.0f, 5.0f };
    const int nb_seuils = (int)(sizeof seuils / sizeof seuils[0]);
    csv = ouvrir_csv("resultats/seuil_hybride.csv",
                     "repartition,tailles,seuil,total_ms_par_pas,reconstructions");
    for (int sci = 0; sci < 2; sci++) {
        Scenario sc = { N_DYN, scenes[sci].r, scenes[sci].t, 0.5f, 2024u, 1.0f };
        printf("\n=== kd-tree hybride, seuil de reconstruction : %d objets, %s, %s, %d pas ===\n",
               sc.n, nom_repartition(sc.repart), nom_tailles(sc.tailles), NB_PAS);
        printf("%8s %22s %16s\n", "seuil", "maj + paires (ms/pas)", "reconstructions");
        for (int si = 0; si < nb_seuils; si++) {
            kdtree_fixer_seuil(seuils[si]);
            Monde m;
            monde_generer(&m, &sc);
            void *s = ALGO_KDTREE_HYBRIDE.construire(&m);
            ListePaires p = {0};
            double total = 0;
            for (int pas = 1; pas <= NB_PAS; pas++) {
                monde_deplacer(&m);
                double t0 = chrono_ms();
                ALGO_KDTREE_HYBRIDE.mettre_a_jour(s, &m);
                p.n = 0;
                ALGO_KDTREE_HYBRIDE.paires(s, &m, 0, 1, &p);
                total += chrono_ms() - t0;
            }
            int nb_rec = ((const KdTree *)s)->nb_reconstructions;
            printf("%8.2f %22.3f %16d\n", seuils[si], total / NB_PAS, nb_rec);
            fprintf(csv, "%s,%s,%.2f,%.6f,%d\n", nom_repartition(sc.repart), nom_tailles(sc.tailles),
                    seuils[si], total / NB_PAS, nb_rec);
            fflush(stdout);
            ALGO_KDTREE_HYBRIDE.liberer(s);
            paires_liberer(&p);
            monde_liberer(&m);
        }
    }
    kdtree_fixer_seuil(1.5f);
    fclose(csv);
    printf("\nRésultats écrits dans resultats/seuil_hybride.csv\n");
}

void bench_grille(void)
{
    static const float tailles_c[] = { 1, 2, 3, 5, 7, 10, 15, 20, 30, 50 };
    const int nb = (int)(sizeof tailles_c / sizeof tailles_c[0]);
    FILE *csv = ouvrir_csv("resultats/grille.csv",
                           "repartition,tailles,cellule,auto,construction_ms,rect_us,kppv_us,"
                           "paires_ms,memoire_ko,inscriptions_par_objet");
    static const struct { Repartition r; Tailles t; } scenes[] = {
        { REPART_UNIFORME, TAILLE_HOMOGENE }, { REPART_UNIFORME, TAILLE_VARIABLE },
        { REPART_AMAS, TAILLE_VARIABLE }
    };
    for (int sci = 0; sci < 3; sci++) {
        Scenario sc = { 10000, scenes[sci].r, scenes[sci].t, 0.5f, 3030u, 1.0f };
        printf("\n=== Taille des cellules : 10 000 objets, %s, %s ===\n",
               nom_repartition(sc.repart), nom_tailles(sc.tailles));
        printf("%9s %11s %9s %9s %11s %10s %14s\n", "cellule", "constr(ms)", "rect(µs)",
               "kppv(µs)", "paires(ms)", "mém.(Ko)", "inscr./objet");
        for (int i = 0; i <= nb; i++) {
            /* Dernière ligne : le choix automatique. */
            float c = i < nb ? tailles_c[i] : 0;
            grille_fixer_taille(c);
            Mesure r;
            mesurer(&ALGO_GRILLE, &sc, &r);
            Monde m;
            monde_generer(&m, &sc);
            Grille *g = ALGO_GRILLE.construire(&m);
            float c_reel = g->taille;
            double inscr = (double)g->nb_entrees / sc.n;
            ALGO_GRILLE.liberer(g);
            monde_liberer(&m);
            printf("%8.1f%s %11.4f %9.3f %9.3f %11.3f %10.1f %14.2f\n", c_reel, c == 0 ? "*" : " ",
                   r.construction_ms, r.rect_us, r.kppv_us, r.paires_ms, r.memoire / 1024.0, inscr);
            fprintf(csv, "%s,%s,%.2f,%d,%.6f,%.6f,%.6f,%.6f,%.3f,%.4f\n", nom_repartition(sc.repart),
                    nom_tailles(sc.tailles), c_reel, c == 0, r.construction_ms,
                    r.rect_us, r.kppv_us, r.paires_ms, r.memoire / 1024.0, inscr);
            fflush(stdout);
        }
        printf("(* = taille choisie automatiquement)\n");
    }
    grille_fixer_taille(0);
    fclose(csv);
    printf("\nRésultats écrits dans resultats/grille.csv\n");
}

void bench_etendue(void)
{
    static const float facteurs[] = { 1, 2, 4, 8, 16, 32 };
    const int nb_f = (int)(sizeof facteurs / sizeof facteurs[0]);
    static const struct { const char *nom; const Algo *algo; float cellule; } configs[] = {
        { "grille (côté auto)", &ALGO_GRILLE, 0 },
        { "grille (côté 15)", &ALGO_GRILLE, 15 },
        { "grille hachée", &ALGO_HACHAGE, 0 },
        { "kdtree-reconstruit", &ALGO_KDTREE_RECONSTRUIT, 0 },
    };
    FILE *csv = ouvrir_csv("resultats/etendue.csv",
                           "etendue,structure,construction_ms,rect_us,kppv_us,paires_ms,maj_ms,memoire_ko");
    printf("\n=== Monde de plus en plus étendu : 10 000 objets en amas, tailles variables ===\n");
    printf("Le côté du monde est multiplié par le facteur ; les amas gardent leur densité.\n");
    printf("%8s  %-20s %11s %9s %9s %11s %9s %11s\n", "facteur", "structure", "constr(ms)",
           "rect(µs)", "kppv(µs)", "paires(ms)", "maj(ms)", "mém.(Ko)");
    for (int fi = 0; fi < nb_f; fi++) {
        Scenario sc = { 10000, REPART_AMAS, TAILLE_VARIABLE, 0.5f, 5050u, facteurs[fi] };
        for (int c = 0; c < 4; c++) {
            grille_fixer_taille(configs[c].cellule);
            Mesure r;
            mesurer(configs[c].algo, &sc, &r);
            printf("%8.0f  %-20s %11.4f %9.3f %9.3f %11.3f %9.4f %11.1f\n", facteurs[fi],
                   configs[c].nom, r.construction_ms, r.rect_us, r.kppv_us, r.paires_ms,
                   r.maj_ms, r.memoire / 1024.0);
            fprintf(csv, "%.0f,%s,%.6f,%.6f,%.6f,%.6f,%.6f,%.3f\n", facteurs[fi], configs[c].nom,
                    r.construction_ms, r.rect_us, r.kppv_us, r.paires_ms, r.maj_ms, r.memoire / 1024.0);
            fflush(stdout);
        }
    }
    grille_fixer_taille(0);
    fclose(csv);
    printf("\nRésultats écrits dans resultats/etendue.csv\n");
}

/* Durée (ms) de la meilleure de NB_SERIES séries d'au moins DUREE_MIN_MS. */
static double chrono_paires(const Algo *a, void *s, const Monde *m, int fils, ListePaires *p)
{
    double meilleur = INFINITY;
    for (int serie = 0; serie < NB_SERIES; serie++) {
        int reps = 0;
        double t0 = chrono_ms();
        do {
            p->n = 0;
            paires_paralleles(a, s, m, fils, p);
            reps++;
        } while (chrono_ms() - t0 < DUREE_MIN_MS);
        meilleur = min2(meilleur, (chrono_ms() - t0) / reps);
    }
    return meilleur;
}

static double chrono_kppv_tous(const Algo *a, void *s, const Monde *m, int fils, int *ids)
{
    double meilleur = INFINITY;
    for (int serie = 0; serie < NB_SERIES; serie++) {
        int reps = 0;
        double t0 = chrono_ms();
        do {
            kppv_tous_paralleles(a, s, m, K_VOISINS, fils, ids);
            reps++;
        } while (chrono_ms() - t0 < DUREE_MIN_MS);
        meilleur = min2(meilleur, (chrono_ms() - t0) / reps);
    }
    return meilleur;
}

void bench_parallele(void)
{
    static const int fils[] = { 1, 2, 4, 8 };
    const int nb_fils = (int)(sizeof fils / sizeof fils[0]);
    static const struct { Repartition r; Tailles t; } scenes[] = {
        { REPART_UNIFORME, TAILLE_HOMOGENE }, { REPART_AMAS, TAILLE_VARIABLE }
    };
    FILE *csv = ouvrir_csv("resultats/parallele.csv", "repartition,tailles,algo,operation,fils,ms");
    for (int sci = 0; sci < 2; sci++) {
        Scenario sc = { 50000, scenes[sci].r, scenes[sci].t, 0.5f, 6060u, 1.0f };
        Monde m;
        monde_generer(&m, &sc);
        int *ids = xmalloc((size_t)m.n * K_VOISINS * sizeof *ids);
        printf("\n=== Version parallèle : 50 000 objets, %s, %s ===\n",
               nom_repartition(sc.repart), nom_tailles(sc.tailles));
        printf("Temps en ms (accélération par rapport à 1 fil entre parenthèses)\n");
        printf("%-19s %-22s", "algorithme", "opération");
        for (int f = 0; f < nb_fils; f++) printf(" %8d fil%s     ", fils[f], fils[f] > 1 ? "s" : " ");
        printf("\n");
        for (int a = 0; a < NB_ALGOS; a++) {
            const Algo *al = TOUS_LES_ALGOS[a];
            /* Les variantes du kd-tree ne diffèrent qu'à la mise à jour. */
            if (al == &ALGO_KDTREE_REAJUSTE || al == &ALGO_KDTREE_HYBRIDE) continue;
            void *s = al->construire(&m);
            ListePaires p = {0};
            for (int op = 0; op < 2; op++) {
                /* La force brute met environ 4 s pour les 50 000 recherches de voisins : on la saute. */
                if (op == 1 && al == &ALGO_NAIF) continue;
                printf("%-19s %-22s", al->nom, op == 0 ? "toutes les collisions" : "10 voisins de chacun");
                double t1 = 0;
                for (int f = 0; f < nb_fils; f++) {
                    double t = op == 0 ? chrono_paires(al, s, &m, fils[f], &p)
                                       : chrono_kppv_tous(al, s, &m, fils[f], ids);
                    if (f == 0) t1 = t;
                    printf(" %9.3f (×%4.1f)", t, t1 / t);
                    fprintf(csv, "%s,%s,%s,%s,%d,%.6f\n", nom_repartition(sc.repart),
                            nom_tailles(sc.tailles), al->nom, op == 0 ? "paires" : "kppv_tous",
                            fils[f], t);
                    fflush(stdout);
                }
                printf("\n");
            }
            paires_liberer(&p);
            al->liberer(s);
        }
        free(ids);
        monde_liberer(&m);
    }
    fclose(csv);
    printf("\nRésultats écrits dans resultats/parallele.csv\n");
}
