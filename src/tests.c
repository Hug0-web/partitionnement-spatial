/*
 * Tests automatiques :  make test
 *
 * Chaque structure doit donner exactement les mêmes résultats que la
 * force brute : mêmes objets dans les zones, mêmes distances pour les k
 * plus proches voisins, mêmes paires en collision. On vérifie sur les
 * quatre types de scènes, avant et après des déplacements, puis sur des
 * cas limites.
 */
#include <stdio.h>
#include <stdlib.h>

#include "algos.h"
#include "grille.h"
#include "hachage.h"
#include "kdtree.h"
#include "monde.h"
#include "parallele.h"

static int echecs = 0;
static int verifs = 0;

#define VERIFIER(cond, ...)                                   \
    do {                                                      \
        verifs++;                                             \
        if (!(cond)) {                                        \
            echecs++;                                         \
            printf("  ECHEC ligne %d : ", __LINE__);          \
            printf(__VA_ARGS__);                              \
            printf("\n");                                     \
        }                                                     \
    } while (0)

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static int cmp_paire(const void *a, const void *b)
{
    const Paire *p = a, *q = b;
    if (p->a != q->a) return (p->a > q->a) - (p->a < q->a);
    return (p->b > q->b) - (p->b < q->b);
}

/* Même ensemble d'indices (l'ordre n'a pas d'importance) et pas de doublon. */
static int memes_ids(ListeInt *a, ListeInt *b)
{
    if (a->n != b->n) return 0;
    qsort(a->v, a->n, sizeof *a->v, cmp_int);
    qsort(b->v, b->n, sizeof *b->v, cmp_int);
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i] != b->v[i]) return 0;
        if (i > 0 && b->v[i] == b->v[i - 1]) return 0;
    }
    return 1;
}

static int memes_paires(ListePaires *a, ListePaires *b)
{
    if (a->n != b->n) return 0;
    qsort(a->v, a->n, sizeof *a->v, cmp_paire);
    qsort(b->v, b->n, sizeof *b->v, cmp_paire);
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i].a != b->v[i].a || a->v[i].b != b->v[i].b) return 0;
    }
    return 1;
}

/* Compare toutes les structures à la force brute sur la scène m.
 * Renvoie le nombre de paires en collision trouvé par la force brute. */
static size_t comparer(const Monde *m, void *const *s, const char *titre, int nb_requetes)
{
    void *ref = s[0];
    ListeInt la = {0}, lb = {0};
    ListePaires pa = {0}, pb = {0};
    int kmax = m->n + 5;
    int *ida = xmalloc((size_t)kmax * sizeof *ida), *idb = xmalloc((size_t)kmax * sizeof *idb);
    float *da = xmalloc((size_t)kmax * sizeof *da), *db = xmalloc((size_t)kmax * sizeof *db);
    int erreurs_rect[NB_ALGOS] = {0}, erreurs_cercle[NB_ALGOS] = {0}, erreurs_kppv[NB_ALGOS] = {0};
    float W = m->largeur, H = m->hauteur;

    alea_graine(4242u);
    for (int q = 0; q < nb_requetes; q++) {
        /* Zones de toutes tailles, parfois en partie hors du monde. */
        float x = alea_unif(-20, W + 20), y = alea_unif(-20, H + 20);
        Rect zone = { x, y, x + alea_unif(0, 60), y + alea_unif(0, 60) };
        float rayon = alea_unif(0, 40);
        int k = q % 4 == 0 ? 1 : (q % 4 == 1 ? 7 : (q % 4 == 2 ? 50 : kmax));

        la.n = 0;
        TOUS_LES_ALGOS[0]->requete_rect(ref, m, zone, &la);
        for (int a = 1; a < NB_ALGOS; a++) {
            lb.n = 0;
            TOUS_LES_ALGOS[a]->requete_rect(s[a], m, zone, &lb);
            if (!memes_ids(&la, &lb)) erreurs_rect[a]++;
        }

        la.n = 0;
        TOUS_LES_ALGOS[0]->requete_cercle(ref, m, x, y, rayon, &la);
        for (int a = 1; a < NB_ALGOS; a++) {
            lb.n = 0;
            TOUS_LES_ALGOS[a]->requete_cercle(s[a], m, x, y, rayon, &lb);
            if (!memes_ids(&la, &lb)) erreurs_cercle[a]++;
        }

        /* En cas d'égalité de distance, deux structures peuvent choisir des
         * objets différents : on compare donc les distances. */
        int na = TOUS_LES_ALGOS[0]->kppv(ref, m, x, y, k, ida, da);
        for (int a = 1; a < NB_ALGOS; a++) {
            int nb = TOUS_LES_ALGOS[a]->kppv(s[a], m, x, y, k, idb, db);
            int ok = na == nb && na == (k < m->n ? k : m->n);
            for (int i = 0; ok && i < na; i++) {
                if (da[i] != db[i]) ok = 0;
                if (i > 0 && db[i] < db[i - 1]) ok = 0;   /* triées */
                if (db[i] != dist2(x, y, m->obj[idb[i]].x, m->obj[idb[i]].y)) ok = 0;
            }
            if (!ok) erreurs_kppv[a]++;
        }
    }

    TOUS_LES_ALGOS[0]->paires(ref, m, 0, 1, &pa);
    for (int a = 1; a < NB_ALGOS; a++) {
        const char *nom = TOUS_LES_ALGOS[a]->nom;
        VERIFIER(erreurs_rect[a] == 0, "%s, %s : %d zones rectangulaires fausses sur %d",
                 titre, nom, erreurs_rect[a], nb_requetes);
        VERIFIER(erreurs_cercle[a] == 0, "%s, %s : %d zones circulaires fausses sur %d",
                 titre, nom, erreurs_cercle[a], nb_requetes);
        VERIFIER(erreurs_kppv[a] == 0, "%s, %s : %d recherches de k voisins fausses sur %d",
                 titre, nom, erreurs_kppv[a], nb_requetes);
        pb.n = 0;
        TOUS_LES_ALGOS[a]->paires(s[a], m, 0, 1, &pb);
        size_t nb_trouvees = pb.n;
        VERIFIER(memes_paires(&pa, &pb), "%s, %s : %zu paires au lieu de %zu",
                 titre, nom, nb_trouvees, pa.n);
    }
    size_t nb_paires = pa.n;
    liste_liberer(&la);
    liste_liberer(&lb);
    paires_liberer(&pa);
    paires_liberer(&pb);
    free(ida); free(idb); free(da); free(db);
    return nb_paires;
}

