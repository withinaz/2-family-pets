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
│        (chercher)      (marier)          │ 14   deux tuiles de 78 × 66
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
| Tuile « Chercher » | 98 | 14 | 78 × 66 (centre x = 137) |
| Tuile « Marier » | 234 | 14 | 78 × 66 (centre x = 273) |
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

## La page « Bebes »

```
┌──────────────────────────────────────────┐
│  (<)   Bebes                      4 / 10 │  en-tête de 72 px
│  ┌────────────────────────────────────┐  │  78
│  │ (oeuf)  Bebe dans 42 min           │  │  carte de grossesse 386 × 96
│  │         il naitra tout seul        │  │
│  │         [==========--------]       │  │
│  └────────────────────────────────────┘  │  174
│  ┌────────────────────────────────────┐  │
│  │           Faire un bebe            │  │  bouton 386 × 54
│  └────────────────────────────────────┘  │  236
│  ┌──────────────┐  ┌──────────────┐      │  244
│  │ (rond) Nougat│  │ (oeuf) Grain │      │  vignettes 186 × 80
│  └──────────────┘  └──────────────┘      │
│  ┌──────────────┐  ┌──────────────┐      │
│  │ (carré) Bulle│  │(étoile) Kiki  │      │
│  └──────────────┘  └──────────────┘      │
└──────────────────────────────────────────┘
```

### L'en-tête

| Objet | Position | Détail |
|---|---|---|
| Bouton retour | 14, 8 | cible de **62 × 62**, rond de 44 px à +9,+9 |
| Titre « Bebes » | 88, 20 | 22 px |
| Compteur `4 / 10` | 300, 26 | 90 px de large, aligné à droite, 14 px discret |

Le bouton retour mérite son explication : il était auparavant un rond de 44 px
posé à 8, 8, donc **collé au bord de la dalle**, où les premiers pixels ne
répondent pas toujours au doigt. Il est maintenant à 22 px du bord, avec une
cible de 62 × 62 : on le touche sans viser. C'est le bug n° 7.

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

Deux colonnes, du plus ancien au plus récent :

- vignette de **186 × 80**, fond `#1E1230`, rayon 14 ;
- **filet de couleur de 5 px** à gauche : la teinte se lit de loin ;
- silhouette dessinée de 48 × 48 à 16, 18 ;
- nom en 16 px de la couleur du bébé ;
- `gen. 1` en 10 px discret ;
- `vit avec toi` (vert) ou `vit ailleurs` (discret) : le bébé n'a **qu'un seul
  gardien**, c'est ce qui donne un sens au vol de bébé.

La grille défile verticalement si la collection dépasse l'écran (dix bébés =
cinq rangées).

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
| naissance | `Naissance !` | le bébé en grand (150 px), son nom, sa génération | `Fermer` |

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
| scan Bluetooth | **15 s** | arrêté à l'échéance, quelle que soit la page |

### La naissance

À l'échéance, la carte « Naissance ! » s'affiche **toute seule** (même si la
montre vient d'être rallumée) :

- titre de la couleur du bébé ;
- le bébé **en grand**, 150 px, avec sa silhouette et sa teinte — c'est le seul
  moment où on le voit à cette taille ;
- son nom en 26 px, de sa couleur ;
- `generation 1 - 10 / 10 bebes` ;
- `Fermer`.

Puis un toast « Un bebe est ne ! » et la collection est à jour.

---

## La recherche et le choix du partenaire

- La recherche dure **15 s**, avec une liste qui se met à jour.
- Chaque ligne montre le nom du compagnon annoncé et son identifiant court.
- La liste n'est reconstruite **que lorsqu'un pair change**, et **jamais
  pendant qu'un doigt est posé** : c'est la correction du bug n° 3 (la liste se
  reconstruisait 2 à 3 fois par seconde et détruisait la ligne sous le doigt).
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
- **Un bébé a un seul gardien.** « vit avec toi » ou « vit ailleurs » : le vol
  de bébé a un sens parce qu'il n'y a qu'un propriétaire à la fois.
- **Rien n'est automatique sans accord.** Mariage et combat exigent
  l'acceptation de l'autre montre ; seul le divorce est un fait accompli.
- **Tout est journalisé.** Chaque refus, chaque naissance, chaque compte à
  rebours laisse une ligne dans le journal série : c'est ce qui a permis de
  diagnostiquer les bugs les plus difficiles.
