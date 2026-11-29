/*
 * Types et outils communs à tous les algorithmes : objets, monde,
 * géométrie, listes de résultats, tas des k plus proches voisins,
 * générateur aléatoire et chronomètre.
 */
#ifndef COMMUN_H
#define COMMUN_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define PI_F 3.14159265f

/* ------------------------------------------------------------------ */
/* Objets et monde                                                     */
/* ------------------------------------------------------------------ */

/* Chaque objet est un disque : un centre, un rayon et une vitesse. */
typedef struct {
    float x, y;     /* centre */
    float r;        /* rayon */
    float vx, vy;   /* vitesse, en unités par pas de simulation */
} Objet;

/* Le monde est le rectangle [0, largeur] × [0, hauteur]. */
typedef struct {
    Objet *obj;
    int n;
    float largeur, hauteur;
} Monde;

typedef struct { float minx, miny, maxx, maxy; } Rect;

typedef struct { int a, b; } Paire;   /* deux indices d'objets, a < b */

/* ------------------------------------------------------------------ */
/* Géométrie                                                           */
/* ------------------------------------------------------------------ */
/* Tous les algorithmes utilisent ces mêmes fonctions : ils comparent
 * donc exactement les mêmes calculs en virgule flottante, et les tests
 * peuvent exiger des résultats identiques à la force brute.
 *
 * Chaque test exact commence par le test des boîtes englobantes : les
 * structures élaguent avec ces boîtes, il ne faut pas qu'un arrondi
 * puisse déclarer en collision deux objets dont les boîtes sont
 * disjointes. */

static inline Rect boite_objet(const Objet *o)
{
    Rect b = { o->x - o->r, o->y - o->r, o->x + o->r, o->y + o->r };
    return b;
}

static inline Rect boite_cercle(float cx, float cy, float rayon)
{
    Rect b = { cx - rayon, cy - rayon, cx + rayon, cy + rayon };
    return b;
}

/* Boîte vide : l'union avec n'importe quelle boîte redonne cette boîte,
 * et elle ne coupe aucune zone. */
static inline Rect rect_vide(void)
{
    Rect r = { INFINITY, INFINITY, -INFINITY, -INFINITY };
    return r;
}

static inline Rect rect_union(Rect a, Rect b)
{
    Rect r = { fminf(a.minx, b.minx), fminf(a.miny, b.miny),
               fmaxf(a.maxx, b.maxx), fmaxf(a.maxy, b.maxy) };
    return r;
}

static inline int rects_se_coupent(Rect a, Rect b)
{
    return a.minx <= b.maxx && b.minx <= a.maxx
        && a.miny <= b.maxy && b.miny <= a.maxy;
}

static inline float dist2(float ax, float ay, float bx, float by)
{
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

/* Carré de la distance d'un point à un rectangle (0 si le point est dedans). */
static inline float dist2_point_rect(float x, float y, Rect r)
{
    float dx = x < r.minx ? r.minx - x : (x > r.maxx ? x - r.maxx : 0.0f);
    float dy = y < r.miny ? r.miny - y : (y > r.maxy ? y - r.maxy : 0.0f);
    return dx * dx + dy * dy;
}

/* Deux disques sont en collision s'ils se chevauchent strictement. */
static inline int collision(const Objet *a, const Objet *b)
{
    if (!rects_se_coupent(boite_objet(a), boite_objet(b))) return 0;
    float s = a->r + b->r;
    return dist2(a->x, a->y, b->x, b->y) < s * s;
}

/* Un objet est dans une zone rectangulaire si son disque la touche. */
static inline int objet_dans_rect(const Objet *o, Rect zone)
{
    if (!rects_se_coupent(boite_objet(o), zone)) return 0;
    return dist2_point_rect(o->x, o->y, zone) <= o->r * o->r;
}

/* Un objet est dans une zone circulaire si son disque la touche. */
static inline int objet_dans_cercle(const Objet *o, float cx, float cy, float rayon)
{
    if (!rects_se_coupent(boite_objet(o), boite_cercle(cx, cy, rayon))) return 0;
    float s = rayon + o->r;
    return dist2(o->x, o->y, cx, cy) <= s * s;
}

/* ------------------------------------------------------------------ */
/* Listes de résultats (tableaux dynamiques)                           */
/* ------------------------------------------------------------------ */
typedef struct { int *v; size_t n, cap; } ListeInt;
typedef struct { Paire *v; size_t n, cap; } ListePaires;

void liste_ajouter(ListeInt *l, int x);
void liste_liberer(ListeInt *l);
void paires_ajouter(ListePaires *l, int a, int b);
void paires_liberer(ListePaires *l);

/* ------------------------------------------------------------------ */
/* Tas des k plus proches voisins                                      */
/* ------------------------------------------------------------------ */
/* Tas max sur la distance : la racine est le pire des k candidats
 * gardés. Un nouveau candidat n'entre que s'il est strictement plus
 * proche. Insertion en O(log k). */
typedef struct {
    int k, n;
    int *id;      /* tableaux de taille k fournis par l'appelant */
    float *d2;
} TasK;

void tas_init(TasK *t, int k, int *id, float *d2);
void tas_proposer(TasK *t, int id, float d2);
/* Trie les candidats par distance croissante et renvoie leur nombre. */
int tas_finir(TasK *t);

/* Distance au-delà de laquelle un candidat ne peut plus entrer. */
static inline float tas_seuil(const TasK *t)
{
    return t->n < t->k ? INFINITY : t->d2[0];
}

/* ------------------------------------------------------------------ */
/* Mémoire, hasard, temps                                              */
/* ------------------------------------------------------------------ */
/* Allocation qui arrête le programme proprement en cas d'échec. */
void *xmalloc(size_t taille);
void *xcalloc(size_t nb, size_t taille);
void *xrealloc(void *p, size_t taille);

/* Générateur xorshift32 : rapide, reproductible (même graine = mêmes
 * scènes) et identique sur toutes les plateformes. */
void alea_graine(uint32_t graine);
uint32_t alea(void);
float alea_unif(float a, float b);
float alea_gauss(void);          /* loi normale centrée réduite */

double chrono_ms(void);          /* temps monotone en millisecondes */

#endif