static void construire_tout(const Monde *m, void **s)
{
    for (int a = 0; a < NB_ALGOS; a++) s[a] = TOUS_LES_ALGOS[a]->construire(m);
}

static void liberer_tout(void **s)
{
    for (int a = 0; a < NB_ALGOS; a++) TOUS_LES_ALGOS[a]->liberer(s[a]);
}

/* Les quatre types de scènes, statiques puis après 40 pas de déplacement
 * (avec mise à jour des structures à chaque pas). */
static void test_scenes(void)
{
    printf("Scènes aléatoires : chaque structure contre la force brute...\n");
    for (int rep = 0; rep < 2; rep++) {
        for (int t = 0; t < 2; t++) {
            Scenario sc = { 3000, (Repartition)rep, (Tailles)t, 1.0f, 7u + (uint32_t)(10 * rep + t), 1.0f };
            Monde m;
            monde_generer(&m, &sc);
            char titre[96];
            void *s[NB_ALGOS];
            construire_tout(&m, s);

            snprintf(titre, sizeof titre, "%s/%s statique", nom_repartition(sc.repart), nom_tailles(sc.tailles));
            size_t nb0 = comparer(&m, s, titre, 400);

            for (int pas = 0; pas < 40; pas++) {
                monde_deplacer(&m);
                for (int a = 0; a < NB_ALGOS; a++) TOUS_LES_ALGOS[a]->mettre_a_jour(s[a], &m);
            }
            snprintf(titre, sizeof titre, "%s/%s après 40 pas", nom_repartition(sc.repart), nom_tailles(sc.tailles));
            size_t nb1 = comparer(&m, s, titre, 400);
            printf("  %-9s %-9s : %zu paires en collision, %zu après 40 pas\n",
                   nom_repartition(sc.repart), nom_tailles(sc.tailles), nb0, nb1);
            VERIFIER(nb0 > 0 && nb1 > 0, "la scène doit contenir des collisions pour que le test serve");
            liberer_tout(s);
            monde_liberer(&m);
        }
    }
}

/* Monde construit à la main pour les cas limites. */
static Monde monde_manuel(int n, float cote)
{
    Monde m;
    m.n = n;
    m.largeur = m.hauteur = cote;
    m.obj = xcalloc((size_t)(n > 0 ? n : 1), sizeof *m.obj);
    return m;
}

