# 02 · L'expérience

Ce document décrit ce que voit et fait l'utilisateur, écran par écran, avec les
mesures réelles du firmware (positions, tailles, délais). Il sert de référence
d'interface : si une capture ou une maquette diffère de ce document, c'est le
document qui fait foi.

---

## La fenêtre de jeu

| Élément | Valeur |
|---|---|
| Dalle | AMOLED 410 × 502 pixels |
| Barre d'état système | **masquée** (aucune bande, ni heure, ni batterie) |
| Fond | `#120A1E` (violet très sombre) |
| Cartes | `#1E1230`, cartes d'action `#2A1A40` |
| Texte | `#F4E9FF`, secondaire `#9A8FB0` |
| Accents | rose `#FF6FA8`, bleu `#4FA3FF`, turquoise `#39E0C8`, jaune `#FFC94A`, vert `#4BE08A`, rouge `#FF5A4A` |
| Police | Montserrat (10, 12, 14, 16, 18, 20, 22, 24, 26 px) |

L'écran entier appartient au compagnon. La seule sortie vers le système est le
geste standard de la base : **glisser le doigt depuis le bas de l'écran** fait
apparaître la barre de navigation (retour, accueil, applications récentes).

> **Note sur les accents** : la police embarquée est limitée à l'ASCII. Les
> textes du firmware sont donc écrits sans accent (« Bebes », « Marie avec »,
> « Celibataire »). Les maquettes de ce dépôt les reproduisent tels quels.

---

## Anatomie de l'accueil

```
┌──────────────────────────────────────────┐ 0
│  (cache)   (partenaire)   (marier)       │ 14   trois tuiles de 78 × 66
│                                          │
│              ┌────────────┐              │ 92
│              │            │              │
│              │  le GIF    │              │      compagnon 190 × 190
│              │  animé     │              │
│              └────────────┘              │ 282
│                 Maki                     │ 290  nom, 24 px
│            Marie avec Sushi              │ 322  statut, 16 px
│        4 bebes · dernier : Kiki          │ 348  mémoire, 12 px
│                                          │
│  (battre)      (divorcer)      (bebes)   │ 400  trois tuiles de 78 × 66
└──────────────────────────────────────────┘ 502
```

### Positions exactes

| Objet | x | y | Taille |
|---|---|---|---|
| Tuile « Cache-cache » | 29 | 14 | 78 × 66 (centre x = 68) |
| Tuile « Partenaire » | 166 | 14 | 78 × 66 (centre x = 205) |
| Tuile « Marier » | 303 | 14 | 78 × 66 (centre x = 342) |
| Compagnon | 110 | 92 | 190 × 190 |
| Nom | 15 | 290 | 380 × auto, centré |
| Statut | 15 | 322 | 380 × auto, centré |
| Mémoire | 15 | 348 | 380 × auto, centré |
| Tuile « Battre » | 29 | 400 | 78 × 66 (centre x = 68) |
| Tuile « Divorcer » | 166 | 400 | 78 × 66 (centre x = 205) |
| Tuile « Bebes » | 303 | 400 | 78 × 66 (centre x = 342) |

Les tuiles sont calculées sur une maquette de 502 px de haut, puis décalées
verticalement si la zone utile diffère (`dy = (hauteur - 502) / 2`). C'est ce
qui permet au même code de tourner sur une dalle légèrement différente.

### Les tuiles

Une tuile est **une seule cible tactile de 78 × 66** qui contient :

- un rond de 44 × 44 (fond `#2A1A40`, rayon 22, bordure 1 px de la couleur de
  l'action à 50 % d'opacité) ;
- le pictogramme dessiné dans ce rond (anneaux, traits, arcs) ;
- la légende sous le rond, en 10 px, centrée.

Le dessin est **décoratif** : tous ses enfants perdent le droit au clic et
laissent remonter l'événement. Un doigt sur la légende déclenche la même action
que sur le dessin. C'est la correction du bug n° 2 (voir
[les bugs](05-bugs.md)) : avant, un anneau dessiné au centre avalait l'appui.

### Le statut, reflet de l'état réel

