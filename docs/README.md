# Les documents

Sept documents, chacun avec un rôle précis. Le [README](../README.md) est la
vitrine ; ces fichiers vont plus loin.

| Document | Pour qui | Contenu |
|---|---|---|
| [01 · La vision](01-vision.md) | investisseur, partenaire | le problème, l'idée, le produit, le public, les pistes de modèle, la campagne |
| [02 · L'expérience](02-experience.md) | designer, curieux | chaque écran, chaque icône, chaque action, les caractères et leurs pouvoirs, les textes, les délais |
| [03 · La technique](03-technique.md) | ingénieur | pile, mémoire, tâches, Bluetooth, protocole, persistance, tests, sécurité |
| [04 · La fabrication](04-fabrication.md) | développeur, atelier | studio, variantes, compilation, flash, captures, dépannage |
| [05 · Les bugs](05-bugs.md) | ingénieur, investisseur technique | les bugs du projet : symptôme, mesure, cause, correctif, preuve |
| [06 · La feuille de route](06-feuille-de-route.md) | investisseur | état réel, chantiers, risques, ce que finance la campagne |
| [07 · Versionner](07-versionner.md) | mainteneur | convention de version, routine « met a jour », tags, cohérence |

## Trois lectures possibles

**Vous découvrez le projet** → [01](01-vision.md), puis [02](02-experience.md).

**Vous évaluez la technique** → [03](03-technique.md), puis [05](05-bugs.md) et
[06](06-feuille-de-route.md) (les limites y sont dites franchement).

**Vous voulez reconstruire ou maintenir** → [04](04-fabrication.md),
[07](07-versionner.md) et le [code](../code/README.md).

## Les images

Les maquettes de [`img/`](img/) sont des **reconstitutions fidèles** : les
positions, couleurs et textes viennent de `tamagoshi_app.cpp`, et les silhouettes
sont recalculées avec la même géométrie que le firmware. Elles sont régénérées
par [`tools/maquettes.py`](../tools/maquettes.py) ; les captures brutes de la
montre, elles, servent de preuve de rendu et ne sont pas dans ce dépôt.