static void test_cas_limites(void)
{
    printf("Cas limites...\n");
    void *s[NB_ALGOS];

    /* Monde vide. */
    Monde m = monde_manuel(0, 10);
    construire_tout(&m, s);
    int ids[4];
    float d2[4];
    for (int a = 0; a < NB_ALGOS; a++) {
        const Algo *al = TOUS_LES_ALGOS[a];
        ListeInt l = {0};
        ListePaires p = {0};
        Rect tout = { -100, -100, 100, 100 };
        al->requete_rect(s[a], &m, tout, &l);
        al->paires(s[a], &m, 0, 1, &p);
        VERIFIER(l.n == 0 && p.n == 0 && al->kppv(s[a], &m, 1, 1, 3, ids, d2) == 0,
                 "%s : monde vide sans résultat", al->nom);
        liste_liberer(&l);
        paires_liberer(&p);
    }
    liberer_tout(s);
    monde_liberer(&m);

    /* Un seul objet, k plus grand que n. */
    m = monde_manuel(1, 10);
    m.obj[0] = (Objet){ 5, 5, 1, 0, 0 };
    construire_tout(&m, s);
    for (int a = 0; a < NB_ALGOS; a++) {
        int nb = TOUS_LES_ALGOS[a]->kppv(s[a], &m, 0, 0, 4, ids, d2);
        VERIFIER(nb == 1 && ids[0] == 0 && d2[0] == 50.0f, "%s : un objet, k = 4", TOUS_LES_ALGOS[a]->nom);
    }
    liberer_tout(s);
    monde_liberer(&m);

    /* 200 objets exactement au même endroit : 19 900 paires.
     * Piège pour la médiane du kd-tree et pour les cellules de la grille. */
    m = monde_manuel(200, 50);
    for (int i = 0; i < m.n; i++) m.obj[i] = (Objet){ 25, 25, 1, 0, 0 };
    construire_tout(&m, s);
    size_t nb_ref = 0;
    for (int a = 0; a < NB_ALGOS; a++) {
        ListePaires p = {0};
        TOUS_LES_ALGOS[a]->paires(s[a], &m, 0, 1, &p);
        if (a == 0) nb_ref = p.n;
        VERIFIER(p.n == 19900, "%s : objets superposés, %zu paires au lieu de 19900",
                 TOUS_LES_ALGOS[a]->nom, p.n);
        paires_liberer(&p);
    }
    (void)nb_ref;
    liberer_tout(s);
    monde_liberer(&m);

    /* Un objet géant qui couvre tout le monde et beaucoup de petits :
     * il est inscrit dans toutes les cellules de la grille et ne doit
     * pourtant être compté qu'une fois. */
    m = monde_manuel(500, 200);
    alea_graine(5u);
    for (int i = 0; i < m.n; i++) m.obj[i] = (Objet){ alea_unif(1, 199), alea_unif(1, 199), 1, 0, 0 };
    m.obj[0] = (Objet){ 100, 100, 100, 0, 0 };
    construire_tout(&m, s);
    comparer(&m, s, "objet géant", 200);
    liberer_tout(s);
    monde_liberer(&m);

    /* Taille de cellule imposée (grille et grille hachée), très petite
     * puis très grande. */
    float tailles[2] = { 0.7f, 500.0f };
    for (int t = 0; t < 2; t++) {
        grille_fixer_taille(tailles[t]);
        hachage_fixer(tailles[t], 0);
        Scenario sc = { 1500, REPART_AMAS, TAILLE_VARIABLE, 1.0f, 99u, 1.0f };
        monde_generer(&m, &sc);
        construire_tout(&m, s);
        char titre[64];
        snprintf(titre, sizeof titre, "grille de pas %.1f", tailles[t]);
        comparer(&m, s, titre, 200);
        liberer_tout(s);
        monde_liberer(&m);
    }
    grille_fixer_taille(0);
    hachage_fixer(0, 0);
}

/* Grille hachée avec seulement 16 seaux : beaucoup de cellules différentes
 * tombent dans le même seau, et de gros objets couvrent plusieurs
 * cellules d'un même seau. C'est le cas difficile du hachage. */
static void test_hachage_collisions(void)
{
    printf("Grille hachée avec 16 seaux seulement...\n");
    hachage_fixer(0, 16);
    Scenario sc = { 2000, REPART_AMAS, TAILLE_VARIABLE, 1.0f, 314u, 1.0f };
    Monde m;
    monde_generer(&m, &sc);
    void *s[NB_ALGOS];
    construire_tout(&m, s);
    comparer(&m, s, "16 seaux", 300);
    liberer_tout(s);
    monde_liberer(&m);
    hachage_fixer(0, 0);
}

