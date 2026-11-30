/*
 * Génération des scènes de test et déplacement des objets.
 */
#ifndef MONDE_H
#define MONDE_H

#include "commun.h"

#define RAYON_BASE      1.0f
#define AIRE_PAR_OBJET  100.0f   /* densité moyenne : un objet pour 10 × 10 unités */

typedef enum { REPART_UNIFORME, REPART_AMAS } Repartition;
typedef enum { TAILLE_HOMOGENE, TAILLE_VARIABLE } Tailles;

typedef struct {
    int n;                  /* nombre d'objets */
    Repartition repart;
    Tailles tailles;
    float vitesse;          /* vitesse maximale, en unités par pas */
    uint32_t graine;
    float etendue;          /* côté du monde multiplié par ce facteur (0 ou 1 : normal).
                               Les amas gardent leur densité : le monde devient
                               très vide, comme un grand monde ouvert. */
} Scenario;

/* Le monde est un carré dont la taille grandit avec n, pour garder la
 * même densité moyenne : on mesure l'effet du nombre d'objets, pas
 * celui d'une scène de plus en plus encombrée.
 *
 * Uniforme : centres tirés uniformément dans le monde.
 * Amas     : groupes de 250 objets autour de centres aléatoires (loi
 *            normale), environ 12 % du monde occupé, le reste vide.
 * Homogène : rayon 1 pour tous.
 * Variable : 95 % de petits objets (rayon 0,5 à 1,5) et 5 % de gros
 *            (rayon 4 à 15), comme des personnages et des bâtiments. */
void monde_generer(Monde *m, const Scenario *s);
void monde_liberer(Monde *m);

/* Un pas de simulation : chaque objet avance de sa vitesse et rebondit
 * sur les bords du monde. */
void monde_deplacer(Monde *m);

const char *nom_repartition(Repartition r);
const char *nom_tailles(Tailles t);

#endif
