# Journal des versions

Le dépôt suit la version du firmware. Chaque entrée décrit **ce qui change pour
le lecteur** ; le détail technique est dans [`docs/05-bugs.md`](docs/05-bugs.md).

---

## v0.19 — 2026-12-05 · Cache-cache

**Le jalon.** La montre ne sert plus seulement à raconter une relation : elle
peut **se cacher**. Une tuile « Cache-cache » ouvre une page qui écoute les
annonces BLE de l'autre montre et affiche une distance estimée, un état, une
barre et un bip de proximité. À un mètre tenu une seconde : **TROUVE !**

- **Distance par RSSI** : `tama_ble_live_rssi()` expose la dernière annonce
  entendue (identifiant, RSSI, âge). Modèle log-distance (`−52 dBm` à 1 m,
  `n = 2,2`), mesure lissée (72/28), barre logarithmique (0,3 → 15,5 m).
- **États** : `glacial`, `tiede`, `chaud`, `tres chaud`, `brulant`, `TROUVE !`,
  `signal perdu` (3 s sans annonce).
- **Bip** : 6 ms à 1,4 kHz, de 90 ms à 1,6 s selon la distance ; silence écrit
  entre deux bips, muet si le codec manque.
- **Aucun effet sur le couple** : aucun message, aucune sauvegarde, aucun PV.
- **Accueil réorganisé** : trois tuiles en haut (cache-cache, partenaire,
  marier), trois en bas ; « Chercher » devient « Partenaire ».
- **Trois bugs audio corrigés** : onde carrée à 3 kHz stridente, DMA qui rejoue
  le dernier tampon (sifflement continu), codec coupé en plein flux.
- Binaire **6 613 392 octets** ; 1 576 vérifications, 0 échec (le cœur est
  inchangé).

**Publication du dépôt** : branche `v0.19-cache-cache`, deux nouvelles maquettes
(jeu en cours, trouvé), accueil et planche des tuiles mis à jour, documentation
et journal des bugs complétés.

## v0.18 — 2026-12-04 · Les pouvoirs traversent le BLE

**Le jalon.** La mise en face de deux montres a révélé trois bugs que la montre
seule ne pouvait pas montrer. Le pouvoir est désormais **rejoué sur le bon
bébé**, ou **montré** quand ce n'est pas le nôtre.

- **Trois bugs corrigés** : le récepteur rejouait un identifiant qu'il n'avait
  pas (et acquittait sans rien afficher) ; deux bébés différents portaient le
  même numéro, si bien qu'une aura s'appliquait en terroriste ; le terroriste
  mourait avant l'envoi et le message partait sans caractère.
- Le `POWER` transporte le **génome** et le **caractère figé avant le tir**. À
  la réception : même génome → rejeu sur la collection ; sinon → **carte
  miroir** (même animation, nom du compagnon, rien appliqué, aucune sauvegarde).
- **Acquittement réparé** : le lien est refermé après l'envoi, comme pour le
  mariage, sinon l'`ACK` n'arrive jamais. Délais 6 s / 12 s, balayage de 4 s si
  le pair a quitté le cache.
- **Les vignettes respirent** (1,00 ↔ 1,04, décalées) ; pendant une action,
  l'aura fait battre un halo, la piranha fait trembler sa victime, les pouvoirs
  instantanés font passer une onde.
- **La carte d'action tourne en boucle** tant qu'elle est ouverte, avec un
  **compte à rebours vivant** pour l'aura et la piranha (`piranha - 17 min 32 s`).
- Binaire 6 559 984 octets ; 1 576 vérifications, 0 échec (le cœur est inchangé).

**Publication du dépôt** : branche `v0.18-ble-pouvoirs`, deux nouvelles
maquettes (carte miroir, pouvoir long), documentation et journal des bugs mis à
jour.

## v0.17 — 2026-12-04 · Les bébés ont un caractère

**Le jalon.** Chaque bébé reçoit, à sa conception, **un caractère** tiré de son
génome — piranha, neutre, terroriste, solaire ou aura — révélé à la naissance et
activé en touchant sa vignette. Cinq pouvoirs, **un seul usage**.