| Situation | Ligne affichée | Couleur |
|---|---|---|
| vierge, rien en mémoire | `Celibataire` | discret |
| partenaire choisi, pas marié | `Partenaire : Sushi` | turquoise |
| mariés | `Marie avec Sushi` (+ `· 3 combats` dès qu'il y en a eu) | rose |
| après un divorce | `Divorce de Sushi` | discret |
| action en cours | `Mariage…` / `Combat…` / `Bebe…` | rose |

### La ligne de mémoire

Une seule ligne, qui résume l'état le plus vivant :

| Situation | Texte | Couleur |
|---|---|---|
| grossesse en cours | `Bebe dans 42 min` | jaune |
| au moins un bébé | `4 bebes · dernier : Kiki` | jaune |
| sinon, journal non vide | `Dernier souvenir : Mariage` | discret |
| sinon | `Un oeuf vient d'arriver` | discret |

---

## La page « Cache-cache »

Le jeu de proximité : une montre se cache, l'autre la cherche au signal.

```
┌──────────────────────────────────────────┐
│  (<)   Cache-cache                       │ 20
│                                          │
│                ~ 3,4 m                   │ 96   48 px, centré
│                 chaud                    │ 164  26 px, couleur de l'état
│                                          │
│     [===============-----------]         │ 216  barre 340 × 30, rayon 15
│                                          │
│      signal -63 dBm - il y a 120 ms      │ 256  12 px, discret
│                                          │
│   Approche-toi : plus le bip est rapide, │ 300  14 px
│   plus l'autre montre est proche.        │
│                                          │
│   Jeu facultatif : ton couple ne change  │ 430  12 px
│   pas.                                   │
└──────────────────────────────────────────┘
```

### Les états

| Distance estimée | État | Couleur | Barre |
|---|---|---|---|
| > 10 m | `glacial` | bleu | basse |
| ≤ 10 m | `tiede` | turquoise | ~35 % |
| ≤ 5 m | `chaud` | jaune | ~55 % |
| ≤ 2,5 m | `tres chaud` | jaune | ~75 % |
| ≤ 1 m | `brulant` | rouge | ~95 % |
| ≤ 1 m pendant 1,2 s | `TROUVE !` | vert | 100 % |
| rien depuis 3 s | `signal perdu` | discret | 0 |

Le texte de distance s'écrit `~ 3,4 m` (un chiffre après la virgule en dessous
de 10 m, un entier au-delà). Sous la barre, la ligne de diagnostic donne le
**RSSI brut** et l'**âge de la dernière annonce** : `signal -63 dBm - il y a
120 ms`.

### Le bip

Un « tic » de **6 ms à 1,4 kHz**, dont la période va de **90 ms** (tout près) à
**1,6 s** (loin). Il est écrit dans le codec à 24 kHz ; du silence est écrit
entre deux bips pour que le flux I2S ne se vide jamais. Sans haut-parleur, la
page reste jouable : elle devient simplement muette.

### Ce que le jeu ne fait pas

- Il **n'écrit rien** : ni PV, ni effet, ni sauvegarde. « Ton couple ne change
  pas. »
- Il **ne connaît pas les rôles** : les deux montres peuvent ouvrir la page ;
  celle qui bouge voit la distance tomber.
- Il **ne mesure pas** une distance : c'est un indicateur de chaud/froid, dérivé
  du RSSI (voir [03 · technique](03-technique.md#4-bis-le-cache-cache)).

---

## La page « Bebes »

```
┌──────────────────────────────────────────┐
│  (<)   Bebes                      4 / 10 │  en-tête de 72 px
│  ┌────────────────────────────────────┐  │  78
│  │           Faire un bebe            │  │  bouton 386 × 54
│  └────────────────────────────────────┘  │  132
│  ┌──────────────┐  ┌──────────────┐      │  140
│  │ (oeuf) Nougat│  │ (rond) Grain │      │  vignettes 186 × 80
│  │ ( ) piranha  │  │ (...) neutre │      │  caractère + barre de vie
│  │ [====----]   │  │ [========]   │      │
│  └──────────────┘  └──────────────┘      │  220
│  ┌──────────────┐  ┌──────────────┐      │  228
│  │ (carré) Bulle│  │(étoile) Kiki  │      │
│  │ (*) terror.  │  │ (o) solaire  │      │
│  └──────────────┘  └──────────────┘      │
└──────────────────────────────────────────┘
```

Pendant une grossesse, la **carte de grossesse** (386 × 96, à 78) remplace le
bouton « Faire un bebe » et la grille descend à 182 : on ne peut pas relancer
une grossesse. Le compteur reste `N / 10`.

### L'en-tête

| Objet | Position | Détail |
|---|---|---|
| Bouton retour | 14, 8 | cible de **62 × 62**, rond de 44 px à +9,+9 |
| Titre « Bebes » | 88, 20 | 22 px |
| Compteur `4 / 10` | 300, 26 | 90 px de large, aligné à droite, 14 px discret |

Le bouton retour mérite son explication : il était auparavant un rond de 44 px
posé à 8, 8, donc **collé au bord de la dalle**, où les premiers pixels ne
répondent pas toujours au doigt. Il est maintenant à 22 px du bord, avec une
cible de 62 × 62 : on le touche sans viser. C'est le bug du bouton retour,
raconté dans [les bugs](05-bugs.md).

### La carte de grossesse

Affichée seulement pendant une grossesse, en haut du corps de page :

- carte de **386 × 96**, fond `#1E1230`, rayon 16, bordure jaune à 50 % ;
- un œuf de 52 × 62, **de la couleur du bébé à venir**, avec halo, craquelure
  et reflet ;
