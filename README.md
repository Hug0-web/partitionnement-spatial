# Partitionnement spatial pour les jeux

Projet d'algorithmique en C. Il compare cinq structures pour retrouver vite les objets proches dans un monde 2D : force brute, grille uniforme, grille hachée, kd-tree (réajusté, reconstruit, hybride) et Sweep and Prune, plus une version parallèle de chacune.

- **Rapport complet** (modèle, algorithmes, tests, mesures, conclusions) : [RAPPORT.md](RAPPORT.md), ou [rapport.pdf](rapport.pdf) pour la version mise en page.
- **Diapositives de l'oral** : [Presentation partitionnement spatial.pptx](Presentation%20partitionnement%20spatial.pptx).

## Prérequis

| Outil | Version | Pour quoi |
|---|---|---|
| Compilateur C | C11 (gcc ou clang) | Obligatoire |
| `make` | n'importe laquelle | Obligatoire |
| Threads POSIX (`pthread`) | — | Obligatoire : Linux, macOS ou WSL sous Windows |
| Python 3 + matplotlib | Python ≥ 3.8 | Facultatif : seulement pour les courbes PNG |

Sous Windows, le plus simple est de passer par WSL (Ubuntu) :

```bash
sudo apt install build-essential python3-matplotlib
```

Sous macOS : `xcode-select --install`, puis `pip3 install matplotlib` si vous voulez les courbes.

## Démarrage rapide

```bash
git clone https://github.com/djibril1212/partitionnement-spatial.git
cd partitionnement-spatial/src
make          # compile ./spatial
make test     # 404 vérifications, doit finir par « 0 échec(s) »
```

## Commandes

Toutes les commandes se lancent depuis `src/`. Les mesures écrivent dans `resultats/` et les figures dans `figures/`, à la racine du projet. Ces deux dossiers sont créés automatiquement.

| Commande | Ce qu'elle fait | Fichiers produits |
|---|---|---|
| `make` | Compile le programme principal | `src/spatial` |
| `make test` | Compare chaque structure à la force brute (404 vérifications) | — |
| `make svg` | Dessine les structures | `figures/*.svg` |
| `make bench` | Mesures principales (500 à 50 000 objets, 4 scènes) | `resultats/mesures.csv` |
| `make dynamique` | Scène en mouvement, seuil du kd-tree hybride | `resultats/dynamique.csv`, `resultats/seuil_hybride.csv` |
| `make grille` | Effet de la taille des cases | `resultats/grille.csv` |
| `make etendue` | Monde de plus en plus étendu | `resultats/etendue.csv` |
| `make parallele` | 1, 2, 4 et 8 threads | `resultats/parallele.csv` |
| `make tout` | Tout ce qui précède (≈ 11 min sur un M1 Pro) | tous les fichiers ci-dessus |
| `make graphiques` | Courbes à partir des CSV (matplotlib) | `figures/*.png` |
| `make clean` | Supprime les fichiers compilés | — |

On peut aussi lancer le programme directement, **depuis la racine du projet** : `./src/spatial bench | dynamique | grille | etendue | parallele | svg | tout`.

**Ordre à respecter :** `make graphiques` lit les CSV, il faut donc d'abord lancer les mesures (`make tout`, ou au moins celles dont vous voulez la courbe). Sinon `graphiques.py` s'arrête avec `FileNotFoundError: resultats/....csv`.

**Pour des mesures fiables :** machine branchée, éveillée et peu chargée. Sur un Mac, lancez `caffeinate -di make tout` capot ouvert, sinon la mise en veille fausse les temps.

## Organisation du dépôt

```
partitionnement-spatial/
├── src/
│   ├── commun.c/.h     objets, géométrie, listes, tas des k voisins, hasard, chronomètre
│   ├── monde.c/.h      génération des scènes, déplacement des objets
│   ├── algos.c/.h      interface commune à toutes les structures
│   ├── naif.c          force brute
│   ├── grille.c/.h     grille uniforme
│   ├── hachage.c/.h    grille hachée (spatial hashing)
│   ├── kdtree.c/.h     kd-tree : réajusté, reconstruit ou hybride
│   ├── sap.c           Sweep and Prune
│   ├── parallele.c/.h  version parallèle (threads POSIX)
│   ├── bench.c/.h      campagnes de mesures
│   ├── visu.c/.h       figures SVG
│   ├── tests.c         tests automatiques (exécutable séparé ./tests)
│   ├── main.c          point d'entrée de ./spatial
│   └── Makefile
├── graphiques.py       courbes PNG à partir des CSV
├── resultats/          généré : mesures CSV
├── figures/            généré : SVG des structures, PNG des mesures
├── RAPPORT.md          le rapport
├── rapport.pdf         le rapport mis en page
├── Presentation partitionnement spatial.pptx
└── README.md           ce fichier
```

Chaque structure implémente la même interface, déclarée dans `algos.h` : `construire`, `requete_rect`, `requete_cercle`, `kppv`, `paires`, `mettre_a_jour` et `memoire`. Pour ajouter une structure, on écrit ces fonctions dans une variable `Algo`, on l'ajoute au tableau `TOUS_LES_ALGOS` de `algos.c` et on augmente `NB_ALGOS` dans `algos.h` : les tests et les mesures parcourent ce tableau, donc ils la prennent en compte sans autre changement.

Le `Makefile` compile avec `-ffp-contract=off`. Ce n'est pas un oubli : sans cette option, les arrondis peuvent différer d'un fichier à l'autre, et les tests contre la force brute échouent.

## Répartition du travail

| Membre | Partie |
|---|---|
| Djibril | Force brute, grille uniforme, grille hachée (`naif.c`, `grille.c/.h`, `hachage.c/.h`) |
| Hugo | kd-tree, Sweep and Prune, tests (`kdtree.c/.h`, `sap.c`, `tests.c`) |
| Staël | Version parallèle, courbes, présentation (`parallele.c/.h`, `graphiques.py`, diapositives) |

## Problèmes fréquents

- **`FileNotFoundError: resultats/....csv`** en lançant `graphiques.py` : les mesures n'ont pas été lancées, ou le script n'est pas lancé depuis la racine. Faites `cd src && make tout && make graphiques`.
- **`git status` montre des dizaines de fichiers modifiés sous Windows** alors que rien n'a changé : ce sont les fins de ligne (CRLF). Lancez `git config --global core.autocrlf true` puis `git checkout -- .`. Ne commitez pas ces changements.
- **`pthread.h` introuvable sous Windows** : compilez dans WSL, pas avec MinGW/MSVC.
