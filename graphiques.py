"""Graphiques des mesures (facultatif, le programme C n'en a pas besoin).

    python3 graphiques.py        (après ./src/spatial tout)

Lit resultats/*.csv et écrit figures/*.png. Nécessite matplotlib.
"""
import csv
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")  # pas de fenêtre, seulement des fichiers
import matplotlib.pyplot as plt

COULEURS = {
    "naif": "#757575",
    "grille": "#1e88e5",
    "grille-hachee": "#8e24aa",
    "kdtree-reajuste": "#fb8c00",
    "kdtree-reconstruit": "#e53935",
    "kdtree-hybride": "#6d4c41",
    "sweep-and-prune": "#43a047",
}
SCENES = [("uniforme", "homogene"), ("uniforme", "variable"),
          ("amas", "homogene"), ("amas", "variable")]
# Les trois variantes du kd-tree ne diffèrent qu'à la mise à jour : on
# n'en trace qu'une, sauf pour la mise à jour.
VARIANTES_KD = {"kdtree-reajuste", "kdtree-hybride"}
# Noms lisibles des scènes pour les titres (les CSV gardent les codes courts).
REPARTITIONS = {"uniforme": "répartition uniforme", "amas": "objets en amas"}
TAILLES = {"homogene": "tailles homogènes", "variable": "tailles variables"}


def scene(rep, tai):
    return f"{REPARTITIONS.get(rep, rep)}, {TAILLES.get(tai, tai)}"


def lire(chemin):
    with open(chemin, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def enregistrer(fig, nom):
    fig.tight_layout()
    fig.savefig(f"figures/{nom}.png", dpi=110)
    plt.close(fig)
    print(f"  figures/{nom}.png")


def mesures_statiques():
    lignes = lire("resultats/mesures.csv")
    metriques = [
        ("construction_ms", "Construction (ms)"),
        ("rect_us", "Zone rectangulaire 20×20 (µs par requête)"),
        ("cercle_us", "Zone circulaire r = 10 (µs par requête)"),
        ("kppv_us", "10 plus proches voisins (µs par requête)"),
        ("paires_ms", "Toutes les collisions (ms)"),
        ("maj_ms", "Mise à jour après un pas (ms)"),
        ("memoire_ko", "Mémoire de la structure (Ko)"),
    ]
    for cle, titre in metriques:
        fig, axes = plt.subplots(2, 2, figsize=(11, 8), sharex=True)
        for ax, (rep, tai) in zip(axes.flat, SCENES):
            series = defaultdict(list)
            for l in lignes:
                if l["repartition"] == rep and l["tailles"] == tai:
                    if cle != "maj_ms" and l["algo"] in VARIANTES_KD:
                        continue
                    series[l["algo"]].append((int(l["n"]), float(l[cle])))
            for algo, pts in series.items():
                pts.sort()
                xs, ys = zip(*pts)
                if max(ys) <= 0:      # la force brute n'a ni mémoire ni mise à jour
                    continue
                nom = "kdtree" if (cle != "maj_ms" and algo == "kdtree-reconstruit") else algo
                ax.plot(xs, ys, "o-", color=COULEURS.get(algo), label=nom, ms=4)
            ax.set_xscale("log")
            ax.set_yscale("log")
            ax.set_title(scene(rep, tai), fontsize=10)
            ax.grid(True, which="both", alpha=0.3)
        for ax in axes[1]:
            ax.set_xlabel("nombre d'objets n")
        axes[0][0].legend(fontsize=8)
        fig.suptitle(titre)
        enregistrer(fig, f"mesures_{cle}")


def scene_dynamique():
    lignes = lire("resultats/dynamique.csv")
    scenes = sorted({(l["repartition"], l["tailles"]) for l in lignes}, reverse=True)
    fig, axes = plt.subplots(1, len(scenes), figsize=(12, 4.5))
    for ax, (rep, tai) in zip(axes, scenes):
        series = defaultdict(list)
        for l in lignes:
            if (l["repartition"], l["tailles"]) == (rep, tai):
                series[l["algo"]].append((int(l["pas"]),
                                          float(l["maj_ms"]) + float(l["paires_ms"])))
        for algo, pts in series.items():
            pts.sort()
            xs = [p for p, _ in pts]
            ys = [t for _, t in pts]
            # moyenne glissante sur 10 pas pour lisser le bruit de mesure
            lisse = [sum(ys[max(0, i - 9):i + 1]) / len(ys[max(0, i - 9):i + 1])
                     for i in range(len(ys))]
            ax.plot(xs, lisse, color=COULEURS.get(algo), label=algo)
        ax.set_yscale("log")
        ax.set_xlabel("pas de simulation")
        ax.set_title(scene(rep, tai), fontsize=10)
        ax.grid(True, which="both", alpha=0.3)
    axes[0].set_ylabel("mise à jour + collisions (ms par pas,\nmoyenne glissante sur 10 pas)")
    axes[0].legend(fontsize=8, title="structure", title_fontsize=8)
    fig.suptitle("Scène dynamique, 10 000 objets en mouvement : coût total à chaque pas")
    enregistrer(fig, "dynamique")


def seuil_hybride():
    lignes = lire("resultats/seuil_hybride.csv")
    fig, ax = plt.subplots(figsize=(6.5, 4))
    for rep, tai in [("uniforme", "homogene"), ("amas", "variable")]:
        pts = sorted((float(l["seuil"]), float(l["total_ms_par_pas"]), int(l["reconstructions"]))
                     for l in lignes if (l["repartition"], l["tailles"]) == (rep, tai))
        ligne, = ax.plot([p[0] for p in pts], [p[1] for p in pts], "o-", label=scene(rep, tai))
        for s, t, nb in pts:
            ax.annotate(str(nb), (s, t), textcoords="offset points", xytext=(4, 4),
                        fontsize=7, color=ligne.get_color())
    ax.set_xscale("log")
    ax.set_xlabel("seuil (somme des aires des feuilles / valeur après construction)")
    ax.set_ylabel("mise à jour + collisions (ms par pas)")
    ax.set_title("kd-tree hybride, 10 000 objets, 300 pas\n(nombre de reconstructions annoté)",
                 fontsize=10)
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(fontsize=8)
    enregistrer(fig, "seuil_hybride")


def monde_etendu():
    lignes = lire("resultats/etendue.csv")
    structures = []
    for l in lignes:
        if l["structure"] not in structures:
            structures.append(l["structure"])
    couleurs = {"grille (côté auto)": "#90caf9", "grille (côté 15)": "#1e88e5",
                "grille hachée": "#8e24aa", "kdtree-reconstruit": "#e53935"}
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.3))
    for cle, ax, titre in [("memoire_ko", axes[0], "Mémoire de la structure (Ko)"),
                           ("paires_ms", axes[1], "Toutes les collisions (ms)")]:
        for st in structures:
            pts = sorted((float(l["etendue"]), float(l[cle])) for l in lignes if l["structure"] == st)
            ax.plot(*zip(*pts), "o-", color=couleurs.get(st), label=st, ms=4)
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.set_xlabel("côté du monde × facteur (surface × facteur²)")
        ax.set_title(titre, fontsize=10)
        ax.grid(True, which="both", alpha=0.3)
    axes[0].legend(fontsize=8)
    fig.suptitle("10 000 objets en amas dans un monde de plus en plus étendu")
    enregistrer(fig, "etendue")


