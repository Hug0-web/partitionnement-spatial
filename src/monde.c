#include "monde.h"

#include <stdlib.h>

#define OBJETS_PAR_AMAS      250
#define AIRE_PAR_OBJET_AMAS  12.0f   /* densité à l'intérieur d'un amas */

static float rayon_aleatoire(Tailles t)
{
    if (t == TAILLE_HOMOGENE) return RAYON_BASE;
    if (alea() % 100 < 95) return alea_unif(0.5f, 1.5f) * RAYON_BASE;
    return alea_unif(4.0f, 15.0f) * RAYON_BASE;
}

/* Ramène v dans [bas, haut] (au milieu si l'intervalle est vide). */
static float borner(float v, float bas, float haut)
{
    if (bas > haut) return (bas + haut) / 2;
    return v < bas ? bas : (v > haut ? haut : v);
}

void monde_generer(Monde *m, const Scenario *s)
{
    alea_graine(s->graine);
    int n = s->n > 0 ? s->n : 0;
    m->n = n;
    float facteur = s->etendue > 0 ? s->etendue : 1.0f;
    m->largeur = m->hauteur = facteur * sqrtf(AIRE_PAR_OBJET * (float)(n > 0 ? n : 1));
    m->obj = xmalloc((size_t)(n > 0 ? n : 1) * sizeof *m->obj);
    float W = m->largeur, H = m->hauteur;

    /* Centres des amas. L'écart-type est choisi pour que 250 objets
     * occupent un disque de rayon 2σ à raison de 12 unités² par objet. */
    int nb_amas = (n + OBJETS_PAR_AMAS - 1) / OBJETS_PAR_AMAS;
    if (nb_amas < 1) nb_amas = 1;
    float sigma = sqrtf(AIRE_PAR_OBJET_AMAS * OBJETS_PAR_AMAS / PI_F) / 2;
    float *ax = xmalloc((size_t)nb_amas * sizeof *ax);
    float *ay = xmalloc((size_t)nb_amas * sizeof *ay);
    for (int a = 0; a < nb_amas; a++) {
        ax[a] = alea_unif(0.1f * W, 0.9f * W);
        ay[a] = alea_unif(0.1f * H, 0.9f * H);
    }

    for (int i = 0; i < n; i++) {
        Objet *o = &m->obj[i];
        o->r = rayon_aleatoire(s->tailles);
        float x, y;
        if (s->repart == REPART_UNIFORME) {
            x = alea_unif(0, W);
            y = alea_unif(0, H);
        } else {
            int a = (int)(alea() % (uint32_t)nb_amas);
            x = ax[a] + sigma * alea_gauss();
            y = ay[a] + sigma * alea_gauss();
        }
        o->x = borner(x, o->r, W - o->r);
        o->y = borner(y, o->r, H - o->r);
        float angle = alea_unif(0, 2 * PI_F), v = alea_unif(0, s->vitesse);
        o->vx = v * cosf(angle);
        o->vy = v * sinf(angle);
    }
    free(ax);
    free(ay);
}

void monde_liberer(Monde *m)
{
    free(m->obj);
    m->obj = NULL;
    m->n = 0;
}

void monde_deplacer(Monde *m)
{
    for (int i = 0; i < m->n; i++) {
        Objet *o = &m->obj[i];
        o->x += o->vx;
        o->y += o->vy;
        if (o->x < o->r)                   { o->x = o->r;                o->vx = fabsf(o->vx); }
        else if (o->x > m->largeur - o->r) { o->x = m->largeur - o->r;   o->vx = -fabsf(o->vx); }
        if (o->y < o->r)                   { o->y = o->r;                o->vy = fabsf(o->vy); }
        else if (o->y > m->hauteur - o->r) { o->y = m->hauteur - o->r;   o->vy = -fabsf(o->vy); }
    }
}

const char *nom_repartition(Repartition r)
{
    return r == REPART_UNIFORME ? "uniforme" : "amas";
}

const char *nom_tailles(Tailles t)
{
    return t == TAILLE_HOMOGENE ? "homogene" : "variable";
}