- le compte à rebours en 18 px jaune : `Bebe dans 42 min`, `Bebe dans moins
  d'une minute`, `Bebe imminent` ;
- sous-titre `il naitra tout seul` en 12 px ;
- une barre de progression de 268 × 8, fond `#2A1A40`, remplissage jaune.

Le compte à rebours est **calculé une fois par seconde**, mais le texte n'est
réécrit que lorsqu'il change (donc environ une fois par minute) et il est
journalisé à ce moment-là : `compte a rebours : Bebe dans 42 min (2454 s)`.
C'est la preuve, dans le journal, que la montre affiche bien son décompte.

### Le bouton « Faire un bebe »

- carte de **386 × 54**, fond `#2A1A40`, bordure rose, rayon 16 ;
- texte de 16 px, centré ;
- présent **seulement si c'est possible** : marié, pas déjà enceinte, moins de
  dix bébés.

Sinon, la page explique pourquoi, sans bouton :

| Cas | Message |
|---|---|
| pas marié | `Marie-toi d'abord : un bebe a besoin de deux montres.` |
| déjà enceinte | (la carte de grossesse suffit) |
| collection pleine | `La maison est pleine (10 bebes).` |

### Les vignettes

Deux colonnes, du plus ancien au plus récent. Chaque vignette est **une cible
tactile** : on la touche pour ouvrir la fiche du bébé.

```
┌──────────────────────────────┐  186 × 80, fond #1E1230, rayon 14
│▌ (silhouette)  Nougat        │  filet de 5 px à gauche
│▌   48 px       ( ) piranha   │  signe du caractère, 14 px
│▌               gen. 1        │
│▌               [======---]   │  barre de vie, 108 × 7
└──────────────────────────────┘
```

| Élément | Position | Détail |
|---|---|---|
| filet de couleur | 0, 0 | 5 × 80, rayon 2, teinte du bébé |
| silhouette | 14, 16 | 48 × 48, dessinée |
| nom | 70, 8 | 16 px, couleur du bébé |
| signe du caractère | 70, 30 | 14 × 14, couleur du caractère |
| génération | 88, 31 | 10 px discret |
| barre de vie | 70, 52 | 108 × 7, fond `#2A1A40` |

Chaque vignette **respire** : une très légère variation d'échelle (1,00 ↔ 1,04),
décalée d'une vignette à l'autre, pour que la collection ne soit jamais figée.
Pendant une action, l'aura fait battre un halo autour de chaque bébé, la piranha
fait trembler sa victime (contour clignotant pour son auteure), et les pouvoirs
instantanés font passer une onde sur la collection.

