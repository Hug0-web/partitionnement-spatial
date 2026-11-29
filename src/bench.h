#ifndef BENCH_H
#define BENCH_H

/* Mesures statiques : 4 types de scènes × 7 tailles × 7 algorithmes.
 * Écrit resultats/mesures.csv. */
void bench_principal(void);

/* Scène dynamique : 300 pas de simulation, mise à jour + collisions à
 * chaque pas, puis étude du seuil du kd-tree hybride.
 * Écrit resultats/dynamique.csv et resultats/seuil_hybride.csv. */
void bench_dynamique(void);

/* Influence de la taille des cellules de la grille.
 * Écrit resultats/grille.csv. */
void bench_grille(void);

/* Monde de plus en plus étendu (même nombre d'objets) : grille, grille
 * hachée et kd-tree. Écrit resultats/etendue.csv. */
void bench_etendue(void);

/* Version parallèle : collisions et voisins de tous les objets avec
 * 1, 2, 4 et 8 fils. Écrit resultats/parallele.csv. */
void bench_parallele(void);

#endif
