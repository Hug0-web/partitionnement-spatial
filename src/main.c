/*
 * Partitionnement spatial pour les jeux : force brute, grille uniforme,
 * grille hachée, kd-tree et Sweep and Prune.
 *
 *   ./src/spatial bench       mesures statiques  -> resultats/mesures.csv
 *   ./src/spatial dynamique   scène en mouvement -> resultats/dynamique.csv
 *   ./src/spatial grille      taille des cellules -> resultats/grille.csv
 *   ./src/spatial etendue     monde très étendu  -> resultats/etendue.csv
 *   ./src/spatial parallele   plusieurs cœurs    -> resultats/parallele.csv
 *   ./src/spatial svg         figures            -> figures/(nom).svg
 *   ./src/spatial tout        tout ce qui précède
 *
 * À lancer depuis la racine du projet (ou via make dans src/).
 */
#define _POSIX_C_SOURCE 200112L   /* mkdir */

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "bench.h"
#include "visu.h"

static void usage(const char *prog)
{
    fprintf(stderr, "Usage : %s bench | dynamique | grille | etendue | parallele | svg | tout\n", prog);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        usage(argv[0]);
        return 2;
    }
    const char *mode = argv[1];
    int tout = strcmp(mode, "tout") == 0;
    if (!tout && strcmp(mode, "bench") != 0 && strcmp(mode, "dynamique") != 0
        && strcmp(mode, "grille") != 0 && strcmp(mode, "etendue") != 0
        && strcmp(mode, "parallele") != 0 && strcmp(mode, "svg") != 0) {
        usage(argv[0]);
        return 2;
    }
    /* Dossiers de sortie (déjà présents : pas d'erreur). */
    mkdir("resultats", 0755);
    mkdir("figures", 0755);

    if (tout || strcmp(mode, "svg") == 0) visu_svg();
    if (tout || strcmp(mode, "bench") == 0) bench_principal();
    if (tout || strcmp(mode, "dynamique") == 0) bench_dynamique();
    if (tout || strcmp(mode, "grille") == 0) bench_grille();
    if (tout || strcmp(mode, "etendue") == 0) bench_etendue();
    if (tout || strcmp(mode, "parallele") == 0) bench_parallele();
    return 0;
}