La barre passe du **vert** au **jaune** (≤ 20 PV) puis au **rouge** (≤ 10 PV).
Quand le pouvoir a déjà servi, le signe reste mais s'estompe à 40 % : on voit
d'un coup d'œil qui peut encore agir.

La grille défile verticalement si la collection dépasse l'écran (dix bébés =
cinq rangées).

### Les caractères

Cinq caractères, tirés du génome à la conception, révélés à la naissance :

| Caractère | Signe | Couleur | Pouvoir | Durée |
|---|---|---|---|---|
| **piranha** | mâchoire ouverte + œil | `#FF3B3B` | −3 PV par minute au premier bébé vivant | 30 min |
| **neutre** | trois points | `#9AA0B5` | rien | instantané |
| **terroriste** | cœur et quatre éclats | `#FF7A1A` | −80 % à tous les autres, et meurt | instantané |
| **solaire** | disque et rayons | `#FFD24A` | rend 30 PV à toute la collection | instantané |
| **aura** | deux anneaux | `#7CE7FF` | protège la collection | 30 min |

Les signes sont **dessinés au trait** (ronds et carrés), jamais des images :
quelques objets LVGL, zéro octet de flash.

### La fiche d'un bébé

Toucher une vignette ouvre la fiche, une surcouche de 340 × 392 :

```
┌──────────────────────────────┐
│            Bebe              │  titre 20 px, couleur du bébé
│      (le bébé, 150 px)       │  44
│                              │
│           Nougat             │  236, 26 px
│      piranha - 18 / 30 PV    │  266, 12 px, couleur du caractère
│   Tue un bebe toutes les     │  292, 12 px : ce que fait le pouvoir
│   10 minutes, pendant une    │
│   demi-heure.                │
│   [ Activer ]  [ Fermer ]    │  326
└──────────────────────────────┘
```

- **Activer** n'apparaît que si le pouvoir est encore disponible ; sinon la
  fiche affiche « Son pouvoir a deja servi » et un seul bouton **Fermer**.
- **Piranha** et **terroriste** ouvrent une confirmation :
  « Ce bebe va attaquer la collection. Il n'y a pas de retour en arriere. » /
  « Ce bebe va exploser, et mourir. Il n'y a pas de retour en arriere. »
  avec **Confirmer** et **Annuler**.
- Les trois autres partent au premier appui.

### La carte de pouvoir

Après l'action, la même carte affiche l'animation du pouvoir (150 × 150) et
son bilan :

| Caractère | Message |
|---|---|
| piranha | `Elle mord : -3 PV par minute, un bebe tous les dix minutes.` |
| terroriste | `Boom ! -80 % a tous les autres, et elle a explose.` |
| solaire | `Toute la collection revit : 30 PV partout.` |
| aura | `L'aura protege la collection pendant 30 minutes.` |
| neutre | `Il ne se passe rien. C'etait prevu.` |
| bloqué par une aura | `Une aura a tout absorbe. Personne n'a ete touche.` |

Pour l'**aura** et la **piranha**, un **compte à rebours vivant** s'affiche sous
le message, en 12 px de la couleur du caractère : `piranha - 17 min 32 s`, puis
`piranha - termine`. L'animation, elle, **tourne en boucle** tant que la carte
est ouverte (mâchoire, anneaux, explosion, soleil, « z »).

Puis **Fermer**. Pendant la piranha, un toast signale les morts
(`2 bebe(s) n'ont pas survecu`).

### Le pouvoir de l'autre montre

Quand l'autre montre déclenche un pouvoir, deux cas :

- **le bébé est le nôtre** (même génome, bébé partagé) : le pouvoir est rejoué
  sur notre collection, avec notre horloge ;
- **ce n'est pas le nôtre** (ou il est épuisé) : on affiche la **carte miroir**,
  même animation, **le nom du compagnon d'en face en grand**, et le message
  « Chez Sushi, une aura se leve : sa collection est protegee 30 minutes. »
  Rien n'est appliqué : aucun PV, aucun effet, aucune sauvegarde.

