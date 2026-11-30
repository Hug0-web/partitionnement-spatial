/*
 * Visualisation en SVG (s'ouvre dans n'importe quel navigateur).
 *
 * Gris : objets ; rouge : objets en collision ; bleu : objets trouvés
 * dans la zone rectangulaire (pointillés bleus) ; vert : les k plus
 * proches voisins du point vert. En fond, la structure : lignes de la
 * grille, ou coupes du kd-tree et boîtes de ses feuilles (orange).
 * Tous les résultats affichés sont calculés par la structure dessinée.
 */
#include "visu.h"

#include <stdio.h>
#include <stdlib.h>

#include "algos.h"
#include "grille.h"
#include "kdtree.h"
#include "monde.h"

#define K_VISU 8

typedef struct {
    FILE *f;
    float W, H;
    float px;     /* largeur d'un pixel, en unités du monde */
} Svg;

static int svg_ouvrir(Svg *s, const char *chemin, float W, float H)
{
    s->f = fopen(chemin, "w");
    if (s->f == NULL) {
        fprintf(stderr, "Impossible d'écrire %s\n", chemin);
        return -1;
    }
    s->W = W;
    s->H = H;
    s->px = W / 800.0f;
    float bande = 70 * s->px;   /* place pour la légende sous la scène */
    fprintf(s->f, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"%.0f\" "
                  "viewBox=\"0 0 %.3f %.3f\" font-family=\"sans-serif\">\n",
            800 * (H + bande) / W, W, H + bande);
    fprintf(s->f, "<rect x=\"0\" y=\"0\" width=\"%.3f\" height=\"%.3f\" fill=\"white\"/>\n", W, H + bande);
    fprintf(s->f, "<rect x=\"0\" y=\"0\" width=\"%.3f\" height=\"%.3f\" fill=\"#fafafa\" "
                  "stroke=\"#333\" stroke-width=\"%.3f\"/>\n", W, H, s->px);
    return 0;
}

static void svg_ligne(Svg *s, float x0, float y0, float x1, float y1, const char *couleur, float epaisseur)
{
    fprintf(s->f, "<line x1=\"%.3f\" y1=\"%.3f\" x2=\"%.3f\" y2=\"%.3f\" stroke=\"%s\" "
                  "stroke-width=\"%.3f\"/>\n", x0, y0, x1, y1, couleur, epaisseur * s->px);
}

static void svg_texte(Svg *s, float y_pixels, const char *texte)
{
    fprintf(s->f, "<text x=\"%.3f\" y=\"%.3f\" font-size=\"%.3f\" fill=\"#222\">%s</text>\n",
            8 * s->px, s->H + y_pixels * s->px, 13 * s->px, texte);
}

static void svg_fermer(Svg *s)
{
    fprintf(s->f, "</svg>\n");
    fclose(s->f);
}

/* ---- Fond : la structure ------------------------------------------ */

static void dessiner_grille(Svg *s, const Grille *g)
{
    for (int x = 1; x < g->nx; x++)
        svg_ligne(s, x * g->taille, 0, x * g->taille, s->H, "#b0bec5", 1);
    for (int y = 1; y < g->ny; y++)
        svg_ligne(s, 0, y * g->taille, s->W, y * g->taille, "#b0bec5", 1);
}

/* Coupes du kd-tree : chaque coupe est tracée dans la région de son nœud. */
static void dessiner_coupes(Svg *s, const KdTree *t, int ni, Rect region)
{
    const Noeud *nd = &t->noeuds[ni];
    if (nd->gauche < 0) {
        fprintf(s->f, "<rect x=\"%.3f\" y=\"%.3f\" width=\"%.3f\" height=\"%.3f\" fill=\"none\" "
                      "stroke=\"#fb8c00\" stroke-width=\"%.3f\" stroke-dasharray=\"%.3f\"/>\n",
                nd->boite.minx, nd->boite.miny, nd->boite.maxx - nd->boite.minx,
                nd->boite.maxy - nd->boite.miny, s->px, 3 * s->px);
        return;
    }
    Rect rg = region, rd = region;
    if (nd->axe == 0) {
        svg_ligne(s, nd->coupe, region.miny, nd->coupe, region.maxy, "#546e7a", 1.2f);
        rg.maxx = rd.minx = nd->coupe;
    } else {
        svg_ligne(s, region.minx, nd->coupe, region.maxx, nd->coupe, "#546e7a", 1.2f);
        rg.maxy = rd.miny = nd->coupe;
    }
    dessiner_coupes(s, t, nd->gauche, rg);
    dessiner_coupes(s, t, nd->droite, rd);
}