- **30 points de vie** par bébé : barre sur la vignette (verte, jaune, rouge),
  fiche détaillée au doigt (caractère, PV, bouton **Activer**).
- **piranha** : −3 PV par minute au premier bébé vivant, pendant 30 minutes ;
  **terroriste** : −80 % à tous les autres, et meurt ; **solaire** : rend 30 PV à
  toute la collection ; **aura** : protège la collection 30 minutes ; **neutre** :
  rien du tout.
- **Piranha et terroriste redemandent confirmation.** Un seul effet à la fois ;
  une aura annule une piranha **sans la consumer**.
- **Cinq animations dessinées** (mâchoire, trois points, explosion, soleil,
  anneaux) : zéro octet de flash.
- Le pouvoir est **rejoué** par le BLE à l'heure du déclenchement, pas transmis :
  la montre qui le reçoit arrive au même état. Un pouvoir reçu deux fois est
  reconnu et simplement acquitté.
- **La piranha continue montre éteinte** et se rattrape au rallumage, avec un
  rattrapage borné.
- Sauvegarde **v5** (`perso`, `hp`, `used` par bébé + l'effet en cours), migration
  v4 automatique : caractère tiré du génome, PV rendus pleins.
- **1 576 vérifications, 0 échec**, dont `personnalites et pouvoirs` et la
  relecture d'une sauvegarde v4.

**Publication du dépôt** : développement mené sur la branche
`v0.17-personnalites`, trois nouvelles maquettes (fiche, pouvoir, planche des
caractères), documentation et feuille de route mises à jour.

## v0.16 — 2026-12-02 · Dix silhouettes

**Le jalon.** Chaque bébé a désormais **sa forme** en plus de sa teinte : rond,
œuf, carré arrondi, triangle, étoile, cœur, hexagone, goutte, fleur, losange.
Dix formes et dix teintes, tirées du génome, jamais deux fois les mêmes dans une
portée : à dix bébés, la collection montre les dix silhouettes et les dix
couleurs, chacune une fois.

- Les silhouettes sont **dessinées** : quelques centaines d'octets de code,
  contre 72 Ko de flash par image animée.
- Le visage est posé dans une **boîte propre à chaque forme** (sinon les yeux du
  triangle ou de la goutte débordent).
- La carte « Naissance ! » montre **le bébé en grand** (150 px), sa forme et sa
  couleur, au lieu de l'animation du compagnon teintée.
- Sauvegarde **v4** : un octet `shape` par bébé ; une mémoire v3 se relit, les
  teintes sont conservées et les silhouettes attribuées à la lecture.
- Trois défauts corrigés en regardant les captures à l'échelle 1:1 : coutures en
  rayons, goutte à un seul flanc, joues invisibles sur les bébés roses.
- **1 483 vérifications, 0 échec**, dont la relecture d'une sauvegarde v3.

**Publication du dépôt** : première version publique de la présentation
technique (README, sept documents, maquettes, code).

## v0.15 — 2026-12-02 · Le compte à rebours des deux côtés

- La montre qui **reçoit** la demande de bébé prévenait son écran **après** avoir
  répondu (l'envoi peut reprendre trois fois) : une grossesse en mémoire, rien à
  l'écran. Ordre corrigé : **état → écran → réponse**.
- La page « Bebes » **se répare toute seule** si la carte de grossesse manque.
- Le compte à rebours est **journalisé une fois par minute**, pour prouver quelle
  montre ne l'a pas.
- Demande de bébé **idempotente** : nonce de réponse déterministe, renvoi à 9 s,
  confirmation au lieu d'un refus « déjà enceinte ».
- **Bouton retour** des pages « Bebes » et « Réseau » déplacé : cible de 62 × 62,
  rond à 22 px du bord.
- Refus de grossesse journalisés avec leur raison.

## v0.14 — 2026-12-02 · La portée

- Les bébés deviennent une **collection de dix**, chacun avec sa couleur et son
  visage dessinés (zéro octet de flash par bébé).
- « Faire un bebe » ouvre une **grossesse d'une heure** : l'œuf porte la couleur
  du bébé à venir, un compte à rebours et une barre l'accompagnent.
- Naissance automatique, **même montre éteinte** (échéance absolue), avec la
  carte « Naissance ! ».
- Sauvegarde **v3** : le bébé unique devient une liste, migration v1/v2.
- **Le divorce efface les bébés et la grossesse.**
- Tests du cœur exécutés **sur la montre** (1 437 vérifications).

## v0.13 — 2026-11-28 · Plus de redémarrage pendant une demande

- Liste des partenaires reconstruite **seulement** quand un pair change, et
  **jamais pendant qu'un doigt est posé**.
- Recherche BLE arrêtée à l'échéance, quelle que soit la page.
- Un envoi **coupe le lien entrant** et repart en client, avec trois essais.
- Tâche de travail à 10 Ko ; pile NimBLE à 8 Ko ; décodage hors du callback.
- Le démarrage note la **cause du démarrage précédent** (`panic`, `watchdog`,
  `tension trop basse`, `USB`…).

## v0.12 — 2026-11-28 · Mariage et combat deviennent des scènes

- Chaque montre a **son animation** de mariage et de combat, compilée dans le
  firmware, et une seule surcouche sert aux trois actions.
- Le combat n'est plus automatique : l'autre montre doit **accepter**.
- Verdict `GAGNE` / `PERDU` / `EGALITE` et PV restants, identiques des deux côtés.
- « Fermer » toujours présent, y compris quand l'autre ne répond pas.
- Partition de l'application portée à **14 Mo** pour les trois scènes.

## v0.11 — 2026-11-28 · Divorcer devient une scène

- Animation de divorce propre à chaque montre.
- Effacement de la mémoire du couple des deux côtés, retour à « célibataire ».
- Le divorce n'exige plus d'être marié.

## v0.10 — 2026-11-27 · Le partenaire survit à l'extinction

- Le partenaire choisi est écrit en NVS au moment du choix (schéma v2, migration
  automatique) et repris au démarrage.
- La recherche BLE part toute seule à l'ouverture.
- L'état est aussi écrit à la fermeture de l'application.

## v0.9 — 2026-11-27 · Le nom suit la variable

- « Marie avec … » et « Divorce de … » affichent le nom **actuellement annoncé**
  par l'autre montre, au lieu d'un nom figé au mariage.
- Procédure « nouvelle paire » (jasi / jasi2) documentée.

## v0.8 — 2026-11-27 · Le compagnon s'annonce

- L'advertising porte le **nom du compagnon** (11 octets, UTF-8 respecté) au lieu
  de `TP-XXXX` : la découverte affiche « Maki » / « Sushi ».
- Le nom technique reste le repli.

## v0.7 — 2026-11-27 · Garde-fou de fraîcheur

- `dist/<montre>/build.json` porte les empreintes du GIF, de l'icône, du nom et
  du binaire.
- Le flash refuse un binaire dépassé ; le panneau grise « Flasher » et dit
  pourquoi.
- Empreintes calculées en .NET (le `Get-FileHash` du plugin n'existait pas).

## v0.6 — 2026-11-15 · Le studio

- Panneau web `studio/` : deux écrans 410 × 502 à l'échelle 1:1, avec le vrai GIF
  et la vraie icône.
- Nom du compagnon, dépôt de fichiers, compilation et flash depuis le panneau.

## v0.5 — 2026-11-15 · Variantes et atelier

- Icône réseau retirée de l'accueil ; bouton « Fermer » de la recherche réparé.
- Variantes `montre1` / `montre2` et atelier `plugin/tamagoshi.ps1`.

## v0.4 — 2026-11-15 · Les icônes deviennent des tuiles

- Tuiles de 78 × 66 (pictogramme + légende), le dessin décoratif ne capte plus
  l'appui.
- Événement lu sur la cible courante ; journal d'appui.

## v0.3 — 2026-11-15 · Un seul écran

- Lanceur réduit à une page, barre d'état orange supprimée, mise en page sur
  502 px.

## v0.2 — 2026-11-15 · La dalle

- Transferts en 8 Ko, tampons LVGL à 50 lignes, animation en images RGB565.
- Glyphes bébé et divorce retravaillés.

## v0.1 — 2026-11-15 · Première version

- Trois pages, six actions, Bluetooth NimBLE, sauvegarde versionnée, tests hôte.