def parallele():
    lignes = lire("resultats/parallele.csv")
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.3), sharey=True)
    for ax, (rep, tai) in zip(axes, [("uniforme", "homogene"), ("amas", "variable")]):
        series = defaultdict(dict)
        for l in lignes:
            if (l["repartition"], l["tailles"]) == (rep, tai) and l["operation"] == "paires":
                series[l["algo"]][int(l["fils"])] = float(l["ms"])
        fils = sorted(next(iter(series.values())).keys())
        ax.plot(fils, fils, "k--", lw=1, label="idéal")
        for algo, t in series.items():
            ax.plot(fils, [t[1] / t[f] for f in fils], "o-", color=COULEURS.get(algo), label=algo)
        ax.set_xlabel("nombre de fils d'exécution")
        ax.set_title(f"Collisions, 50 000 objets, {scene(rep, tai)}", fontsize=10)
        ax.set_xticks(fils)
        ax.grid(True, alpha=0.3)
    axes[0].set_ylabel("accélération (temps 1 fil / temps n fils)")
    axes[0].legend(fontsize=8)
    enregistrer(fig, "parallele")


def taille_cellules():
    lignes = lire("resultats/grille.csv")
    scenes = []
    for l in lignes:
        if (l["repartition"], l["tailles"]) not in scenes:
            scenes.append((l["repartition"], l["tailles"]))
    fig, axes = plt.subplots(1, 3, figsize=(13, 4))
    for cle, ax, titre in [("paires_ms", axes[0], "Collisions (ms)"),
                           ("rect_us", axes[1], "Zone 20×20 (µs)"),
                           ("memoire_ko", axes[2], "Mémoire (Ko)")]:
        for rep, tai in scenes:
            pts = sorted((float(l["cellule"]), float(l[cle])) for l in lignes
                         if (l["repartition"], l["tailles"]) == (rep, tai) and l["auto"] == "0")
            auto = [(float(l["cellule"]), float(l[cle])) for l in lignes
                    if (l["repartition"], l["tailles"]) == (rep, tai) and l["auto"] == "1"]
            ligne, = ax.plot(*zip(*pts), "o-", ms=4, label=scene(rep, tai))
            ax.plot(*zip(*auto), "*", ms=14, color=ligne.get_color())
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.set_xlabel("côté des cellules")
        ax.set_title(titre, fontsize=10)
        ax.grid(True, which="both", alpha=0.3)
    axes[0].legend(fontsize=8, title="étoile = choix automatique", title_fontsize=8)
    fig.suptitle("Grille uniforme, 10 000 objets : influence de la taille des cellules")
    enregistrer(fig, "grille_taille")


if __name__ == "__main__":
    mesures_statiques()
    scene_dynamique()
    seuil_hybride()
    taille_cellules()
    monde_etendu()
    parallele()