/* Monde 8 fois plus large (64 fois plus de surface) avec les mêmes amas. */
static void test_monde_etendu(void)
{
    printf("Monde très étendu (côté × 8)...\n");
    Scenario sc = { 3000, REPART_AMAS, TAILLE_VARIABLE, 1.0f, 2718u, 8.0f };
    Monde m;
    monde_generer(&m, &sc);
    void *s[NB_ALGOS];
    construire_tout(&m, s);
    comparer(&m, s, "monde étendu", 300);
    liberer_tout(s);
    monde_liberer(&m);
}

/* Le kd-tree hybride doit se reconstruire de lui-même quand la scène
 * bouge beaucoup, et rester exact. */
static void test_kdtree_hybride(void)
{
    printf("kd-tree hybride sur 150 pas...\n");
    Scenario sc = { 2000, REPART_UNIFORME, TAILLE_HOMOGENE, 1.0f, 1618u, 1.0f };
    Monde m;
    monde_generer(&m, &sc);
    void *s[NB_ALGOS];
    construire_tout(&m, s);
    for (int pas = 0; pas < 150; pas++) {
        monde_deplacer(&m);
        for (int a = 0; a < NB_ALGOS; a++) TOUS_LES_ALGOS[a]->mettre_a_jour(s[a], &m);
    }
    const KdTree *hybride = NULL;
    for (int a = 0; a < NB_ALGOS; a++)
        if (TOUS_LES_ALGOS[a] == &ALGO_KDTREE_HYBRIDE) hybride = s[a];
    VERIFIER(hybride != NULL && hybride->nb_reconstructions > 0,
             "le kd-tree hybride aurait dû se reconstruire en 150 pas");
    if (hybride) printf("  %d reconstructions en 150 pas\n", hybride->nb_reconstructions);
    comparer(&m, s, "kd-tree hybride après 150 pas", 300);
    liberer_tout(s);
    monde_liberer(&m);
}

/* La version parallèle doit trouver exactement les mêmes paires et les
 * mêmes voisins que la version séquentielle, quel que soit le nombre de fils. */
static void test_parallele(void)
{
    printf("Version parallèle (1, 3 et 8 fils)...\n");
    Scenario sc = { 3000, REPART_AMAS, TAILLE_VARIABLE, 1.0f, 4040u, 1.0f };
    Monde m;
    monde_generer(&m, &sc);
    const int k = 6;
    int *ref_ids = xmalloc((size_t)m.n * k * sizeof *ref_ids);
    int *par_ids = xmalloc((size_t)m.n * k * sizeof *par_ids);
    for (int a = 0; a < NB_ALGOS; a++) {
        const Algo *al = TOUS_LES_ALGOS[a];
        void *st = al->construire(&m);
        ListePaires ref = {0};
        al->paires(st, &m, 0, 1, &ref);
        kppv_tous_paralleles(al, st, &m, k, 1, ref_ids);
        static const int fils[3] = { 1, 3, 8 };
        for (int f = 0; f < 3; f++) {
            ListePaires par = {0};
            paires_paralleles(al, st, &m, fils[f], &par);
            ListePaires copie = {0};
            for (size_t i = 0; i < ref.n; i++) paires_ajouter(&copie, ref.v[i].a, ref.v[i].b);
            VERIFIER(memes_paires(&copie, &par), "%s, %d fils : %zu paires au lieu de %zu",
                     al->nom, fils[f], par.n, ref.n);
            kppv_tous_paralleles(al, st, &m, k, fils[f], par_ids);
            int ok = 1;
            for (int i = 0; i < m.n * k; i++) if (par_ids[i] != ref_ids[i]) ok = 0;
            VERIFIER(ok, "%s, %d fils : voisins différents de la version séquentielle", al->nom, fils[f]);
            paires_liberer(&par);
            paires_liberer(&copie);
        }
        paires_liberer(&ref);
        al->liberer(st);
    }
    free(ref_ids);
    free(par_ids);
    monde_liberer(&m);
}

int main(void)
{
    test_scenes();
    test_cas_limites();
    test_hachage_collisions();
    test_monde_etendu();
    test_kdtree_hybride();
    test_parallele();
    printf("\n%d vérifications, %d échec(s).\n", verifs, echecs);
    return echecs == 0 ? 0 : 1;
}
