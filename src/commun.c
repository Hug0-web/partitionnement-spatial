#define _POSIX_C_SOURCE 200112L   /* clock_gettime */

#include "commun.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* ------------------------------------------------------------------ */
/* Mémoire                                                             */
/* ------------------------------------------------------------------ */
static void plus_de_memoire(void)
{
    fprintf(stderr, "Erreur : mémoire insuffisante.\n");
    exit(1);
}

void *xmalloc(size_t taille)
{
    void *p = malloc(taille > 0 ? taille : 1);
    if (p == NULL) plus_de_memoire();
    return p;
}

void *xcalloc(size_t nb, size_t taille)
{
    void *p = calloc(nb > 0 ? nb : 1, taille > 0 ? taille : 1);
    if (p == NULL) plus_de_memoire();
    return p;
}

void *xrealloc(void *p, size_t taille)
{
    void *q = realloc(p, taille > 0 ? taille : 1);
    if (q == NULL) plus_de_memoire();
    return q;
}

/* ------------------------------------------------------------------ */
/* Listes : capacité doublée quand elles sont pleines (O(1) amorti)    */
/* ------------------------------------------------------------------ */
void liste_ajouter(ListeInt *l, int x)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? 2 * l->cap : 64;
        l->v = xrealloc(l->v, l->cap * sizeof *l->v);
    }
    l->v[l->n++] = x;
}

void liste_liberer(ListeInt *l)
{
    free(l->v);
    l->v = NULL;
    l->n = l->cap = 0;
}

void paires_ajouter(ListePaires *l, int a, int b)
{
    if (l->n == l->cap) {
        l->cap = l->cap ? 2 * l->cap : 64;
        l->v = xrealloc(l->v, l->cap * sizeof *l->v);
    }
    l->v[l->n].a = a < b ? a : b;
    l->v[l->n].b = a < b ? b : a;
    l->n++;
}

void paires_liberer(ListePaires *l)
{
    free(l->v);
    l->v = NULL;
    l->n = l->cap = 0;
}

/* ------------------------------------------------------------------ */
/* Tas max des k plus proches voisins                                  */
/* ------------------------------------------------------------------ */
void tas_init(TasK *t, int k, int *id, float *d2)
{
    t->k = k;
    t->n = 0;
    t->id = id;
    t->d2 = d2;
}

static void echanger(TasK *t, int i, int j)
{
    int id = t->id[i];
    float d = t->d2[i];
    t->id[i] = t->id[j];
    t->d2[i] = t->d2[j];
    t->id[j] = id;
    t->d2[j] = d;
}

/* Fait descendre l'élément i dans le tas t->id[0 .. n). */
static void descendre(TasK *t, int i, int n)
{
    for (;;) {
        int g = 2 * i + 1, d = g + 1, max = i;
        if (g < n && t->d2[g] > t->d2[max]) max = g;
        if (d < n && t->d2[d] > t->d2[max]) max = d;
        if (max == i) return;
        echanger(t, i, max);
        i = max;
    }
}

void tas_proposer(TasK *t, int id, float d2)
{
    if (t->n < t->k) {
        /* Tas pas encore plein : on ajoute en bas et on fait remonter. */
        int i = t->n++;
        t->id[i] = id;
        t->d2[i] = d2;
        while (i > 0 && t->d2[(i - 1) / 2] < t->d2[i]) {
            echanger(t, i, (i - 1) / 2);
            i = (i - 1) / 2;
        }
    } else if (t->k > 0 && d2 < t->d2[0]) {
        /* Plus proche que le pire candidat : il le remplace. */
        t->id[0] = id;
        t->d2[0] = d2;
        descendre(t, 0, t->n);
    }
}

int tas_finir(TasK *t)
{
    /* Tri par tas : on place le maximum à la fin, puis on recommence. */
    for (int fin = t->n - 1; fin > 0; fin--) {
        echanger(t, 0, fin);
        descendre(t, 0, fin);
    }
    return t->n;
}

/* ------------------------------------------------------------------ */
/* Hasard : xorshift32 (Marsaglia, 2003)                               */
/* ------------------------------------------------------------------ */
static uint32_t etat = 12345u;

void alea_graine(uint32_t graine)
{
    etat = graine ? graine : 12345u;
}

uint32_t alea(void)
{
    etat ^= etat << 13;
    etat ^= etat >> 17;
    etat ^= etat << 5;
    return etat;
}

float alea_unif(float a, float b)
{
    /* 24 bits aléatoires -> réel dans [0, 1) */
    return a + (b - a) * (float)(alea() >> 8) * (1.0f / 16777216.0f);
}

float alea_gauss(void)
{
    /* Méthode de Box-Muller. */
    float u = alea_unif(1e-7f, 1.0f), v = alea_unif(0.0f, 1.0f);
    return sqrtf(-2.0f * logf(u)) * cosf(2.0f * PI_F * v);
}

/* ------------------------------------------------------------------ */
/* Temps                                                               */
/* ------------------------------------------------------------------ */
double chrono_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec * 1e-6;
}
