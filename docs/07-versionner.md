# 07 · Versionner ce dépôt

Le dépôt est la **référence de développement** du projet : il doit rester
lisible, à jour, et son historique doit raconter l'évolution. Ce document décrit
la convention et la routine de mise à jour.

---

## 1. Le principe

- La version du dépôt suit la version du firmware : **v0.17** du firmware =
  tag `v0.17.0` du dépôt.
- Une mise à jour = **un commit + un tag + un push**. Jamais de commit sans
  documentation à jour.
- Les images sont **régénérées** quand l'interface change, jamais retouchées à
  la main.
- Le code est **copié tel quel** depuis le projet ; on ne réécrit pas un fichier
  pour la vitrine.

---

## 2. La routine « met a jour »

Quand la demande « met a jour » arrive, la séquence est :

1. **Comparer** l'état du projet et l'état du dépôt (fichiers, version,
   captures).
2. **Copier** les sources modifiées dans `code/` (mêmes chemins, mêmes noms).
3. **Régénérer les maquettes** si l'interface a changé :
   `python tools/maquettes.py`.
4. **Mettre à jour** la documentation concernée : README, `docs/`, CHANGELOG.
5. **Vérifier** : liens, images, cohérence des chiffres (taille du binaire,
   nombre de tests, version).
6. **Commit** daté, **tag** `vX.Y.Z`, **push** sur `main`.

Le script [`tools/publier.ps1`](../tools/publier.ps1) fait les étapes 3 et 6, et
rappelle les étapes manuelles. Il ne devine pas le contenu : la rédaction reste
humaine.

---

## 3. La politique de version

| Changement | Version | Exemple |
|---|---|---|
| correction de bug sans changement visible | `PATCH` | v0.17.1 |
| fonctionnalité, écran, action | `MINOR` | v0.17.0 |
| rupture de format de sauvegarde ou de protocole | `MAJOR` (ou `MINOR` tant que le prototype n'est pas stable) | v1.0.0 |

Tant que le projet est un prototype, la version mineure porte les jalons
(v0.14, v0.15, v0.16, v0.17…). Le passage en **v1.0** marquera la première version
considérée comme stable pour la production.

---

## 4. Une branche par développement important

`main` est **l'état publié**. Un développement important — une fonctionnalité,
un changement de format, une refonte d'écran — se fait sur une branche dédiée,
puis se fusionne :

```powershell
git switch -c v0.17-personnalites
# ... commits ...
git push -u origin v0.17-personnalites

git switch main
git merge --no-ff v0.17-personnalites -m "Fusionne v0.17 — personnalités"
git tag -a v0.17.0 -m "v0.17 — les bébés ont un caractère"
git push origin main --tags
```

Pourquoi :

- l'historique de `main` montre **un point d'entrée par jalon** (le commit de
  fusion), pas une suite de petits commits intermédiaires ;
- la branche reste consultable après coup : on peut voir le travail tel qu'il a
  été fait ;
- une mise à jour purement documentaire peut rester sur `main` (pas de branche
  pour une virgule).

La demande « met a jour » précise s'il s'agit d'un développement important. Si
oui, la branche est créée et nommée `vX.Y-sujet` ; sinon, le commit va sur
`main`.

---

## 5. Le message de commit

Format court, en français, à l'impératif :

```
v0.17 — les bébés ont un caractère

- cinq caractères (piranha, neutre, terroriste, solaire, aura), 30 PV,
  un pouvoir à usage unique
- fiche au doigt, confirmation pour les attaques, cinq animations dessinées
- sauvegarde v5 (`perso`, `hp`, `used`, effet en cours), migration v4
- pouvoir rejoué par le BLE à l'heure du déclenchement, idempotent
- 1 576 vérifications, 0 échec
- documentation et maquettes à jour
```

Le corps liste **ce qui change pour le lecteur**, pas les fichiers touchés.

---

## 6. Les tags

```powershell
git tag -a v0.17.0 -m "v0.17 — les bébés ont un caractère"
git push origin main --tags
```

Les tags sont **annotés** et ne sont jamais déplacés. Si une correction doit
être publiée, on incrémente.

---

## 7. Ce qui doit rester cohérent

Avant chaque publication, vérifier :

| Point | Où |
|---|---|
| version du firmware | `VERSION`, `CHANGELOG.md`, README |
| nombre de vérifications | README, `docs/03`, `docs/05` |
| taille du binaire | README, `docs/03` |
| captures | `docs/img/`, référencées par le README |
| liens relatifs | README → `docs/`, `code/` |
| dates | CHANGELOG, tag |

Un chiffre faux dans une présentation technique coûte plus cher qu'un chiffre
manquant : en cas de doute, on écrit « non mesuré » plutôt qu'une estimation.

---

## 8. Les fichiers générés

| Fichier | Généré par | Versionné ? |
|---|---|---|
| `docs/img/*.png` | `tools/maquettes.py` | **oui** (le rendu doit être visible sur GitHub) |
| `build/` | compilation, rendu | non |
| `code/` | copie du projet | oui |
| `Montserrat.ttf` | téléchargé | non (dans `build/`, ignoré) |

Le rendu des maquettes utilise Chrome headless. Si la police ou Chrome changent,
les images peuvent varier de quelques pixels : c'est acceptable, elles ne sont
pas des preuves de rendu mais des **reconstitutions** — les captures brutes de
la montre restent la preuve.

---

## 9. En cas d'oubli

- **Un fichier de code a changé mais le dépôt non** : la première question à se
  poser est « est-ce que ça change ce que raconte le dépôt ? ». Si oui, mise à
  jour ; si non, on peut attendre le prochain jalon.
- **Une image est fausse** : on régénère, on ne retouche pas.
- **Un chiffre a bougé** (taille, tests) : on met à jour **partout** où il
  apparaît (README, `docs/03`, `docs/05`).
- **Une régression est découverte** : elle entre dans `docs/05-bugs.md` avec son
  symptôme et son correctif. C'est l'historique qui fait la crédibilité du
  projet.