/* ---- Une figure ----------------------------------------------------- */

/* Dessine la scène m et la structure de l'algorithme a. Si fournie est
 * NULL, la structure est construite ici ; sinon on dessine celle donnée
 * (par exemple un kd-tree réajusté après plusieurs pas). */
static void figure(const char *chemin, const Monde *m, const Algo *a, void *fournie, const char *titre)
{
    Svg s;
    if (svg_ouvrir(&s, chemin, m->largeur, m->hauteur) != 0) return;
    void *st = fournie ? fournie : a->construire(m);

    /* Résultats calculés par la structure elle-même. */
    char *en_collision = calloc((size_t)m->n, 1);
    char *dans_zone = calloc((size_t)m->n, 1);
    ListePaires p = {0};
    a->paires(st, m, 0, 1, &p);
    for (size_t i = 0; i < p.n; i++) en_collision[p.v[i].a] = en_collision[p.v[i].b] = 1;

    /* Zone et point de requête centrés sur des objets (dans un amas
     * pour la scène en amas), pour que la figure montre des résultats. */
    float W = m->largeur, demi = 0.09f * W;
    const Objet *oz = &m->obj[0], *ok = &m->obj[m->n / 3];
    Rect zone = { oz->x - demi, oz->y - demi, oz->x + demi, oz->y + demi };
    ListeInt l = {0};
    a->requete_rect(st, m, zone, &l);
    for (size_t i = 0; i < l.n; i++) dans_zone[l.v[i]] = 1;

    float qx = ok->x + 0.02f * W, qy = ok->y + 0.02f * W;
    int ids[K_VISU];
    float d2[K_VISU];
    int nk = a->kppv(st, m, qx, qy, K_VISU, ids, d2);

    /* Fond. */
    char legende[256];
    if (a == &ALGO_GRILLE) {
        const Grille *g = st;
        dessiner_grille(&s, g);
        snprintf(legende, sizeof legende, "Grille uniforme : %d × %d cellules de côté %.1f",
                 g->nx, g->ny, g->taille);
    } else {
        const KdTree *t = st;
        Rect monde = { 0, 0, m->largeur, m->hauteur };
        dessiner_coupes(&s, t, 0, monde);
        snprintf(legende, sizeof legende, "kd-tree : %d nœuds, feuilles de %d objets au plus "
                 "(boîtes des feuilles en orange)", t->nb_noeuds, FEUILLE_MAX);
    }

    /* Objets. */
    for (int i = 0; i < m->n; i++) {
        const Objet *o = &m->obj[i];
        const char *rempl = en_collision[i] ? "#ef5350" : (dans_zone[i] ? "#42a5f5" : "#cfd8dc");
        if (en_collision[i] && dans_zone[i]) rempl = "#ab47bc";
        fprintf(s.f, "<circle cx=\"%.3f\" cy=\"%.3f\" r=\"%.3f\" fill=\"%s\" fill-opacity=\"0.85\" "
                     "stroke=\"#455a64\" stroke-width=\"%.3f\"/>\n",
                o->x, o->y, o->r, rempl, 0.6f * s.px);
    }

    /* Zone de requête et k plus proches voisins. */
    fprintf(s.f, "<rect x=\"%.3f\" y=\"%.3f\" width=\"%.3f\" height=\"%.3f\" fill=\"none\" "
                 "stroke=\"#1565c0\" stroke-width=\"%.3f\" stroke-dasharray=\"%.3f\"/>\n",
            zone.minx, zone.miny, zone.maxx - zone.minx, zone.maxy - zone.miny, 2 * s.px, 6 * s.px);
    for (int i = 0; i < nk; i++) {
        const Objet *o = &m->obj[ids[i]];
        svg_ligne(&s, qx, qy, o->x, o->y, "#2e7d32", 1.5f);
        fprintf(s.f, "<circle cx=\"%.3f\" cy=\"%.3f\" r=\"%.3f\" fill=\"none\" stroke=\"#2e7d32\" "
                     "stroke-width=\"%.3f\"/>\n", o->x, o->y, o->r + 2 * s.px, 2 * s.px);
    }
    fprintf(s.f, "<circle cx=\"%.3f\" cy=\"%.3f\" r=\"%.3f\" fill=\"#2e7d32\"/>\n", qx, qy, 4 * s.px);

    /* Légende. */
    svg_texte(&s, 20, titre);
    svg_texte(&s, 40, legende);
    char ligne[256];
    snprintf(ligne, sizeof ligne, "%d objets — rouge : %zu paires en collision — bleu : %zu objets "
             "dans la zone — vert : %d plus proches voisins", m->n, p.n, l.n, nk);
    svg_texte(&s, 60, ligne);

    svg_fermer(&s);
    printf("  %s\n", chemin);
    if (!fournie) a->liberer(st);
    paires_liberer(&p);
    liste_liberer(&l);
    free(en_collision);
    free(dans_zone);
}

