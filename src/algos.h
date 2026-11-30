/*
 * Interface commune à toutes les structures de partitionnement.
 *
 * Chaque algorithme fournit le même jeu de fonctions : le banc de
 * mesures et les tests les manipulent sans connaître leur fonctionnement.
 * Les structures ne copient pas les objets : elles stockent des indices
 * dans m->obj et relisent les positions au moment des requêtes.
 */
#ifndef ALGOS_H
#define ALGOS_H

#include "commun.h"

typedef struct {
    const char *nom;

    /* Construit la structure pour les objets du monde. */
    void *(*construire)(const Monde *m);
    void  (*liberer)(void *s);

    /* Ajoutent à res les indices des objets qui touchent la zone. */
    void (*requete_rect)(void *s, const Monde *m, Rect zone, ListeInt *res);
    void (*requete_cercle)(void *s, const Monde *m, float cx, float cy, float rayon, ListeInt *res);

    /* Les k objets dont le centre est le plus proche de (x, y), triés
     * par distance croissante. Renvoie leur nombre (min(k, n)). */
    int (*kppv)(void *s, const Monde *m, float x, float y, int k, int *ids, float *d2);

    /* Ajoute à res les paires d'objets en collision.
     * Avec part = 0 et nb_parts = 1 : toutes les paires. Sinon, seulement
     * la part numéro « part » d'un découpage du travail en nb_parts
     * morceaux disjoints : c'est ce qui permet de répartir le calcul sur
     * plusieurs cœurs (parallele.c). La structure n'est que lue : plusieurs
     * fils d'exécution peuvent l'interroger en même temps. */
    void (*paires)(void *s, const Monde *m, int part, int nb_parts, ListePaires *res);

    /* À appeler après le déplacement des objets (même nombre d'objets). */
    void (*mettre_a_jour)(void *s, const Monde *m);

    /* Mémoire occupée par la structure, en octets (hors objets). */
    size_t (*memoire)(const void *s);
} Algo;

extern const Algo ALGO_NAIF;               /* force brute (référence) */
extern const Algo ALGO_GRILLE;             /* grille uniforme */
extern const Algo ALGO_KDTREE_REAJUSTE;    /* kd-tree, boîtes réajustées à la mise à jour */
extern const Algo ALGO_KDTREE_RECONSTRUIT; /* kd-tree, reconstruit à la mise à jour */
extern const Algo ALGO_KDTREE_HYBRIDE;     /* kd-tree, réajusté puis reconstruit s'il se dégrade */
extern const Algo ALGO_HACHAGE;            /* grille hachée (spatial hashing) */
extern const Algo ALGO_SAP;                /* Sweep and Prune (balayage sur x) */

#define NB_ALGOS 7
extern const Algo *const TOUS_LES_ALGOS[NB_ALGOS];

#endif
