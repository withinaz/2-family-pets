<div align="center">

# 2 Family Pets

**Deux montres. Deux compagnons. Une histoire qui se souvient.**

Rencontre, mariage, dispute, bébés à caractère, divorce — deux créatures vivent une relation
qui s'écrit dans le temps, sans serveur, sans compte et sans abonnement.

[![Statut](https://img.shields.io/badge/statut-prototype%20avanc%C3%A9-FF6FA8?style=flat-square)](docs/06-feuille-de-route.md)
[![Plateforme](https://img.shields.io/badge/ESP32--S3-ESP--IDF%205.5.1-4FA3FF?style=flat-square)](docs/03-technique.md)
[![Interface](https://img.shields.io/badge/LVGL-9.3-39E0C8?style=flat-square)](docs/03-technique.md)
[![Transport](https://img.shields.io/badge/BLE-NimBLE-9B7BFF?style=flat-square)](docs/03-technique.md)
[![Tests](https://img.shields.io/badge/tests-1%20576%20v%C3%A9rifications-4BE08A?style=flat-square)](docs/03-technique.md#7-les-tests)

<img src="docs/img/duo.png" alt="Deux montres : Maki et Sushi, mariés, quatre bébés à caractère" width="100%">

</div>

---

## En deux minutes

Deux montres identiques, une par personne. Chacune abrite un compagnon :
un nom, un visage animé, une humeur. Les deux montres se trouvent en Bluetooth,
se marient, se battent, font des bébés, divorcent — et **tout est conservé**,
y compris quand on éteint la montre.

| | |
|---|---|
| **Le produit** | une paire de montres à écran AMOLED, deux compagnons, une relation persistante |
| **La promesse** | un objet affectif à deux, qui vit sans téléphone, sans cloud et sans compte |
| **Ce qui existe** | firmware complet, six actions, un jeu de cache-cache, collection de dix bébés à caractère, studio de personnalisation, 1 576 vérifications automatiques |
| **Ce qui reste** | boîtier, autonomie, appairage sécurisé, industrialisation — voir la [feuille de route](docs/06-feuille-de-route.md) |

> **Ce dépôt** est la présentation technique du projet : le produit, les écrans,
> les décisions d'ingénierie, les bugs rencontrés et leur correction, et le code
> du firmware publié tel quel. Il sert de référence de développement pour la
> campagne de financement.

---

## Sommaire

- [Le produit](#le-produit)
- [L'expérience](#lexpérience)
- [La collection](#la-collection)
- [Les personnalités](#les-personnalités)
- [Les six actions](#les-six-actions)
- [Cache-cache](#cache-cache)
- [Sous le capot](#sous-le-capot)
- [Les bugs, et ce qu'ils ont appris](#les-bugs-et-ce-quils-ont-appris)
- [Les preuves](#les-preuves)
- [Le studio](#le-studio)
- [État et feuille de route](#état-et-feuille-de-route)
- [Le code](#le-code)
- [Versionner ce dépôt](#versionner-ce-dépôt)
- [Tous les documents](docs/)
- [Crédits](#crédits)

---

## Le produit

Un jeu à deux, sur deux objets. Pas une application de plus sur un téléphone :
**la montre est le personnage**. On la porte, on la regarde, on la touche ; elle
se souvient de ce qui s'est passé entre les deux personnes.

<div align="center">
<img src="docs/img/ecran-accueil.png" alt="Page d'accueil : le compagnon, son nom, son statut, six icônes dont Cache-cache" width="360">
</div>

Trois partis pris structurent tout le reste :

**1. La relation est le contenu.** Il n'y a pas de niveaux ni de score : il y a
une mémoire de couple. Le compagnon se souvient de son partenaire, des combats
gagnés, des bébés nés, du divorce. Après une extinction, il reprend exactement
là où il s'était arrêté.

**2. Deux appareils, pas un serveur.** Les montres se parlent directement en
Bluetooth. Aucune donnée ne sort, aucun compte n'est créé, aucune panne de
service ne peut interrompre le jeu. C'est aussi ce qui rend l'objet vendable
comme **paire** : deux montres forment un produit, pas deux produits.

**3. Le compagnon est personnalisable.** Nom, animation, icône de lanceur :
chaque paire peut avoir ses créatures. C'est le studio (§ [Le studio](#le-studio))
qui produit le firmware de chaque montre, sans toucher au code.

### Pour qui

- **Les couples** qui veulent un objet à deux, affectif et discret, sans écran
  de téléphone supplémentaire.
- **Les familles** : la collection de bébés, les couleurs, les silhouettes —
  un sujet de conversation et un feuilleton quotidien.
- **Les amateurs d'objets électroniques** : un firmware ouvert, personnalisable,
  réparable, qui ne dépend d'aucun service.

### Ce que ça change pour un financement

Le produit est **matériel + firmware**, sans coût récurrent : pas de serveur à
financer, pas d'abonnement à défendre. La valeur est dans l'objet, la paire, la
personnalisation et la collection. Le prototype est fonctionnel et documenté
sur le firmware ; l'industrialisation porte sur le boîtier, la batterie, la
production et la logistique.

---

## L'expérience

Un écran de 410 × 502 pixels, entièrement consacré au compagnon. Pas de barre
d'état système, pas de menu : six tuiles, le compagnon au centre, son
nom, son statut et sa mémoire.

### Les écrans

| Écran | Ce qu'on y fait |
|---|---|
| **Accueil** | voir le compagnon, son nom, son statut, le dernier souvenir ; lancer une action |
| **Recherche** | lancer un scan Bluetooth de 15 s, choisir un partenaire parmi les montres à portée |
| **Cache-cache** | chercher l'autre montre au signal : distance estimée, barre, bip |
| **Bébés** | voir la collection, le compte à rebours d'une grossesse, lancer « Faire un bebe » |
| **Surcouche d'action** | jouer la scène de mariage, de combat ou de divorce ; accepter, refuser, fermer |
| **Naissance** | accueillir le nouveau-né : sa silhouette, sa couleur, son nom, sa génération |
| **Réseau** | (en sommeil) rattacher les montres à un même réseau WiFi ; le jeu n'en a pas besoin |

Le geste de sortie est celui de la base : glisser le doigt depuis le bas de
l'écran fait apparaître la barre de navigation du système (retour, accueil,
applications récentes).

### Les icônes

Chaque icône est **une tuile tactile de 78 × 66** qui contient le pictogramme
*et* sa légende : viser le texte fonctionne comme viser le dessin. Le dessin
lui-même est décoratif et ne capte jamais l'appui — c'est ce qui rendait la
moitié des icônes muettes au début du projet.

| Icône | Pictogramme | Action |
|---|---|---|
| **Lanceur** | tête de compagnon, 150 × 150 | ouvre l'application depuis le lanceur de la montre |
| **Cache-cache** | deux yeux qui dépassent d'un mur | ouvre la page du jeu de cache-cache |
| **Partenaire** | une loupe (anneau + manche) | scan Bluetooth de 15 s, liste des montres à portée |
| **Marier** | deux anneaux entrelacés | demande en mariage ; l'autre montre doit accepter |
| **Battre** | deux lames croisées | défi de combat ; l'autre montre doit accepter |
| **Divorcer** | deux anneaux écartés, barrés | divorce immédiat, mémoire du couple effacée des deux côtés |
| **Bebes** | une tête ronde, deux yeux, une bouche | ouvre la collection et la grossesse |
| **Retour** | un chevron | quitte la page « Bebes » ou « Réseau » |

Les tuiles sont réparties en deux bandeaux : **en haut** cache-cache,
partenaire et marier ; **en bas** battre, divorcer et bébés. Le compagnon occupe
le centre ; le toucher ouvre aussi la collection.

<div align="center">
<img src="docs/img/ecran-bebes.png" alt="Page Bébés : bouton Faire un bébé, quatre bébés avec leur caractère et leur barre de vie" width="360">
<img src="docs/img/ecran-mariage.png" alt="Demande en mariage : la scène et les deux boutons" width="360">
</div>

---

## La collection

C'est la partie la plus récente, et la plus « collectionnable ». Chaque couple
peut avoir jusqu'à **dix bébés**. Chacun reçoit **une silhouette**, **une
teinte** et **un caractère**, tirés de son génome puis décalés si les deux
premiers sont déjà pris dans la maison.

<img src="docs/img/bebes-dix.png" alt="Les dix silhouettes et les dix teintes" width="100%">

Comme il y a exactement dix places, dix formes et dix couleurs, **une collection
pleine montre les dix silhouettes et les dix teintes, chacune une seule fois**.
Ce n'est pas un tirage indépendant : c'est une garantie de variété.

| Règle | Détail |
|---|---|
| **Une heure de grossesse** | entre « Faire un bebe » et la naissance ; l'œuf porte la couleur du bébé à venir |
| **Le bébé est tiré à la demande** | les deux montres calculent le même génome, le même nom, la même échéance |
| **Échéance absolue** | une montre éteinte accouche au rallumage, une heure plus tard, toute seule |
| **Survit à l'extinction** | sauvegarde versionnée en mémoire flash (v5) ; dix bébés tiennent dans moins d'un kilooctet |
| **30 points de vie** | chaque bébé a une barre de vie, et un pouvoir qui ne part qu'une fois |
| **Le divorce efface tout** | bébés, grossesse et effets compris : c'est la règle du jeu, pas un accident |

<div align="center">
<img src="docs/img/ecran-bebes-grossesse.png" alt="Compte à rebours de grossesse et collection" width="360">
<img src="docs/img/ecran-naissance.png" alt="Carte de naissance : le bébé en grand" width="360">
</div>

Chaque bébé est **dessiné**, pas une image : dix silhouettes coûtent quelques
centaines d'octets de code, là où une image animée par bébé coûterait 72 Ko de
flash. Le visage (yeux, joues, bouche) est posé dans une boîte propre à chaque
forme, sinon les yeux du triangle ou de la goutte déborderaient de la silhouette.

> **Détail de conception** : les joues sont en blanc translucide, pas en rose.
> Sur un bébé rose ou magenta, une joue rose disparaissait. C'est l'un des
> petits bugs corrigés en regardant les captures à l'échelle 1:1 — voir
> [les bugs](docs/05-bugs.md).

---

## Les personnalités

Chaque bébé reçoit **un caractère** à sa conception, tiré de son génome — donc
le même sur les deux montres, sans avoir à le transmettre. Il se **révèle à la
naissance** et ne change plus. Toucher sa vignette ouvre sa **fiche** : on y
lit son caractère, ses points de vie, et un bouton **Activer**.

<img src="docs/img/personnalites.png" alt="Les cinq caractères : piranha, neutre, terroriste, solaire, aura" width="100%">

| Caractère | Signe | Pouvoir | Durée |
|---|---|---|---|
| **piranha** | une mâchoire | retire 3 PV par minute au premier bébé vivant ; chaque bébé tombe en 10 min | 30 min |
| **neutre** | trois points | ne fait rien du tout | instantané |
| **terroriste** | une explosion | −80 % des PV à tous les autres, **et elle meurt** | instantané |
| **solaire** | un soleil | remet toute la collection à 30 PV | instantané |
| **aura** | deux anneaux | protège la collection de toute attaque | 30 min |

<div align="center">
<img src="docs/img/ecran-bebe.png" alt="Fiche d'un bébé : caractère, points de vie, bouton Activer" width="330">
<img src="docs/img/ecran-pouvoir.png" alt="Résultat d'un pouvoir : l'explosion du terroriste" width="330">
</div>

### Les règles

- **Un pouvoir ne part qu'une fois.** Le signe reste sur la vignette, mais
  s'estompe ; la fiche dit « Son pouvoir a deja servi » et le bouton disparaît.
- **Piranha et terroriste redemandent confirmation** : « il n'y a pas de retour
  en arrière ». Les trois autres partent au premier appui.
- **Un seul effet à la fois.** Une aura en cours **annule** une piranha — qui ne
  se consume pas et pourra repartir plus tard. Le terroriste explose quand même,
  mais ne touche personne.
- **La piranha continue montre éteinte.** Au rallumage, elle rattrape tous les
  coups dus d'un seul élan, avant d'afficher la collection.
- **Un bébé mort disparaît** : son emplacement se libère, une naissance peut le
  reprendre.
- **Le divorce efface tout** : bébés, grossesse, effets en cours.

### Le pouvoir traverse le BLE

Un `POWER` ne transporte **aucun dégât** : il porte l'identifiant du bébé, son
**génome**, son **caractère** et l'heure du déclenchement. La montre qui le
reçoit compare le génome avant de toucher à quoi que ce soit.

- **Même bébé** (génome identique) : elle rejoue le pouvoir sur sa collection.
  Elle utilise **sa** propre horloge — les deux montres ne se synchronisent
  jamais —, donc l'effet démarre à quelques secondes près, jamais à quelques
  minutes.
- **Bébé inconnu** (génome différent, ou bébé épuisé) : elle affiche la **carte
  miroir** — même animation, le nom du compagnon de l'autre montre, « Chez
  Sushi, une aura se leve… » — et **ne touche à rien** : aucun PV, aucun effet,
  aucune sauvegarde. Pas de compte à rebours non plus : les horloges ne sont pas
  les mêmes, un chiffre serait faux.

<div align="center">
<img src="docs/img/ecran-miroir.png" alt="Carte miroir : le pouvoir de l'autre montre, sans effet chez soi" width="330">
<img src="docs/img/ecran-pouvoir-duree.png" alt="Carte d'un pouvoir long avec son compte à rebours vivant" width="330">
</div>

Un `POWER` reçu deux fois est reconnu (`power_seq` + `power_last`) et simplement
acquitté. L'acquittement exige de **refermer le lien** après l'envoi, comme pour
le mariage : sans cela l'autre montre ne peut pas ouvrir le sien et l'`ACK`
n'arrive jamais. Si le pair a quitté le cache, un balayage de 4 s précède le
renvoi.

### Trois bugs trouvés à deux montres

La première version « marchait » sur une montre et mentait à deux :

1. **Le récepteur rejouait sur un bébé qu'il n'avait pas.** Il recevait un
   identifiant inconnu, ne trouvait rien, acquittait quand même — et n'affichait
   rien.
2. **Deux bébés différents portaient le même identifiant** sur les deux montres.
   Une aura lancée s'appliquait alors en **terroriste** chez l'autre : le
   récepteur appliquait *son* bébé.
3. **Le terroriste disparaissait avant l'envoi.** Il meurt en explosant ; le
   caractère était relu après le tir et valait zéro — le message partait sans
   pouvoir identifiable.

La correction tient en trois champs : le **génome** dans la trame, le
**caractère figé avant le tir**, et la **carte miroir** quand le génome ne
correspond pas.

### Cinq animations, zéro image

Chaque pouvoir a sa **petite animation dessinée** : la mâchoire qui se referme,
les trois « z » du neutre, l'explosion, le soleil, les anneaux de l'aura.
Quelques objets LVGL, aucun octet de flash — la même logique que les silhouettes
et les visages. Elles **tournent en boucle** tant que la carte est ouverte, et
un **compte à rebours vivant** suit l'aura et la piranha.

---

## Les six actions

Toutes les actions passent par le même principe : **l'autre montre doit
accepter**, sauf le divorce, qui est un fait accompli. « Fermer » est présent
des deux côtés, à toutes les étapes : un écran ne reste jamais sans issue.

| Action | Pré-requis | Ce qui se passe |
|---|---|---|
| **Partenaire** | — | scan de 15 s, liste des compagnons à portée, choix d'un partenaire |
| **Marier** | un partenaire choisi, célibataire | la montre joue son animation de mariage, envoie la demande ; l'autre joue la sienne et doit toucher « J'accepte » (25 s) ; les deux affichent « Maries ! » |
| **Battre** | un partenaire choisi | la montre joue son animation de combat, envoie le défi ; l'autre doit accepter ; échange de nonces, simulation déterministe, même verdict des deux côtés (vainqueur, PV restants) |
| **Divorcer** | aucun | la montre joue son animation de divorce, prévient l'autre (qui joue la sienne), puis efface la mémoire du couple des deux côtés |
| **Bébés** | marié, pas déjà enceinte, moins de dix bébés | ouvre la collection ; une vignette ouvre la fiche du bébé (caractère, PV, **Activer**) ; « Faire un bebe » ouvre une grossesse d'une heure, menée par les deux montres |
| **Vol de bébé** | gagner un combat contre la montre qui garde son bébé | le bébé change de garde ; les deux montres le savent |

### Le mariage, étape par étape

```mermaid
sequenceDiagram
    autonumber
    participant A as Montre A (demande)
    participant B as Montre B (reçoit)
    A->>A: joue l'animation de mariage
    A->>B: MARRY_REQ (72 octets, CRC16)
    Note over A: ferme le lien, attend la réponse
    B->>B: joue SON animation, affiche « J'accepte / Refuser »
    B->>B: écrit l'état, met l'écran à jour
    B->>A: MARRY_ACK (connexion neuve, écriture RX)
    A->>A: affiche « Maries ! »
    Note over A,B: sans réponse en 25 s : « Pas de reponse », avec « Fermer »
```

**Pourquoi la réponse ne revient pas par notification** : la montre qui a ouvert
la connexion est *client* ; l'autre ne peut pas notifier un abonnement qu'elle
n'a pas. Elle se reconnecte donc en client et **écrit** sa réponse — un sens qui
fonctionne toujours. L'envoi est retenté trois fois, et une demande répétée est
reconnue à son numéro de séquence : la réponse est rejouée, sans recompter un
combat ni redemander à l'utilisateur.

---

## Cache-cache

La montre ne sert pas qu'à raconter une relation : elle peut aussi **se cacher**.
Un appui sur la tuile **Cache-cache**, une montre reste dans une pièce, l'autre
la cherche. L'écran affiche une **distance estimée**, une **barre qui chauffe**
et un **bip qui accélère** quand on approche. À un mètre, tenu une seconde :
**TROUVE !**

<div align="center">
<img src="docs/img/ecran-cache-cache.png" alt="Cache-cache : distance estimée, état chaud, barre et bip" width="330">
<img src="docs/img/ecran-cache-cache-trouve.png" alt="Cache-cache : TROUVE ! à un mètre" width="330">
</div>

### Les règles

- **Facultatif** : « ton couple ne change pas ». Aucun PV, aucun effet, aucune
  sauvegarde. On peut jouer sans être marié.
- **Deux montres, deux rôles** : celle qui se cache reste allumée, application
  ouverte — c'est elle qui s'annonce ; celle qui cherche marche.
- **La barre chauffe** : `glacial` (bleu) → `tiede` (cyan) → `chaud` (jaune) →
  `tres chaud` (jaune) → `brulant` (rouge). Le bip passe de 1,6 s à 90 ms.
- **TROUVE !** : distance estimée ≤ 1 m **tenue 1,2 s** — on ne gagne pas en
  agitant la montre. L'écran passe au vert, la barre à 100 %.
- **Signal perdu** au bout de 3 s sans annonce : la distance repasse à `?` et
  l'état à `signal perdu`.

### Comment la distance est calculée

La montre qui cherche **écoute les annonces BLE** de l'autre et lit leur
**RSSI** (force du signal). Le modèle est log-distance :

```
d = 10 ^ ((RSSI_1m - RSSI) / (10 * n))
```

avec `RSSI_1m = −52 dBm` (le signal attendu à un mètre) et `n = 2,2`
(l'atténuation en intérieur). La mesure est **lissée** — 72 % de l'ancienne
valeur, 28 % de la nouvelle — parce qu'une mesure BLE saute de 10 dBm sans qu'on
bouge d'un pas. La barre est **logarithmique** (0,3 m → 15,5 m) pour que la zone
« chaud » bouge vraiment.

Ce n'est **pas un télémètre** : les murs, le corps, la main sur la montre
décalent la mesure. C'est un jeu de « chaud/froid », et il est calibré pour ça —
les deux constantes sont en haut de `build_hide()`, faciles à ajuster.

### Le bip

Un « tic » de **6 ms à 1,4 kHz**, adouci sur 2 ms de chaque côté, écrit dans le
codec à 24 kHz. La période va de **90 ms** (tout près) à **1,6 s** (loin). Le
flux I2S ne se vide jamais : du silence est écrit entre deux bips, sinon la DMA
rejoue le dernier tampon et le bip devient un sifflement continu. Pas de
haut-parleur ? Le jeu continue, muet.

---

## Sous le capot

<img src="docs/img/protocole.png" alt="Trame de 72 octets : en-tête, identités, génome, caractéristiques, nom, CRC" width="100%">

### La pile

| Couche | Choix | Pourquoi |
|---|---|---|
| Carte | **Waveshare ESP32-S3-Touch-AMOLED-2.06** | écran AMOLED 410 × 502, tactile, 8 Mo PSRAM, 32 Mo de flash, USB-C |
| Framework | **ESP-IDF 5.5.1** | maîtrise du Bluetooth, de la flash et de la consommation |
| Interface | **LVGL 9.3** + esp-brookesia 0.5.0 | rendu fluide sur cible, widgets tactiles |
| Transport | **NimBLE** (BLE 5) | basse consommation, service GATT privé, pas de routeur |
| Persistance | **NVS** + sérialisation explicite | survit aux extinctions, migrations de version |
| Son | **I2S 24 kHz** + codec de la carte | un bip de proximité pour le cache-cache, sans fichier audio |

### L'architecture

```mermaid
flowchart LR
    subgraph Montre["Une montre"]
        UI["Tâche LVGL<br/>priorité 4<br/>dessin + tactile"]
        W["Tâche tama<br/>priorité 3<br/>protocole + envois"]
        BLE["NimBLE host<br/>callbacks GAP/GATT"]
        NVS[("NVS<br/>main · bak · devid")]
        UI -- "file de commandes" --> W
        W -- "file d'événements UI" --> UI
        BLE -- "file de messages" --> W
        W <--> BLE
        W <--> NVS
    end
    BLE <-- "GATT 72 octets" --> Peer["L'autre montre"]
```

Trois règles tiennent l'ensemble :

1. **La tâche LVGL ne fait jamais de Bluetooth bloquant.** Elle dessine et
   reçoit le doigt ; tout le reste passe par des files.
2. **Aucun appel LVGL depuis une autre tâche.** Un timer de 100 ms vide la file
   d'événements d'interface (toasts, partenaires, confirmations, résultats).
3. **L'état est écrit avant l'écran, et l'écran avant la réponse.** Répondre
   d'abord laissait la montre qui reçoit avec une grossesse en mémoire et rien
   à l'écran, le temps que l'envoi fasse ses trois essais.

### Le protocole

Une trame **fixe de 72 octets**, petit-boutiste, protégée par un CRC16-CCITT.
Elle tient dans une seule écriture GATT : pas de fragmentation, pas de
réassemblage, pas d'état partagé.

| Zone | Octets | Contenu |
|---|---|---|
| En-tête | 0–5 | `T`, `P`, version, type, acceptation, drapeaux |
| Identités | 6–17 | montre émettrice, numéro de séquence, empreinte de réseau |
| Ids du couple | 18–37 | compagnon, partenaire, bébé, gardien, nonce de combat |
| Génome | 38–45 | huit gènes |
| Caractéristiques | 46–53 | points de vie, attaque, défense, vitesse |
| Vie | 54–57 | génération, étape, faim, joie |
| Nom | 58–69 | douze octets, UTF-8 tronqué proprement |
| Contrôle | 70–71 | CRC16 sur les 70 premiers octets |

Quatorze types de messages : `HELLO`, `MARRY_REQ/ACK`, `FIGHT_REQ/ACK`,
`DIVORCE/ACK`, `BABY_REQ/ACK`, `STEAL/ACK`, `STATE`, `POWER/ACK`.

Un `POWER` transporte l'identifiant du bébé, son **génome**, son caractère et
l'heure du déclenchement — **pas les dégâts**. La montre qui le reçoit compare le
génome : même bébé, elle rejoue le pouvoir sur sa collection ; bébé inconnu,
elle affiche la **carte miroir** sans rien appliquer. Un pouvoir reçu deux fois
est reconnu (`power_seq` + `power_last`) et simplement acquitté.

**Cache-cache n'ajoute aucun message.** Le jeu n'échange rien : il **écoute**
les annonces BLE de l'autre montre. `tama_ble_live_rssi()` expose la dernière
annonce entendue (identifiant, RSSI, âge) ; la page garde le scan ouvert tant
qu'elle est affichée, et le referme en partant.

**Le déterminisme est une décision de conception, pas un détail.** Les deux
montres doivent trouver le même vainqueur et le même bébé. Elles partagent une
graine calculée des deux nonces et des deux identifiants, puis **ordonnent les
deux compagnons par identifiant** avant de simuler. Sans ce tri, chaque montre
obtiendrait un résultat différent (A frappe avant B). Les tests vérifient les
300 premières graines dans les deux sens.

### La mémoire

Trois clés dans la NVS, namespace `tama` :

| Clé | Rôle |
|---|---|
| `main` | état courant : en-tête `TMSV`, version, longueur, CRC32 |
| `bak` | copie de l'état précédent, écrite avant chaque sauvegarde |
| `devid` | identifiant stable de la montre, dérivé de l'adresse MAC |

La sérialisation est **explicite, champ par champ** — jamais un `memcpy` de la
structure. C'est ce qui permet de relire une sauvegarde ancienne sans la casser :
une sauvegarde v1 à v4 se relit en v5 : les teintes et les silhouettes sont
conservées, le caractère est tiré du génome et les points de vie sont rendus
pleins.

| Version | Apport | Migration |
|---|---|---|
| v1 | compagnon, couples, journal | — |
| v2 | dernier partenaire choisi | champs ajoutés en fin de charge |
| v3 | collection de dix bébés + grossesse | le bébé unique entre dans la collection |
| v4 | une silhouette par bébé | silhouette attribuée à la lecture, teinte conservée |
| v5 | caractère, points de vie, pouvoir usé, effet en cours | caractère tiré du génome, PV pleins, pouvoir disponible |

Un bébé coûte **45 octets plus son nom** (~50 octets en pratique) : dix bébés
ajoutent donc environ **500 octets** au blob. Le tampon de sérialisation fait
2 048 octets, ce qui laisse de la marge pour la collection complète et les
champs à venir.

### Le budget

| Ressource | Valeur |
|---|---|
| Partition application | 14 Mo (`0xE00000`) |
| Binaire compilé | **6 613 392 octets** (~6,3 Mo) |
| Marge libre | **~55 %** |
| Une image d'animation | 190 × 190 RGB565, 60 ms/image, **72 Ko** |
| Collection de dix bébés | **≈ 500 octets** (dessinés, pas imageés) |

Les silhouettes dessinées ne sont pas qu'une élégance : à 72 Ko l'image, dix
bébés animés ne tiendraient pas dans la flash. Le dessin est la seule manière
d'avoir dix créatures distinctes sans exploser le budget.

### Les tests

Le cœur du jeu (`tama_core.c`, `tama_msg.c`, `tama_codec.c`) est du **C pur**,
sans ESP-IDF. Il se teste donc sur l'ordinateur — et, la machine de
développement n'ayant plus de compilateur hôte, **directement sur la montre** :

```powershell
idf.py -DTAMA_CORETEST=ON build
idf.py -p COM5 flash monitor
```

```
[ ok ] defaut et pet
[ ok ] mariage, divorce, troisieme
[ ok ] bebe partage et codec
[ ok ] relecture d'une sauvegarde v2
[ ok ] relecture d'une sauvegarde v3
[ ok ] grossesse, portee et divorce
[ ok ] memoire du partenaire
[ ok ] garde et vol
[ ok ] determinisme du combat
[ ok ] messages
[ ok ] personnalites et pouvoirs
[ ok ] journal circulaire
1576 verifications, 0 test(s) en echec
```

Ce qui n'est **pas** testable sans les montres : la pile Bluetooth réelle, la
portée, la consommation, le rendu sur la dalle AMOLED et le tactile. Ces
campagnes se font par captures série — voir [la fabrication](docs/04-fabrication.md).

---

## Les bugs, et ce qu'ils ont appris

Un prototype se juge autant à ce qui a cassé qu'à ce qui marche. Voici les onze
bugs qui ont le plus appris au projet ; le détail complet (symptôme, mesure,
cause, correctif, preuve) est dans **[docs/05-bugs.md](docs/05-bugs.md)**.

| # | Symptôme | Cause | Correctif |
|---|---|---|---|
| 1 | Écran strié, jusqu'à **216 erreurs SPI en 48 s** | tampon de rebond de 32 Ko par transaction, RAM interne saturée par le Bluetooth | transferts découpés en 8 Ko, tampons LVGL à 50 lignes, images RGB565 au lieu du décodeur GIF |
| 2 | La moitié des icônes ne répondaient pas | le dessin décoratif (anneau, trait) captait l'appui à la place du bouton | tuiles de 78 × 66, dessin non cliquable, événement lu sur la cible courante |
| 3 | La montre redémarrait pendant une demande | tâche NimBLE à 4 Ko et décodage fait dans le callback GATT | tâche à 8 Ko, décodage déplacé sur la tâche de travail |
| 4 | Le choix d'un partenaire disparaissait sous le doigt | liste reconstruite 2 à 3 fois par seconde, même pendant un appui | reconstruction seulement quand un pair change, jamais pendant un doigt posé |
| 5 | Une demande restait bloquée **54 s** | `wait_reply()` n'était pas pompé pendant l'attente | attente découpée, recherche arrêtée à l'échéance |
| 6 | La réponse au mariage se perdait | elle partait en notification sur un lien entrant, impossible à notifier | on coupe le lien, on repart en client et on **écrit** ; trois essais, séquence rejouée |
| 7 | Le compte à rebours n'apparaissait que sur une montre | la montre qui reçoit répondait **avant** de mettre son écran à jour, et la carte n'était pas reconstruite | ordre état → écran → réponse, page qui se répare toute seule, nonce de réponse déterministe |
| 8 | Le bouton retour de la page « Bebes » ne répondait pas | cible de 44 px collée à 8 px du bord de la dalle | cible de 62 × 62, rond à 22 px du bord |
| 9 | Coutures en rayons, goutte bancale, joues invisibles | triangles non jointifs, demi-courbe échantillonnée, joue rose sur bébé rose | triangles gonflés de 2,5 px, tour complet de la courbe, joues en blanc translucide |
| 10 | Le pouvoir de l'autre montre s'appliquait chez soi | même identifiant pour deux bébés différents ; le récepteur rejouait sur sa collection | génome dans la trame, caractère figé avant le tir, carte miroir |
| 11 | Un bip strident, puis un sifflement continu | onde carrée à 3 kHz ; flux I2S vidé entre deux bips, la DMA rejoue le dernier tampon ; codec coupé en plein flux | sinusoïde 1,4 kHz avec fondus, silence écrit entre les bips, mute puis fermeture après silence |

> **La leçon commune** : presque tous ces bugs venaient d'une **hypothèse sur
> l'ordre des choses** — l'ordre des tâches, l'ordre des écritures, l'ordre des
> couches tactiles. Les corriger a consisté, à chaque fois, à rendre l'ordre
> explicite et à le journaliser pour pouvoir le prouver.

### Trois pièges propres aux pouvoirs (v0.17)

Cette fonctionnalité n'a pas provoqué de plantage, mais elle a trois pièges de
conception qui méritent d'être écrits :

1. **Une aura qui bloque ne consume pas la piranha.** Si elle partait quand
   même, le joueur perdrait son unique pouvoir pour rien : le code rend `-1`
   sans écrire `used`, et la piranha pourra repartir plus tard.
2. **Le terroriste meurt même protégé.** L'aura annule les dégâts, pas
   l'explosion : il disparaît et son pouvoir est consommé. C'est une règle de
   jeu, pas un oubli — mais elle doit être dite.
3. **Un rattrapage doit être borné.** La piranha rattrape tous les coups dus
   après une extinction ; si l'horloge a sauté, la boucle est plafonnée à 64
   coups et un effet absurdement lointain est effacé, au lieu de durer des
   heures.

---

## Les preuves

Le prototype n'est pas une maquette. Ce qui a été mesuré sur la montre :

```
TAMA: demarrage precedent : allumage (1)
TAMA: 1 couple(s), partenaire retenu 191F4E80 «Sushi»
TAMA: collection : 2 / 10 bebe(s)
TAMA: effet en cours : piranha, 1720 s restantes
TAMA: pouvoir recu de 191F4E80 : piranha, 1 mort(s), applique
TAMA: pouvoir de l'autre montre : aura chez Maki (nonce 1764870000, bebe 3F2A9C11 pas a nous)
TAMA: cache-cache : 9AAC9B5A -63 dBm, ~3.4 m, barre 62, bip 800 ms
TAMA: compte a rebours : Bebe dans 42 min (2454 s)
TAMA/BLE: advertising
```

Ces lignes sont les **formats réellement produits** par le firmware ; elles
disent l'état, l'effet en cours et le compte à rebours.

| Preuve | Valeur |
|---|---|
| Compilation | ESP-IDF 5.5.1, LVGL 9.3, `-Og` (jamais `-O2` sur le `main`) |
| Binaire | 6 613 392 octets, partition de 14 Mo, ~55 % libres |
| Tests du cœur | **1 576 vérifications, 0 échec**, exécutées sur la montre |
| Sauvegarde | v5, relecture v2, v3 et v4 vérifiée sur cible |
| Bluetooth | service privé, MTU 247, 72 octets par message, 2 liens |
| Écran | 410 × 502, animation 60 ms/image, 0 erreur SPI après correctifs |
| Dalle | transferts 8 Ko, tampons LVGL 50 lignes |
| Son | bip 1,4 kHz, I2S 24 kHz, volume 66/100, muet si le codec manque |

Les captures d'écran de ce dépôt sont des **reconstitutions fidèles** : elles
rejouent les positions, couleurs et textes du firmware (et la géométrie exacte
des silhouettes) pour être lisibles sur GitHub. Les captures brutes de la
montre, elles, sont dans l'historique du projet et servent de preuve de rendu.

---

## Le studio

Le compagnon ne se code pas : il se **règle**. Le studio est un panneau web
local (aucune connexion sortante) qui montre les deux montres à l'échelle 1:1,
avec le vrai GIF et la vraie icône, et qui compile le firmware de chaque montre.

<img src="docs/img/studio.png" alt="Studio : deux montres, nom, GIF, icône, animations, compiler, flasher" width="100%">

| Colonne | Contenu |
|---|---|
| **Montres** | les fiches `montre1` / `montre2` : nom du compagnon, taille du binaire, date, port série |
| **Aperçus** | lanceur et page du compagnon, 410 × 502, rendus par les mêmes outils que la compilation |
| **Réglages** | nom, GIF du compagnon, icône du lanceur, animations de mariage / combat / divorce |
| **Actions** | écrire dans le firmware, compiler, flasher, effacer la mémoire |

```powershell
.\2pets-studio.cmd          # ouvre http://127.0.0.1:8099
```

Le studio n'exécute rien lui-même : il appelle l'atelier en ligne de commande,
qui fait le vrai travail. Les deux entrées sont équivalentes, l'une à l'écran,
l'autre en texte.

---

## État et feuille de route

### Ce qui est fait et vérifié

- [x] Compagnon animé, nom, statut, mémoire, journal de seize événements
- [x] Six actions, surcouches d'action, « Fermer » des deux côtés
- [x] **Cache-cache** : distance par RSSI, barre, bip, « TROUVE ! »
- [x] Bluetooth : découverte, mariage, combat, divorce, bébé, vol
- [x] Collection de dix bébés, dix silhouettes, dix teintes, grossesse d'une heure
- [x] **Caractères, 30 points de vie et cinq pouvoirs** (v0.17), un seul usage
- [x] **Pouvoirs entre deux montres** (v0.18) : carte miroir, ACK, trois bugs corrigés
- [x] Persistance v5, migrations v1 → v5, divorce qui efface tout
- [x] Studio de personnalisation et atelier de compilation
- [x] 1 576 vérifications automatiques, exécutées sur la montre

### Ce qui reste à faire

| Chantier | Pourquoi | État |
|---|---|---|
| **Boîtier** | l'objet doit se porter ; le prototype est une carte de développement | à concevoir |
| **Autonomie** | la batterie et la consommation réelle ne sont pas encore mesurées | à instrumenter |
| **Appairage sécurisé** | aujourd'hui, aucune authentification : un lien de couple chiffré est nécessaire pour un produit | à faire |
| **Campagne à deux montres** | rejouer mariage, combat, bébé, vol sur une paire fraîchement flashée, journal en main | en cours |
| **Calibrer le cache-cache** | le RSSI dépend des murs, du corps et de la pièce | à mesurer |
| **Autonomie du scan continu** | le jeu garde le scan ouvert : combien de minutes ? | à instrumenter |
| **Industrialisation** | test de production, gravure des identifiants, garantie | à planifier |
| **Application compagnon** (option) | pas nécessaire au jeu ; utile pour la sauvegarde et la mise à jour | à décider |
| **Équilibrage des pouvoirs** | cinq caractères, un seul usage : il faut jouer pour calibrer | à tester |
| **Indicateur d'effet** | la piranha et l'aura ne s'affichent aujourd'hui que dans le journal | à concevoir |
| **Divergence hors portée** | un `POWER` non reçu laisse les deux collections différentes | assumé, à documenter |

### Les limites, dites franchement

- Le prototype tourne sur **une carte de développement**, pas dans un boîtier.
- **L'autonomie n'est pas mesurée.** La consommation Bluetooth + écran est le
  point à vérifier en premier pour un produit.
- **Pas d'appairage cryptographique** : n'importe qui connaissant le service
  peut écrire une trame. Acceptable pour un jouet entre amis, pas pour un
  produit commercial.
- **Dix bébés par couple, pas plus** : une naissance prend une place, une heure
  par bébé.
- Les textes du firmware sont en **ASCII** (la police embarquée est limitée à
  l'ASCII) ; l'accentuation complète est un travail de police à prévoir.
- **Une seule montre branchée à la fois** en développement : les deux montres ne
  peuvent pas être flashées simultanément.
- **L'effet en cours n'a pas d'indicateur à l'écran** : il est dans le journal
  (`effet en cours : piranha, 1720 s restantes`). Un compteur visible est à
  concevoir.
- **Un pouvoir non reçu par l'autre montre** laisse les deux collections
  divergentes jusqu'au prochain pouvoir. C'est la limite assumée du « rejouer
  plutôt que transmettre ».
- **La distance du cache-cache est une estimation**, pas une mesure : les murs,
  le corps et la main sur la montre la déplacent. C'est un jeu de chaud/froid.
- **Le scan continu du cache-cache coûte de la batterie** : il tourne tant que
  la page est ouverte. L'autonomie du jeu n'est pas mesurée.
- **Le bip n'a pas de réglage de volume** : il est fixé à 66/100 dans le code.

---

## Le code

Tout le code utile est publié **tel quel**, dans [`code/`](code/README.md) :

```
code/
├── firmware/
│   ├── components/tamagoshi/     le cœur du jeu (C et C++)
│   │   ├── tama_core.c           compagnons, couples, bébés, combats
│   │   ├── tama_msg.c            trame BLE de 72 octets, CRC16
│   │   ├── tama_codec.c          sauvegarde versionnée, champ par champ
│   │   ├── tama_store.c          NVS : main, bak, devid
│   │   ├── tama_ble.c            advertising, scan, GATT client + serveur
│   │   ├── tamagoshi_app.cpp     les pages, les surcouches, la tâche de travail
│   │   ├── test/test_core.c      les 1 576 vérifications
│   │   └── README.md             mode d'emploi du composant (41 Ko)
│   ├── main/                     branchement dans le lanceur de la montre
│   ├── patches/                  correctif documenté du pilote d'écran
│   ├── partitions.csv            table de partitions (application : 14 Mo)
│   └── sdkconfig.defaults        Bluetooth, PSRAM, LVGL
├── outils/
│   ├── plugin/                   atelier PowerShell (build, flash, variantes)
│   ├── studio/                   panneau web local
│   └── tools/                    GIF → C, icône, captures série, sniff
└── README.md                     carte du code, ce qui est exclu et pourquoi
```

Quelques points d'entrée :

| Fichier | À lire pour comprendre |
|---|---|
| [`tama_core.h`](code/firmware/components/tamagoshi/include/tama_core.h) | le modèle métier, en un en-tête |
| [`tama_msg.c`](code/firmware/components/tamagoshi/tama_msg.c) | le protocole, octet par octet |
| [`tamagoshi_app.cpp`](code/firmware/components/tamagoshi/tamagoshi_app.cpp) | les écrans, les dessins, l'orchestration |
| [`test_core.c`](code/firmware/components/tamagoshi/test/test_core.c) | ce que le projet considère comme vrai |

---

## Versionner ce dépôt

Le dépôt est **versionné** et mis à jour à la demande (« met a jour »). Chaque
mise à jour :

1. met à jour la documentation et les images si nécessaire ;
2. incrémente `VERSION` et `CHANGELOG.md` ;
3. pour un **développement important**, travaille sur une branche `vX.Y-sujet`,
   puis la fusionne dans `main` ;
4. crée un commit daté et un tag `vX.Y.Z`, et pousse le tout.

La procédure exacte, la politique de tags et la routine de publication sont
décrites dans **[docs/07-versionner.md](docs/07-versionner.md)**.

| Version | Date | Jalon |
|---|---|---|
| **v0.19** | 2026-12-05 | cache-cache : distance par RSSI, bip de proximité |
| v0.18 | 2026-12-04 | pouvoirs entre deux montres, carte miroir |
| v0.17 | 2026-12-04 | caractères, points de vie et pouvoirs des bébés |
| v0.16 | 2026-12-02 | dix silhouettes de bébés, sauvegarde v4 |
| v0.15 | 2026-12-02 | compte à rebours des deux côtés, bouton retour |
| v0.14 | 2026-12-02 | collection de dix bébés, grossesse d'une heure |
| v0.12 | 2026-11-28 | mariage et combat deviennent des scènes |
| v0.06 | 2026-11-15 | studio de personnalisation |
| v0.1 | 2026-11-15 | première version : 3 pages, 6 actions, BLE |

L'historique complet est dans **[CHANGELOG.md](CHANGELOG.md)**.

---

## Crédits

- **Carte** : Waveshare ESP32-S3-Touch-AMOLED-2.06.
- **Logiciels** : Espressif ESP-IDF 5.5.1, esp-brookesia 0.5.0, LVGL 9.3,
  NimBLE, Montserrat (SIL Open Font License).
- **Images** : captures et reconstitutions produites pour ce dépôt ; les
  animations du compagnon sont des contenus du projet.
- **Code** : publié pour lecture et évaluation. Voir
  [LICENCE.md](LICENCE.md) — tous droits réservés.

<div align="center">
<sub>2 Family Pets · prototype · décembre 2026</sub>
</div>