void visu_svg(void)
{
    printf("Figures :\n");
    static const struct { Repartition r; Tailles t; int n; const char *nom; const char *titre; } scenes[] = {
        { REPART_UNIFORME, TAILLE_VARIABLE, 400, "uniforme", "Répartition uniforme, tailles variables" },
        { REPART_AMAS, TAILLE_VARIABLE, 600, "amas", "Objets regroupés en amas, tailles variables" },
    };
    for (int i = 0; i < 2; i++) {
        Scenario sc = { scenes[i].n, scenes[i].r, scenes[i].t, 0.5f, 77u + (uint32_t)i, 1.0f };
        Monde m;
        monde_generer(&m, &sc);
        char chemin[128];
        snprintf(chemin, sizeof chemin, "figures/grille_%s.svg", scenes[i].nom);
        figure(chemin, &m, &ALGO_GRILLE, NULL, scenes[i].titre);
        snprintf(chemin, sizeof chemin, "figures/kdtree_%s.svg", scenes[i].nom);
        figure(chemin, &m, &ALGO_KDTREE_RECONSTRUIT, NULL, scenes[i].titre);
        monde_liberer(&m);
    }

    /* Dégradation du kd-tree réajusté : même scène après 0, 100 et 300
     * pas. L'arbre garde son découpage de départ ; les boîtes des feuilles
     * (orange) grossissent et se chevauchent. À comparer avec l'arbre
     * reconstruit au pas 300. */
    Scenario sc = { 400, REPART_UNIFORME, TAILLE_HOMOGENE, 0.5f, 99u, 1.0f };
    Monde m;
    monde_generer(&m, &sc);
    KdTree *t = ALGO_KDTREE_REAJUSTE.construire(&m);
    static const int etapes[3] = { 0, 100, 300 };
    int pas = 0;
    for (int e = 0; e < 3; e++) {
        while (pas < etapes[e]) {
            monde_deplacer(&m);
            ALGO_KDTREE_REAJUSTE.mettre_a_jour(t, &m);
            pas++;
        }
        double aire = 0;
        for (int id = 0; id < t->nb_noeuds; id++) {
            const Noeud *nd = &t->noeuds[id];
            if (nd->gauche < 0)
                aire += (double)(nd->boite.maxx - nd->boite.minx) * (nd->boite.maxy - nd->boite.miny);
        }
        char chemin[128], titre[160];
        snprintf(chemin, sizeof chemin, "figures/kdtree_reajuste_pas%03d.svg", pas);
        snprintf(titre, sizeof titre, "kd-tree réajusté après %d pas : somme des aires des feuilles "
                 "× %.1f par rapport au départ", pas, aire / t->aire_reference);
        figure(chemin, &m, &ALGO_KDTREE_REAJUSTE, t, titre);
    }
    figure("figures/kdtree_reconstruit_pas300.svg", &m, &ALGO_KDTREE_RECONSTRUIT, NULL,
           "kd-tree reconstruit au pas 300 (même scène) : boîtes serrées");
    ALGO_KDTREE_REAJUSTE.liberer(t);
    monde_liberer(&m);
}
