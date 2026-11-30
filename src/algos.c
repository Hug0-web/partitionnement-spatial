/* Liste des algorithmes comparés, dans l'ordre d'affichage. */
#include "algos.h"

const Algo *const TOUS_LES_ALGOS[NB_ALGOS] = {
    &ALGO_NAIF, &ALGO_GRILLE, &ALGO_HACHAGE, &ALGO_KDTREE_REAJUSTE,
    &ALGO_KDTREE_RECONSTRUIT, &ALGO_KDTREE_HYBRIDE, &ALGO_SAP
};