La carte miroir n'a **pas de compte à rebours** : les deux horloges ne sont pas
synchronisées et il n'y a aucun effet local à suivre.

### Les dix silhouettes

| # | Forme | Géométrie | Boîte du visage (pour mille) |
|---|---|---|---|
| 0 | rond | ellipse 28 segments | 220, 240, 560, 580 |
| 1 | œuf | ellipse déformée (plus large en bas) | 270, 300, 460, 580 |
| 2 | carré arrondi | rectangle à coins de rayon 22 % | 230, 260, 540, 560 |
| 3 | triangle | trois sommets | 300, 540, 400, 330 |
| 4 | étoile | dix sommets, rayons 0,50 / 0,22 | 330, 440, 340, 330 |
| 5 | cœur | courbe paramétrique, 26 points | 280, 280, 440, 380 |
| 6 | hexagone | six sommets, pointe en haut | 250, 290, 500, 520 |
| 7 | goutte | courbe complète, pointe en haut | 290, 500, 420, 340 |
| 8 | fleur | cinq pétales, 40 points | 270, 320, 460, 460 |
| 9 | losange | quatre sommets | 300, 330, 400, 440 |

Chaque forme a **sa propre boîte de visage** : sans cela, les yeux du triangle
ou de la goutte déborderaient de la silhouette. Le visage est composé de deux
yeux (26 % de la hauteur de la boîte), deux joues (blanc à 40 % d'opacité) et
une bouche (13 % de la hauteur).

---

## Les surcouches d'action

Une seule carte sert au mariage, au combat et au divorce, et une variante sert à
la naissance. Elle est posée sur un voile noir à 70 %.

```
┌──────────────────────────────┐  carte 340 × 392, centrée
│          Mariage             │  titre 20 px, couleur de l'action
│   ┌──────────────────────┐   │  40
│   │   l'animation de     │   │  image 190 × 190
│   │   la montre (190²)   │   │
│   └──────────────────────┘   │  230
│   Sushi veut t'epouser.      │  238  message 12 px, centré
│   Tu acceptes ?              │
│                              │
│   [ J'accepte ] [ Refuser ]  │  326  boutons de 44 px de haut
└──────────────────────────────┘
```

### Les états de la carte

| État | Titre | Contenu | Boutons |
|---|---|---|---|
| demande reçue (mariage) | `Mariage` | « X veut t'epouser. Tu acceptes ? » | `J'accepte` / `Refuser` |
| demande reçue (combat) | `Combat` | « X te defie ! Tu acceptes le combat ? » | `Accepter` / `Refuser` |
| demande envoyée | `Mariage` / `Combat` | « Demande envoyee a X. En attente de sa reponse… » | `Fermer` |
| accepté | `Maries !` | « Mariage accepte. » | `Fermer` |
| refusé | `Mariage` / `Combat` | « Demande refusee. » / « Defi refuse. » | `Fermer` |
| sans réponse | `Mariage` / `Combat` | « Pas de reponse. L'autre montre n'a pas repondu. » | `Fermer` |
| combat terminé | `Combat` | verdict `GAGNE` / `PERDU` / `EGALITE`, PV restants | `Fermer` |
| divorce | `Divorce` | « Tu divorces. La memoire du couple est effacee. » | `Fermer` |
| fiche d'un bébé | `Bebe` | le bébé en grand, `piranha - 18 / 30 PV`, le pouvoir | `Activer` / `Fermer` (ou `Fermer` seul) |
| confirmation | `Pouvoir` | le bébé, son caractère, « il n'y a pas de retour en arrière » | `Confirmer` / `Annuler` |
| pouvoir joué | `Pouvoir` | l'animation (150 px), le bilan, le compte à rebours si long | `Fermer` |
| pouvoir de l'autre montre | `Pouvoir` | même animation, le nom du compagnon, « Chez X… » ; rien n'est appliqué | `Fermer` |
| naissance | `Naissance !` | le bébé en grand (150 px), son nom, **son caractère et ses PV** | `Fermer` |

**Règle absolue : « Fermer » est toujours présent**, des deux côtés, à toutes
les étapes. Une carte ne doit jamais enfermer l'utilisateur, même si l'autre
montre ne répond pas.

### Les délais

| Délai | Valeur | Rôle |
|---|---|---|
| acceptation d'une demande | **25 s** | sans réponse, la demande est refusée |
| renvoi d'une demande | **9 s** | la demande est renvoyée à l'identique |
| attente totale côté demandeur | **30 s** | puis « Pas de reponse » |
| grossesse | **1 h** | `TAMA_GESTATION_S = 3600` |
| pouvoir (piranha, aura) | **30 min** | `TAMA_POWER_S = 1800` |
| coup de la piranha | **60 s** | `TAMA_PIRANHA_PERIOD_S`, 3 PV par coup |
| scan Bluetooth | **15 s** | arrêté à l'échéance, quelle que soit la page |

### La naissance

À l'échéance, la carte « Naissance ! » s'affiche **toute seule** (même si la
montre vient d'être rallumée) :

- titre de la couleur du bébé ;
- le bébé **en grand**, 150 px, avec sa silhouette et sa teinte ;
- son nom en 26 px, de sa couleur ;
- **son caractère et ses points de vie** (`piranha - 30 / 30 PV`), en 12 px —
  c'est là qu'il se révèle ;
- `generation 1 - 10 / 10 bebes` ;
- `Fermer`.

Puis un toast « Un bebe est ne ! » et la collection est à jour.

---

## La recherche et le choix du partenaire

- La recherche dure **15 s**, avec une liste qui se met à jour.
- Chaque ligne montre le nom du compagnon annoncé et son identifiant court.
- La liste n'est reconstruite **que lorsqu'un pair change**, et **jamais
  pendant qu'un doigt est posé** : c'est la correction de la **liste reconstruite
  sous le doigt** (elle se reconstruisait 2 à 3 fois par seconde et détruisait la
ligne qu'on visait).
- Le choix d'un partenaire est **écrit tout de suite en mémoire** : il survit à
  l'extinction, même sans mariage.
- La recherche repart **toute seule** à l'ouverture de l'application.

---

## La page « Réseau » (en sommeil)

Elle existe dans le code mais n'est plus accessible depuis l'accueil. Elle sert
à rattacher deux montres à un même réseau WiFi : une empreinte FNV-1a du SSID
part dans l'advertising, et deux montres d'empreintes différentes s'ignorent
(sauf si l'une n'a rien configuré, empreinte 0 = mode ouvert).

**Le jeu n'en a pas besoin** : tout passe en Bluetooth, sans routeur ni
Internet. La page est conservée pour un usage futur (appairage de groupe,
mise à jour, télémétrie optionnelle).

---

## Les détails qui font la différence

- **Le compagnon se touche.** Un appui sur le GIF ouvre la collection : c'est
  une découverte, pas un bouton de plus.
- **Le statut suit l'autre montre.** Si le partenaire est renommé, l'étiquette
  « Marie avec … » se met à jour à la recherche suivante : la mémoire garde
  l'identifiant stable, le nom n'est qu'une étiquette.
- **Le divorce est immédiat et sans consentement.** C'est une décision de
  conception : il efface la mémoire des deux côtés, comme « Effacer la
  mémoire » du studio.
- **Un pouvoir ne se recycle pas.** Le signe reste sur la vignette, estompé :
  la collection raconte qui a déjà agi.
- **Les attaques demandent confirmation.** Un doigt maladroit ne peut pas lancer
  une piranha ou un terroriste par accident.
- **Une aura protège vraiment.** Elle annule l'attaque *et* ne consume pas
  l'attaquante : la piranha pourra repartir après les trente minutes.
- **Rien n'est automatique sans accord.** Mariage et combat exigent
  l'acceptation de l'autre montre ; seul le divorce est un fait accompli.
- **Tout est journalisé.** Chaque refus, chaque naissance, chaque compte à
  rebours laisse une ligne dans le journal série : c'est ce qui a permis de
  diagnostiquer les bugs les plus difficiles.
