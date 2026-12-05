# Tamagoshi — plugin « 2pets » pour montre ESP32-S3

Compagnon virtuel pour deux montres **Waveshare ESP32-S3-Touch-AMOLED-2.06**
identiques. Deux compagnons se rencontrent en **BLE**, se marient, se battent,
font un bébé, divorcent — et le vainqueur d'un combat peut **voler le bébé** de
l'autre.

Le plugin est un **composant ESP-IDF autonome** (`components/tamagoshi/`) : on
le copie dans n'importe quel projet dérivé de la base `montre206`, on ajoute
trois lignes, et il devient **l'unique application du lanceur** : le lanceur
n'a qu'une page, celle du compagnon. Le seul fichier à remplacer d'une montre à
l'autre est **`pet.gif`**.

La **barre d'état de Brookesia est masquée** (stylesheet du projet hôte, §2) :
plus de bande orange de 50 px en haut, plus d'heure ni de batterie système.
L'écran entier (410 × 502) appartient au compagnon.

---

## 1. Ce que fait l'application

### Page d'accueil

```
┌──────────────────────────────────────────┐
│ (cache)  (partenaire)  (marier)          │   bandeau haut
│                                          │
│              ┌────────────┐              │
│              │            │              │
│              │  le GIF    │              │   compagnon 190 × 190
│              │  animé     │              │
│              └────────────┘              │
│                 Mochi                    │
│            Marie avec Mira               │
│          3 bebes · dernier : Minus       │    ou « Bebe dans 42 min »
│                                          │    pendant une grossesse
│  (battre)      (divorcer)      (bebes)   │   bandeau bas
└──────────────────────────────────────────┘
```

- **Bandeau haut** : cache-cache · chercher un partenaire · se marier.
- **Bandeau bas** : se battre · divorcer · ouvrir la collection de bébés.
- Toucher le compagnon comme la tuile « Bebes » mène à la **collection** ; le
  bouton « Faire un bebe » est sur cette page.

> L'icône **réseau** reste hors de l'accueil. La page WiFi existe toujours dans
> le code (`build_net`, page `PAGE_NET`), mais le bandeau haut est désormais
> complet (cache-cache, partenaire, marier). Le BLE, lui, ne dépend pas du WiFi
> (voir § 2 bis).

Chaque icône est une **tuile tactile de 78 × 66** qui englobe le pictogramme
*et* sa légende : viser le texte fonctionne comme viser le dessin. Le dessin
lui-même (anneaux, traits, arcs) est décoratif et ne capte jamais l'appui —
c'est ce qui rendait la moitié des icônes muettes auparavant.

Au démarrage, la montre affiche **une seule page de lanceur** : l'icône du
compagnon, centrée, avec son nom. Un appui ouvre directement la page Maki.

Pour **revenir au lanceur**, glisser le doigt vers le haut depuis le bas de
l'écran : la barre de navigation Brookesia (invisible au repos) apparaît avec
les boutons retour / accueil / applications récentes. C'est le geste standard
de la base `montre206`.

### Page « Cache-cache »

Un jeu de proximité, **sans effet sur le couple** : une montre reste dans une
pièce, l'autre la cherche au signal Bluetooth.

- page `PAGE_HIDE`, ouverte par la première tuile du bandeau haut ;
- **distance estimée** en 48 px, **état** en 26 px, **barre** de 340 × 30,
  **diagnostic** en 12 px (`signal -63 dBm - il y a 120 ms`) ;
- consigne « Approche-toi : plus le bip est rapide, plus l'autre montre est
  proche. » et note « Jeu facultatif : ton couple ne change pas. » ;
- états : `glacial`, `tiede`, `chaud`, `tres chaud`, `brulant`, `TROUVE !`,
  `signal perdu` ;
- **victoire** : ≤ 1 m tenu **1,2 s** sur la distance lissée ; l'écran passe au
  vert et la barre à 100 % ;
- **bip** : 6 ms à 1,4 kHz, de 90 ms (près) à 1,6 s (loin), silence écrit entre
  deux bips ; sans haut-parleur, le jeu continue muet ;
- le **scan reste ouvert** tant que la page est affichée ; il est refermé en
  quittant la page.

Le calcul de distance et le modèle RSSI sont détaillés dans
[03 · technique](../../../../docs/03-technique.md#4-bis-le-cache-cache).

### Page réseau (en sommeil)

Même principe que le composant réseau de Cadran : liste des WiFi, choix du
réseau, mot de passe au clavier. **Elle n'est pas nécessaire au jeu** : tout
passe en BLE, sans routeur ni Internet. Cette page ne sert qu'à marquer deux
montres comme appartenant à la même « meute ».

Le SSID est mémorisé dans la NVS par le driver WiFi ; le plugin en calcule une
**empreinte de meute** (FNV-1a sur 32 bits) qui part dans l'advertising BLE.
Deux montres s'ignorent si **les deux** ont une empreinte différente ; si l'une
n'a rien configuré (empreinte 0), elles se voient quand même. C'est le « mode
ouvert ».

L'icône réseau est retirée de l'accueil pour l'instant ; la page reste
construite à la demande si on la rappelle.

### Page « Bébés » : la collection

C'est la portée du couple : une collection de **dix bébés au maximum**, chacun
avec **sa silhouette** et **sa teinte**.

```
┌──────────────────────────────────────────┐
│  <   Bebes                        3 / 10 │
│  ┌────────────────────────────────────┐  │
│  │ (oeuf)  Bebe dans 42 min           │  │  grossesse en cours
│  │         il naitra tout seul        │  │  (compte à rebours)
│  │         [==================---]    │  │
│  └────────────────────────────────────┘  │
│  ┌────────────────────────────────────┐  │
│  │            Faire un bebe           │  │  seulement si c'est possible
│  └────────────────────────────────────┘  │
│  ┌──────────────┐  ┌──────────────┐      │
│  │ (rond) Minus │  │ (coeur) Plume│      │  une forme, une teinte,
│  │ ( )aura gen.1│  │ (*)ter. gen.1│      │  un caractere, une barre de vie
│  │ [=========]  │  │ [=======---] │      │
│  └──────────────┘  └──────────────┘      │
└──────────────────────────────────────────┘
```

* **Un bébé par heure** : entre la demande et la naissance il y a **une heure
  de grossesse** (`TAMA_GESTATION_S`). L'œuf porte la couleur du bébé qui va
  naître, et une barre montre l'avancement. Pendant ce temps, une deuxième
  demande est refusée (« déja enceinte »).
* **Dix silhouettes et dix teintes** (`TAMA_BABY_SHAPES`, `TAMA_BABY_COLORS`),
  tirées du génome puis décalées si elles sont déjà prises par un autre bébé de
  la collection. Comme il y a exactement dix places, dix formes et dix
  couleurs, **une collection pleine montre les dix silhouettes et les dix
  teintes, chacune une seule fois**.
* Les silhouettes (rond, œuf, carré, triangle, étoile, cœur, hexagone, goutte,
  fleur, losange) sont **dessinées**, pas des images : quelques centaines
  d'octets de code, contre 72 Ko de flash par image animée. Le visage (yeux,
  joues, bouche) est posé dans une boîte propre à chaque forme, sinon il
  déborderait du triangle ou de la goutte.
* **Le bébé est tiré à la demande**, pas à la naissance : les deux montres
  trouvent le même (même graine, mêmes parents) et l'échéance est une **date
  absolue**. Une montre éteinte accouche donc au rallumage, une heure plus tard,
  toute seule — et si son horloge est revenue en arrière, la grossesse repart
  de zéro au lieu de durer un temps absurde.
* La collection **survit à l'extinction** (NVS, version 5 de la sauvegarde :
  dix bébés, avec leur caractère et leurs points de vie, tiennent dans moins de
  400 octets) ; elle n'est effacée que par un **divorce**, comme le reste de la
  mémoire du couple.

La naissance affiche une carte « Naissance ! » : le bébé **en grand** (sa
silhouette, sa teinte, 150 px), son nom, **son caractère** (c'est là qu'il se
révèle), sa génération et sa place dans la collection, puis « Fermer ».

### Les caractères et leurs pouvoirs

Chaque bébé reçoit, **à sa conception**, un caractère tiré de son génome — donc
le même sur les deux montres, sans avoir à le transmettre. Il ne change plus.
Il se **révèle à la naissance** et s'active en touchant la vignette du bébé :
la fiche montre sa silhouette en grand, son nom, son caractère, ses points de
vie et un bouton **Activer**.

| Caractère | Pouvoir | Durée |
|---|---|---|
| **piranha** | retire 3 PV par minute au premier bébé vivant ; chaque bébé tombe en 10 minutes | 30 minutes |
| **neutre** | ne fait rien du tout (trois « z » s'envolent) | instantané |
| **terroriste** | explose : −80 % des PV à tous les autres, et elle meurt | instantané |
| **solaire** | rend ses 30 PV à toute la collection | instantané |
| **aura** | protège la collection de toute attaque | 30 minutes |

* **30 points de vie** par bébé (`TAMA_BABY_HP`) : à 3 PV par minute, la
  piranha tue un bébé toutes les dix minutes, trois en une demi-heure. La barre
  de vie de la vignette passe du vert au jaune puis au rouge.
* **Un pouvoir ne part qu'une fois.** Une fois utilisé, le signe du caractère
  reste mais s'estompe ; la fiche dit « Son pouvoir a déjà servi ».
* **Piranha et terroriste demandent confirmation** (« il n'y a pas de retour en
  arrière »), comme le mariage et le combat. Les trois autres partent au
  premier appui.
* **Un seul effet à la fois.** Une aura en cours **annule** une piranha (elle ne
  se consume pas et pourra repartir plus tard) ; le terroriste explose quand
  même, mais ne touche personne.
* **Les dégâts sont calculés à partir de l'heure de déclenchement**, jamais de
  l'heure courante. La montre qui reçoit le pouvoir par le BLE rejoue donc
  exactement la même chose, même si son horloge retarde de quelques secondes.
* **La piranha continue montre éteinte** : au rallumage, la montre rattrape
  tous les coups dus d'un seul élan, avant d'afficher la collection.
* Un bébé **mort disparaît** de la collection (son emplacement se libère, une
  nouvelle naissance peut le reprendre). Le divorce efface tout, comme avant.

### Les six actions

| Action | Pré-requis | Effet |
|---|---|---|
| **Chercher** | — | scan BLE 15 s, liste des montres à portée, choix d'un partenaire |
| **Marier** | partenaire choisi, célibataire | joue **l'animation de mariage** de la montre, envoie la demande ; l'autre montre joue **la sienne** et doit toucher « J'accepte » (25 s) ; si c'est oui, les deux mémorisent le mariage et affichent « Mariés ! ». « Fermer » ramène à l'accueil |
| **Battre** | partenaire choisi | joue **l'animation de combat**, envoie le défi ; l'autre montre joue la sienne et doit **accepter** (25 s) — un refus arrête tout ; sinon échange de nonces + caractéristiques, simulation déterministe, et les deux affichent le même résultat (vainqueur, PV restants) |
| **Divorcer** | — (aucun pré-requis) | joue **l'animation de divorce** de la montre, prévient l'autre montre (qui joue la sienne), puis **efface la mémoire du couple des deux côtés** — bébés et grossesse compris : retour à « célibataire », prêt à chercher un nouveau partenaire. « Fermer » ramène sur la page du compagnon |
| **Bébés** | marié, pas déjà enceinte, moins de dix bébés | ouvre la **collection** ; c'est là que se trouve « Faire un bebe », qui ouvre une grossesse d'une heure. Le génome est calculé des deux côtés à partir des deux parents : même bébé des deux côtés |
| **Vol de bébé** | gagner un combat contre la montre qui garde son bébé | le bébé change de garde, les deux montres le savent |

### Comment la réponse revient

L'autre montre ne peut pas nous **notifier** (elle n'est pas abonnée à notre
caractéristique TX sur le lien qu'elle a ouvert). La réponse arrive donc dans
l'autre sens : après l'envoi, la montre qui demande **coupe le lien**, attend,
et l'autre se **connecte et écrit** dans RX — sens qui marche toujours.

Trois précautions en découlent, toutes dans le code :

- un envoi commence par **couper tout lien entrant** (jamais de notification
  dessus) puis repart en client ;
- il est retenté **trois fois**, avec une pause croissante, chacun sur un lien
  neuf ;
- une demande répétée (renvoi à 9 s) est reconnue à son `seq` : la réponse est
  rejouée sans redemander à l'utilisateur, et un combat n'est pas compté deux
  fois.

**Du côté de celui qui répond, l'ordre compte** : on écrit l'état, on prévient
l'écran, et seulement ensuite on répond. Répondre d'abord laissait la montre qui
reçoit avec une grossesse en mémoire et **rien à l'écran** (le temps que
`send_msg` fasse ses trois essais). La demande de bébé, elle, est
**idempotente** : le nonce de réponse est tiré de la demande
(`nonce_req ^ identifiant`), si bien qu'une demande renvoyée redonne le *même*
bébé ; la montre qui le garde déjà **confirme** au lieu de refuser « déjà
enceinte », et le demandeur réessaie une fois au bout de 9 s. Sans cela, une
réponse perdue laissait une montre enceinte et l'autre pas.

Si une action redémarre la montre, la première ligne à lire est celle du
démarrage suivant :

```
TAMA: demarrage precedent : panic (4)      -> plantage logiciel
TAMA: demarrage precedent : tension trop basse (9)  -> alimentation
TAMA: demarrage precedent : watchdog de tache (6)   -> tache bloquee
```

### Mémoire de l'autre

L'état garde jusqu'à **4 relations** :

- `connu` (croisé mais pas marié),
- `marié` (partenaire actif),
- `divorcé` (souvenir, avec date).

Un **journal circulaire de 16 événements** conserve les faits marquants
(naissance, mariage, divorce, combat gagné/perdu, bébé volé/perdu). La page
d'accueil affiche le dernier souvenir.

C'est ce qui répond au scénario : après un divorce, `active = -1` ; une
**troisième montre** peut être découverte puis épousée, et l'ancienne relation
reste dans l'historique.

---

## 2. Installation dans un projet

### Cas normal (projet déjà dérivé de `montre206`)

```powershell
# 1. copier le composant
Copy-Item -Recurse components\tamagoshi  C:\chemin\mon-projet\components\

# 2. main/CMakeLists.txt : ajouter le dossier d'en-tetes
#    (PAS un REQUIRES : cela restreindrait les dependances du main)
INCLUDE_DIRS "." "../components/tamagoshi/include"

# 3. main/main.cpp : include + installation
#include "tamagoshi_app.hpp"

AppTamagoshi *tama = new AppTamagoshi();
ESP_BROOKESIA_CHECK_FALSE_EXIT(
    (s_phone->installApp(tama) >= 0), "Installation de l'app Tamagoshi echouee");

# 4. sdkconfig.defaults : activer BLE + GIF
CONFIG_BT_ENABLED=y
# CONFIG_BT_BLUEDROID_ENABLED is not set
CONFIG_BT_NIMBLE_ENABLED=y
CONFIG_BT_NIMBLE_MAX_CONNECTIONS=2
CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=4096
CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU=247
CONFIG_LV_USE_GIF=y
```

`plugin/install.ps1 -Project <chemin>` fait les quatre étapes (copie +
patch des deux fichiers + sdkconfig.defaults). Il ne touche pas au `sdkconfig`
existant : si le projet a déjà été configuré, relancer `idf.py reconfigure`
après avoir supprimé `sdkconfig`, ou ajouter les lignes à la main (le script
affiche le bloc à coller).

### Supprimer aussi la barre d'état de l'accueil

L'application, elle, ne demande jamais la barre : `AppTamagoshi` est construit
avec `use_status_bar = false`. Pour que le **lanceur** n'en affiche plus non
plus (dans ce projet, c'est ce qui a supprimé la bande orange de 50 px),
modifier le stylesheet Brookesia du projet :

```cpp
// components/esp_brookesia/src/systems/phone/stylesheets/default/dark/stylesheet.hpp
.status_bar = {
    .data = ESP_BROOKESIA_PHONE_DEFAULT_DARK_STATUS_BAR_DATA(),
    .visual_mode = ESP_BROOKESIA_STATUS_BAR_VISUAL_MODE_HIDE,
},
```

C'est un réglage du projet hôte, pas du composant : il n'est pas appliqué par
`install.ps1`. Sans lui, le compagnon reste plein écran, mais l'accueil garde
l'heure et la batterie dans la barre du système.

### L'atelier : deux montres, deux variantes

Le **code est le même** pour toutes les montres. Ce qui change d'une montre à
l'autre, ce sont les **ressources compilées** : le GIF du compagnon, l'icône du
lanceur et, si on veut, le nom du compagnon. L'identité (identifiant 32 bits,
nom BLE `TP-XXXX`) est dérivée de l'adresse MAC : rien à configurer.

Le plus court chemin pour voir ce qu'on fait est le **studio** (panneau web,
`2pets-studio.cmd` à la racine du projet) : deux écrans 410 × 502 à l'échelle
1:1, le vrai GIF et la vraie icône, un champ pour le nom, le dépôt d'un fichier
et les boutons écrire / compiler / flasher. Il appelle l'atelier ci-dessous, il
ne le remplace pas : les deux font exactement la même chose.

D'où une variante par montre, décrite dans `plugin\variants\montre1.json` et
`plugin\variants\montre2.json` :

```json
{ "Name": "montre1", "Gif": "...\\maki.gif", "Icon": "...\\maki.png",
  "PetName": "Maki", "Port": "COM5" }
```

Le menu fait tout :

```powershell
.\plugin\tamagoshi.ps1
```

```
  1) Personnaliser la montre 1 (GIF, icone, nom)
  2) Personnaliser la montre 2
  3) Compiler montre 1 - principale
  4) Compiler montre 2 - partenaire
  5) Compiler les deux
  6) Flasher montre 1
  7) Flasher montre 2
  8) Effacer la memoire d'une montre (nouveau compagnon)
```

Chaque compilation écrit `dist\<variante>\` (bootloader, table de partitions,
ota_data et `montre.bin`) ; le flash utilise ces fichiers, donc on peut flasher
la montre 2 sans recompiler.

**Une seule montre branchée à la fois** — les deux ne peuvent pas l'être
ensemble, et ce n'est pas gênant : chaque fiche garde son port. Le panneau
retient le port dans la fiche au moment du flash ; si ce port n'existe plus
(l'autre montre est débranchée), **« Flasher » et « Effacer la mémoire » sont
grisés** et la raison s'affiche sous les boutons — `COM11 n'est pas branché`.
On branche la montre de la fiche, on clique **relire**, le port revient. Le
dialogue de confirmation nomme d'ailleurs la fiche et son compagnon
(`Flasher montre2 (Sushi) sur COM5 ?`), pour qu'un port changé par Windows ne
fasse pas flasher la mauvaise bête.

**Tout se fait depuis le panneau** : nom, GIF, icône, port, écrire, compiler,
flasher, effacer la mémoire. L'atelier en ligne de commande exécute exactement
les mêmes opérations ; il n'est jamais nécessaire.

En automatique :

```powershell
.\plugin\tamagoshi.ps1 -Action build -Variant montre2
.\plugin\tamagoshi.ps1 -Action flash -Variant montre2 -Port COM6
```

**La montre 2 n'a pas besoin d'un firmware différent sur le plan logique** :
même code, même protocole. Seules les images (et le nom) changent — et c'est
pour cela qu'il faut deux compilations si les deux compagnons sont différents.

Le fichier `components/tamagoshi/include/tama_variant.h` est réécrit à chaque
compilation ; c'est lui qui porte l'étiquette de la variante et le nom imposé
au compagnon. Ne pas l'éditer à la main.

### Nommer une nouvelle paire (jasi, jasi2…)

Le nom est une **variable**, jamais une constante du code. Elle vit dans la
fiche de la montre (`plugin\variants\<montre>.json`, champ `PetName`), passe par
`tama_variant.h` à la compilation, amorce le nom du compagnon dans la mémoire
NVS d'une montre vierge, et part dans l'advertising BLE. L'autre montre ne
connaît aucun nom d'avance : elle lit celui qu'on lui annonce.

Pour deux montres neuves, par exemple **jasi** et **jasi2** :

1. fiche *montre 1* → Nom du compagnon `jasi` → **Compiler** → **Flasher** (son port) ;
2. fiche *montre 2* → Nom du compagnon `jasi2` → **Compiler** → **Flasher** ;
3. ouvrir Tamagoshi sur les deux → **Chercher** : chacune lit le nom de l'autre.

Deux points à connaître :

- **Montre qui a déjà vécu** : le nom compilé n'amorce qu'une mémoire vierge.
  Une montre qui a déjà un compagnon garde le sien ; pour repartir sur le nom
  de la fiche, il faut **Effacer la mémoire** (panneau ou atelier), puis rouvrir
  l'application.
- **11 octets sur l'onde** : c'est la place laissée par l'advertising une fois
  l'identité et le bloc constructeur posés. La coupure respecte l'UTF-8 ; un nom
  plus long reste entier sur la montre mais arrive tronqué chez l'autre.
  `jasi`, `jasi2`, `Maki`, `Sushi` tiennent sans problème.

Le libellé « Marié avec … » suit l'annonce : la mémoire de couple garde
l'**identifiant** (stable) et le dernier nom entendu ; dès qu'on retrouve la
montre, c'est le nom qu'elle annonce qui s'affiche.

Le **statut** sous le nom suit l'état réel :

| Situation | Ligne affichée |
|---|---|
| vierge, rien en mémoire | `Célibataire` |
| partenaire choisi, pas marié | `Partenaire : Sushi` |
| mariés | `Marié avec Sushi` (et `· 3 combats` dès qu'il y en a eu) |
| après un divorce | `Divorcé de Sushi` |
| action en cours | `Mariage…` / `Combat…` / `Bébé…` |

La mémoire du couple compte les combats (`fights`, `wins`) : le statut les
affiche, et le journal garde le dernier événement.

### Changer de compagnon

```powershell
# remplacer le GIF, puis :
python components/tamagoshi/tools/pet_gif.py mon-pet.gif
```

Le GIF source peut être de n'importe quelle taille : l'outil le redimensionne
en 190 × 190 (fond du thème `#120A1E`), impose **60 ms par image** et réécrit
`components/tamagoshi/pet_asset.c` sous forme d'**images RGB565**. Le format
demandé (16 images, 60 ms) est respecté si le GIF fourni l'est ; un GIF d'une
autre cadence est re-temporisé, pas rejeté.

Pourquoi des images brutes et pas le GIF : le décodeur GIF de LVGL coûtait
assez de CPU pour saturer la file du pilote QSPI de la dalle (bandes striées).
Un blit RGB565 ne demande presque rien. Le GIF reste la source d'entrée, il
n'est simplement plus embarqué tel quel.

Pour un GIF de démonstration : `python .../pet_gif.py --demo`.

### Icône du lanceur

```powershell
python components/tamagoshi/tools/tama_icon.py            # icône par défaut
python components/tamagoshi/tools/tama_icon.py mon.png    # ta propre image
```

Produit `icons/app_icon_tamagoshi.c` (150 × 150 ARGB8888, format attendu par
Brookesia) et `icons/tama_icons.h`. Une image de n'importe quelle taille est
ramenée en 150 × 150 (contenue, centrée, transparence conservée) ; un PNG à
fond transparent est préférable.

### Animations d'action

Chaque action a **son animation, propre à chaque montre**, compilée comme le
compagnon : 190 × 190 en RGB565, 60 ms par image, 24 images au plus.

| Action | Champ du panneau | Tableau C | Démonstration si aucun GIF |
|---|---|---|---|
| Divorcer | Animation de divorce | `divorce_asset.c` | deux compagnons qui s'éloignent, un cœur qui se brise |
| Marier | Animation de mariage | `marry_asset.c` | deux compagnons qui se rejoignent, un cœur qui bat |
| Battre | Animation de combat | `fight_asset.c` | face à face, la charge, l'impact, le recul |

Dans le panneau : **Réglages → Animation de divorce / de mariage / de combat**,
déposer le GIF, puis « Compiler » et « Flasher ». Le firmware compile toujours :
sans GIF choisi, la démonstration correspondante est utilisée.

À la main :

```powershell
python components/tamagoshi/tools/pet_gif.py --as divorce mon-divorce.gif
python components/tamagoshi/tools/pet_gif.py --as marry   mon-mariage.gif
python components/tamagoshi/tools/pet_gif.py --as fight   mon-combat.gif
python components/tamagoshi/tools/pet_gif.py --as fight   --demo
```

**La place en flash** : chaque image coûte 72 Ko. La partition de l'application
est donc passée à **14 Mo** (`partitions.csv`, `storage` déplacé à `0x1000000`) ;
un build montre le total et `check_sizes.py` refuse un dépassement.

Une seule carte sert aux trois scènes (« fermer » en bas, 340 × 392) :

- **demande reçue** → l'animation de la montre + « J'accepte » / « Refuser » ;
- **demande envoyée** → la même animation, « en attente de sa réponse », **avec
  « Fermer »** : l'écran ne reste jamais sans issue ;
- **résultat** → l'animation + le verdict (« GAGNE » / « PERDU » / « ÉGALITÉ »)
  et « Fermer » ;
- **refus ou silence** → « Demande refusée » / « Défi refusé » / « Pas de
  réponse », **avec « Fermer »**.

Autrement dit : **« Fermer » est sur les deux montres, à toutes les étapes**.

Rien n'est automatique : **un mariage ou un combat suppose l'accord de l'autre
montre**. Sans réponse en 25 s, la demande est refusée. Le divorce, lui, ne
demande pas d'accord : il efface la mémoire des deux côtés, comme « Effacer la
mémoire » du panneau.

**La réponse ne passe plus par une notification.** Une montre qui a ouvert la
connexion *écrit* dans la caractéristique RX — c'est fiable ; l'autre ne pouvait
répondre que par *notification*, qui dépendait d'un abonnement sur ce lien
précis, et c'est là que les réponses se perdaient. Désormais, après avoir écrit
sa demande (et attendu l'accusé ATT de l'écriture), celui qui demande **libère le
lien** (`tama_ble_close`) ; l'autre, au moment de répondre, n'a plus de lien :
elle se **connecte et écrit** sa réponse, dans le sens qui marche toujours. Si
rien n'arrive en 9 s, la demande est **renvoyée à l'identique** ; l'autre la
reconnaît (`_cache[2]`) et répète sa réponse sans redemander à personne — et
sans recompter un combat. Une montre déjà mariée **confirme** au lieu de
refuser : c'est ce qui remet les deux d'accord.

L'animation se joue **avant** l'effacement, qui se fait en tâche de fond ; le
bouton « Fermer » ramène à l'accueil et relance un scan.

### Compiler et flasher

Le plus simple est l'atelier :

```powershell
.\plugin\tamagoshi.ps1        # menu : personnaliser, compiler, flasher
```

À la main :

```powershell
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\python_env\idf5.5_py3.11_env'
Set-Location C:\Espressif\frameworks\esp-idf-v5.5.1; . .\export.ps1
Set-Location C:\chemin\mon-projet
idf.py build
idf.py -p COM5 flash
```

La partition `factory` fait **14 Mo** (`partitions.csv`) : compagnon et trois
animations d'action compris, l'image fait ~7 Mo, soit 51 % de libre. Chaque
image d'animation pèse 72 Ko ; au-delà de la place disponible, `check_sizes.py`
refuse la compilation en le disant.

---

## 3. Architecture

```
components/tamagoshi/
├── include/
│   ├── tamagoshi_app.hpp     l'application Brookesia (UI + orchestration)
│   ├── tama_core.h           le modèle métier, sans ESP-IDF
│   ├── tama_msg.h            la trame BLE de 72 octets
│   ├── tama_codec.h          la sauvegarde versionnée
│   ├── tama_store.h          la NVS (main + secours + identité)
│   ├── tama_ble.h            le transport NimBLE
│   └── pet_asset.h           le GIF embarqué
├── tama_core.c               pets, couples, bébés, combats
├── tama_msg.c                encodage/décodage + CRC16
├── tama_codec.c              sérialisation explicite, champ par champ
├── tama_store.c              NVS : main, bak, devid, seq
├── tama_ble.c                advertising, scan, GATT client + serveur
├── tamagoshi_app.cpp         les 3 pages et la tache de travail
├── pet_asset.c               généré depuis pet.gif
├── icons/                    icône 150 × 150 générée
├── tools/                    pet_gif.py, tama_icon.py
└── test/test_core.c          tests hôte (1 279 vérifications)
```

### Threads

| Tâche | Rôle |
|---|---|
| LVGL (priorité 4) | dessine, reçoit le doigt, ne fait **jamais** de BLE bloquant |
| `tama` (priorité 3) | file de commandes + file de messages, protocole, envois BLE |
| NimBLE host | callbacks GAP/GATT ; empile dans des files, ne touche pas à LVGL |

Un timer LVGL de 100 ms vide la file d'événements d'interface (toasts,
partenaires, confirmations, résultat de combat). C'est la règle maison : aucun
appel LVGL depuis une autre tâche.

### Le transport BLE

- Service 128 bits `7a1e0001-…`, caractéristique **RX** (écriture) et **TX**
  (notification).
- Chaque montre **advertise** en permanence quand l'app tourne, et **scanne**
  seulement à la demande (15 s).
- Advertising : `flags + nom TP-XXXX + bloc constructeur 13 octets`
  (magic `TP`, version, identifiant 32 bits, empreinte réseau 32 bits).
- Pour parler : la montre se connecte en central, demande un MTU de 247,
  découvre le service et les caractéristiques, s'abonne à TX, puis écrit RX.
- Le pair répond par notification. Une seule écriture de 72 octets par message,
  donc pas de fragmentation.
- Deux liens simultanés au maximum (`CONFIG_BT_NIMBLE_MAX_CONNECTIONS=2`).

### Le protocole

Trame fixe, petit-boutiste, CRC16-CCITT :

```
'T' 'P' | ver | type | accept | flags | src | seq | net_hash |
pet_id | partner_id | baby_id | baby_owner | nonce |
genome[8] | hp atk def spd | generation stage hunger joy |
name[12] | crc16
```

14 types : `HELLO`, `MARRY_REQ/ACK`, `FIGHT_REQ/ACK`, `DIVORCE/ACK`,
`BABY_REQ/ACK`, `STEAL/ACK`, `STATE`, `POWER/ACK`.

Points de conception :

- **Combat déterministe et symétrique** : les deux camps partagent
  `seed = FNV1a(nonceA, nonceB, idA, idB)`, puis `tama_fight_duel()` ordonne les
  deux pets **par identifiant** avant de simuler. Sans ce tri, chaque montre
  obtiendrait un résultat différent (A frappe avant B). Le test hôte vérifie
  les 300 premières graines dans les deux sens.
- **Bébé symétrique** : même problème, même solution —
  `tama_baby_make_sym()` ordonne les parents par identifiant avant le tirage.
  Les deux montres obtiennent le même génome, le même identifiant, le même nom.
- **Vol de bébé** : seul le vainqueur envoie `STEAL` ; le gardien applique le
  changement, renvoie les données complètes du bébé, et le vainqueur les stocke.
  Le bébé reste **unique** (un seul propriétaire), ce qui donne un sens au vol.
- **Pouvoir rejoué, pas transmis** : un `POWER` ne transporte que l'identifiant
  du bébé et l'heure du déclenchement (`nonce`). Le destinataire appelle la même
  fonction `tama_power_fire()`, avec cette heure-là : il arrive au même résultat
  sans qu'on lui envoie les dégâts. Un `POWER` reçu deux fois est reconnu
  (`power_seq` + `power_last`) et simplement acquitté. Si l'autre montre est
  hors de portée, l'émetteur réessaie trois fois puis le dit dans son journal ;
  les deux collections divergent alors jusqu'au prochain pouvoir — c'est la
  limite assumée de cette mécanique.
- **Le même bébé, ou pas ?** Un `POWER` transporte aussi le **génome** du bébé
  (`genome[8]`) et son caractère (`flags`). L'identifiant seul ne suffit pas :
  les deux montres se sont déjà retrouvées avec le même numéro pour deux bébés
  différents — le récepteur appliquait alors *son* bébé, et une aura lancée
  devenait un terroriste à l'écran. Si le génome ne correspond pas, la montre
  affiche la carte **miroir** : même carte, même animation, le nom du compagnon
  de l'autre montre, et **rien n'est appliqué** chez elle (aucun PV, aucun
  effet, aucune sauvegarde). Si le génome correspond, elle rejoue le calcul
  comme avant.
- **Figé avant le tir** : le caractère et le génome sont lus *avant*
  `tama_power_fire()` et transportés dans la commande. Le terroriste meurt en
  explosant : sa fiche disparaît de la collection, et une lecture après le tir
  renvoyait « caractère 0 » — le message partait sans pouvoir identifiable.
- **Pas de compte à rebours miroir** : la carte miroir n'affiche pas de temps
  restant. Les deux montres n'ont pas la même horloge (aucune ne se synchronise)
  et il n'y a aucun effet local à suivre : un chiffre serait faux.

### La sauvegarde versionnée

Trois clés NVS dans le namespace `tama` :

| Clé | Contenu |
|---|---|
| `main` | état courant : en-tête `TMSV` + version 16 bits + longueur + CRC32 |
| `bak` | copie de l'état précédent, écrite avant chaque sauvegarde |
| `devid` | identifiant stable de la montre, dérivé de la MAC WiFi au premier boot |

Ce que contient l'état, donc ce qui **survit à une extinction** (power-off,
batterie vide) : le compagnon (nom, génome, faim, joie), les couples et leur
état (marié / divorcé / connu), **la collection de bébés et la grossesse en
cours** (depuis la v3), les compteurs et le journal, et depuis la v2 **le
dernier partenaire choisi** (son identifiant et son nom). Ce qui ne survit pas,
par nature : la **liste des montres trouvées**, qui est une découverte BLE —
l'application relance donc un scan toute seule à l'ouverture (15 s), et
réaffiche le partenaire retenu en attendant.

Taille d'un bébé dans le blob : **45 octets plus son nom** (~50 octets en
pratique), soit ~500 octets pour dix bébés. `TAMA_CODEC_MAX` (2048 o) laisse de
la marge pour la collection complète et les champs à venir.

- La sérialisation est **explicite** (champ par champ), jamais un `memcpy` de
  la structure : ajouter un champ en v2 ne fera pas relire de travers une
  sauvegarde v1.
- `tama_codec_unpack()` refuse une version future (`-2`) au lieu de deviner.
- À la lecture : `main`, puis `bak`, puis état neuf. Le numéro `save_seq`
  s'incrémente à chaque écriture et s'affiche sur la page réseau.
- **v1 → v2** : la v2 ajoute `last_peer` et son nom **en fin de charge**. Une
  sauvegarde v1 s'arrête avant, se relit sans le champ, et le partenaire retenu
  repart simplement à zéro ; tout le reste est conservé.
- **v2 → v3** : la v3 remplace le bébé unique par `baby_count` + la liste, et
  ajoute la grossesse **après** `last_peer`. Une sauvegarde v1/v2 se relit : son
  bébé unique entre dans la collection (avec une teinte tirée de son génome),
  et il n'y a simplement pas de grossesse. Vérifié par les tests
  (`relecture d'une sauvegarde v2`) et sur la montre au premier démarrage en v3.
- **v3 → v4** : la v4 ajoute un octet `shape` après `color`, pour chaque bébé
  (collection et grossesse). Une sauvegarde v3 se relit : les teintes sont
  conservées et les silhouettes sont attribuées à la lecture, une par bébé,
  avec la même règle qu'à la naissance. Vérifié par `relecture d'une sauvegarde
  v3` sur la montre.
- **v4 → v5** : la v5 ajoute, pour chaque bébé (collection et grossesse),
  `perso`, `hp` et `used` après `shape`, puis, tout à la fin, l'**effet en
  cours** (nature, auteur, fin, prochain coup) et la mémoire des pouvoirs reçus
  par le BLE. Une sauvegarde v4 se relit : le caractère est tiré du génome
  (même règle qu'à la naissance), les points de vie sont rendus pleins et les
  pouvoirs sont disponibles. Vérifié par `relecture d'une sauvegarde v4`, et sur
  la montre : une collection v4 de deux bébés (Pépin, Grain) est passée en v5
  avec ses silhouettes, ses teintes et deux caractères (`aura`, `terroriste`).
- **Sens unique** : une fois qu'une montre a écrit en v5, un retour au firmware
  antérieur refuserait le blob (`-2`) et repartirait d'un état neuf. Pour
  redescendre, effacer la mémoire d'abord.

Mesuré le 27/11 sur montre 1 : choix d'un partenaire → `sauvegarde seq 2` ;
après reset, `etat v2 charge (main), seq 2` puis
`memoire : 0 couple(s), partenaire retenu 191F4E80 «Sushi»` — le choix a
traversé l'extinction, sans mariage. Et le 2/12 : une sauvegarde v2 relue par le
firmware v3 (`etat v3 charge (main), seq 2, pet 0258CE0B`), puis réécrite en v3.

---

## 3 bis. La dalle : deux réglages indispensables

La montre a une dalle QSPI dont le pilote alloue un tampon de rebond pour
chaque transaction. Avec les réglages d'origine et le Bluetooth activé, la RAM
interne n'était plus suffisante : `spi_device_queue_trans()` renvoyait
`ESP_ERR_NO_MEM` (0x101), le pilote abandonnait la bande et l'écran restait
strié. Mesuré : jusqu'à 216 erreurs en 48 s.

Deux corrections, à appliquer à tout projet qui active BLE + écran :

1. **`managed_components/waveshare__esp32_s3_touch_amoled_2_06/esp32_s3_touch_amoled_2_06.c`**
   — remplacer
   `.max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * BSP_LCD_BITS_PER_PIXEL / 8,`
   par `.max_transfer_sz = 8 * 1024,`.
   Les transferts sont découpés en 8 Ko : le tampon de rebond tient en RAM
   interne, au lieu de 32 Ko par transaction.
2. **`sdkconfig`** — `CONFIG_BSP_DISPLAY_LVGL_BUF_HEIGHT=50` (au lieu de 100).
   Les tampons LVGL passent de 164 Ko à 82 Ko et laissent à NimBLE la place
   dont il a besoin (`BLE_INIT: Malloc failed` sinon).

Après ces deux réglages : **0 erreur SPI** sur 42 s avec l'animation à 60 ms,
et `TAMA/BLE: advertising` sans échec d'allocation.

Le GIF a aussi été remplacé par des images RGB565 (voir plus bas) : le
décodeur GIF de LVGL ajoutait assez de charge pour que la file QSPI déborde
même après les deux correctifs.

---

## 4. Tests

Le cœur est du **C pur**, sans ESP-IDF : il se compile et s'exécute sur
l'ordinateur, et il s'exécute aussi **sur la montre** quand aucun compilateur
hôte n'est installé (c'est le cas de la machine de développement aujourd'hui).
Le fichier de tests est le même : `test/test_core.c`.

### Sur la montre (toujours possible)

```powershell
idf.py -DTAMA_CORETEST=ON build
idf.py -p COM5 flash monitor
```

Les tests tournent au démarrage, dans leur propre tâche (12 Ko de pile), et
impriment leur résultat avant tout le reste :

```
[ ok ] defaut et pet
[ ok ] mariage, divorce, troisieme
[ ok ] bebe partage et codec
[ ok ] relecture d'une sauvegarde v2
[ ok ] relecture d'une sauvegarde v3
[ ok ] relecture d'une sauvegarde v4
[ ok ] personnalites et pouvoirs
[ ok ] grossesse, portee et divorce
[ ok ] memoire du partenaire
[ ok ] garde et vol
[ ok ] determinisme du combat
[ ok ] messages
[ ok ] journal circulaire
1576 verifications, 0 test(s) en echec
```

Ne pas oublier de recompiler ensuite avec `-DTAMA_CORETEST=OFF` (la valeur reste
dans le cache de CMake d'un `build/` à l'autre).

### Sur l'ordinateur (si un compilateur hôte est présent)

```powershell
$gcc='<chemin>\gcc.exe'
$d='components\tamagoshi'
& $gcc -std=c11 -Wall -Wextra -O2 -I "$d\include" `
    "$d\tama_core.c" "$d\tama_msg.c" "$d\tama_codec.c" `
    "$d\test\test_core.c" -o "$d\test\test_core.exe"
& "$d\test\test_core.exe"
```

Les tests couvrent : état par défaut, mariage → divorce → troisième montre,
bébé partagé, sérialisation et corruption, **relecture d'une sauvegarde v2**,
**relecture d'une sauvegarde v3** (teintes conservées, silhouettes attribuées),
**relecture d'une sauvegarde v4** (caractère tiré du génome, PV rendus pleins),
**personnalités et pouvoirs** (tirage stable et complet des cinq caractères,
piranha qui tue un bébé toutes les dix minutes puis s'arrête au bout d'une
demi-heure, aura qui annule l'attaque sans la consommer, terroriste qui retire
80 % et meurt — protégé ou non —, solaire qui rend les PV, neutre consommé sans
effet, divorce qui efface l'effet, aller-retour du caractère et des PV en
sauvegarde), **grossesse d'une heure et collection** (échéance, horloge qui
recule, teintes et silhouettes toutes différentes, forme conservée quand un bébé
change de garde, divorce qui efface tout), garde et vol, déterminisme du combat
dans les deux sens, aller-retour des messages, journal circulaire.

Ce qui **n'est pas** testable sans les montres : la pile BLE réelle, la portée,
la consommation, le rendu du GIF sur la dalle AMOLED, et le tactile. Les écrans
se vérifient par capture série (`tools/snap.py`) avec le banc `XZ_BABYSNAP` +
`-DTAMA_DEMO_BABY=ON` (voir `main/CMakeLists.txt`).

---

## 5. Limites connues / à vérifier à la première mise sous tension

**Déjà vérifié sur la montre (COM5, 2026-11-15)** : compilation, flash,
démarrage, sauvegarde NVS, ouverture de l'app, animation 60 ms, init NimBLE et
advertising `TP-9B5A`. Zéro erreur SPI sur 42 s après les deux correctifs de
dalle. Ce qui reste à voir : le tactile, la page réseau, et surtout le
dialogue entre **deux** montres (une seule était branchée).

1. **Pas d'appairage cryptographique.** N'importe qui connaissant le service
   peut écrire une trame. Pour un jouet entre amis c'est acceptable ; pour
   aller plus loin, activer le bonding NimBLE + un secret de couple.
2. **Une seule montre à la fois** par action (pas de file d'attente).
3. **Dix bébés par couple, pas plus** (`TAMA_BABY_SLOTS`) : une naissance prend
   une place, et il faut une heure par bébé. La page le dit quand c'est plein.
4. **Le GIF est aplati sur le fond du thème** (#120A1E). Un GIF à fond blanc
   affichera un carré blanc ; le fournir avec transparence ou fond sombre.
5. **La page réseau bloque le dessin pendant le scan** (~2 s), comme l'app
   Paramètres existante.
6. **La pile BLE n'est pas arrêtée** quand l'app se ferme (elle est seulement
   coupée radio) : la première ouverture l'initialise, les suivantes la
   réutilisent. ~50 Ko de RAM interne restent réservés.
7. **À mesurer sur la montre** : la RAM interne libre avec WiFi + NimBLE + LVGL.
   Si c'est trop juste, réduire `CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE` ou
   désactiver le scan passif.

---

## 6. Journal des versions

| Version | Date | Contenu |
|---|---|---|
| 0.19 | 2026-12-05 | **cache-cache** : un jeu de proximité entre les deux montres, ouvert par une nouvelle tuile (les deux yeux qui dépassent d'un mur). La montre qui cherche **écoute les annonces BLE** et lit leur RSSI (`tama_ble_live_rssi()`), le convertit en distance (log-distance, −52 dBm à 1 m, n = 2,2), le lisse (72/28) et l'affiche : distance, état (`glacial` → `brulant`), barre logarithmique, diagnostic RSSI. Un **bip** de 6 ms à 1,4 kHz accélère de 1,6 s à 90 ms quand on approche ; **TROUVE !** à 1 m tenu 1,2 s. Trois bugs audio corrigés (onde carrée stridente, DMA qui rejoue le dernier tampon, codec coupé en plein flux). Le scan reste ouvert pendant la page, aucun message, aucune sauvegarde, le couple ne change pas. Accueil réorganisé en **trois tuiles en haut** (cache-cache, partenaire, marier) |
| 0.18 | 2026-12-04 | **les pouvoirs traversent vraiment le BLE, dans les deux sens** : chaque vignette **respire en boucle** (échelle 1,00 ↔ 1,04, décalée d'une vignette à l'autre) et, pendant une action, l'aura fait battre un halo autour de chaque bébé, la piranha fait trembler sa victime (contour clignotant pour l'auteure), les pouvoirs instantanés font passer une onde sur la collection. La carte d'action ne s'arrête plus : anneaux, mâchoire, explosion, soleil et « z » tournent **tant qu'elle est ouverte**, avec un **compte à rebours vivant** pour l'aura et la piranha. Côté protocole, trois corrections trouvées à l'essai sur deux montres : le récepteur rejouait `tama_power_fire()` avec l'identifiant d'un bébé qu'il n'avait pas (il acquittait sans rien montrer) ; **deux montres portaient le même identifiant pour deux bébés différents**, si bien qu'une aura lancée s'appliquait en terroriste chez l'autre ; et le terroriste, qui meurt en explosant, voyait sa fiche disparaître avant l'envoi, d'où un message sans caractère. Désormais le message transporte le **génome** et le **caractère figé avant le tir** ; si le génome ne correspond pas, la montre affiche une **carte miroir** (même animation, nom du compagnon, rien appliqué, aucune sauvegarde). Acquittement corrigé (lien refermé comme pour le mariage, sinon l'`ACK` n'arrive jamais) et balayage de 4 s quand le pair sort du cache. Vérifié sur les deux montres : `pouvoir recu … applique` + `ACK` (bébé partagé), et `pouvoir de l'autre montre : terroriste chez Sushi … pas a nous` / `aura chez Maki` (carte miroir, état intact) |
| 0.17 | 2026-12-04 | **les bébés ont un caractère** : piranha, neutre, terroriste, solaire ou aura, tiré du génome à la conception et révélé à la naissance, activé en touchant la vignette. Chaque bébé a **30 points de vie** (barre sur la vignette, fiche détaillée au doigt) et **un pouvoir qui ne part qu'une fois** : la piranha retire 3 PV par minute pendant une demi-heure, le terroriste explose (−80 % à tous, et meurt), le solaire rend tous les PV, l'aura protège la collection trente minutes, le neutre ne fait rien. Piranha et terroriste **redemandent confirmation**. Les dégâts se calculent sur l'**heure de déclenchement**, donc la montre qui reçoit le `POWER` par le BLE rejoue exactement la même chose ; un acharnement **continue montre éteinte** et se rattrape au rallumage. Cinq **petites animations dessinées** (mâchoire, « z », explosion, soleil, anneaux) remplacent toute image : zéro octet de flash. Sauvegarde **v5** (`perso`, `hp`, `used` par bébé + l'effet en cours, migration v4 automatique), tests du cœur à **1 576 vérifications** avec la relecture d'une sauvegarde v4 |
| 0.16 | 2026-12-02 | **dix silhouettes** : chaque bébé a désormais **sa forme** en plus de sa teinte — rond, œuf, carré, triangle, étoile, cœur, hexagone, goutte, fleur, losange — tirée du génome et jamais deux fois la même dans une portée, si bien qu'une collection pleine montre les dix formes et les dix couleurs. Les silhouettes sont **dessinées** (polygones remplis en éventail de triangles, visage posé dans une boîte propre à chaque forme : sinon les yeux débordent du triangle ou de la goutte) ; **la carte « Naissance ! » montre le bébé en grand** (150 px) au lieu de l'animation du compagnon teintée ; sauvegarde **v4** (`shape` après `color`, migration v3 automatique qui attribue les silhouettes à la lecture), tests du cœur à **1 483 vérifications** avec la relecture d'une sauvegarde v3 |
| 0.15 | 2026-12-02 | **le compte à rebours des deux côtés** : la montre qui reçoit la demande de bébé prévenait son écran *après* avoir répondu (l'envoi peut reprendre trois fois) et la carte de grossesse n'était pas reconstruite si l'on était sur la page « Bebes » — d'où une grossesse en mémoire mais rien à l'écran. Ordre corrigé (état → écran → réponse), page qui se répare toute seule, compte à rebours journalisé une fois par minute. Demande de bébé **idempotente** (nonce de réponse tiré de la demande, renvoi à 9 s, confirmation au lieu d'un refus) ; **bouton retour** des pages « Bebes » et « Réseau » déplacé à 22 px du bord avec une cible de 62 × 62 (il ne répondait pas, collé au bord de la dalle) ; refus de grossesse enfin journalisés avec leur raison |
| 0.14 | 2026-12-02 | **les bébés deviennent une portée** : la tuile « Bebes » ouvre une **collection de dix bébés**, chacun avec **sa couleur** (douze teintes, jamais deux fois la même dans une portée) et son visage dessiné (aucun octet de flash par bébé) ; « Faire un bebe » ouvre une **grossesse d'une heure** — l'œuf porte la couleur du bébé à venir, un compte à rebours et une barre l'accompagnent — puis le bébé naît tout seul, même montre éteinte (échéance absolue), avec la carte « Naissance ! » qui joue l'animation du compagnon teintée ; sauvegarde **v3** (le bébé unique devient une liste, migration v1/v2 automatique, un bébé coûte 42 octets plus son nom) ; **le divorce efface les bébés et la grossesse** ; tests du cœur exécutés **sur la montre** (`-DTAMA_CORETEST=ON`, 1 437 vérifications) faute de compilateur hôte, plus un test de relecture d'une sauvegarde v2 |
| 0.12 | 2026-11-28 | **Marier et Battre deviennent des scènes** comme Divorcer : animation propre à chaque montre (`marry_asset.c`, `fight_asset.c`, champs « Animation de mariage / de combat » dans le panneau), une seule surcouche pour les trois actions ; **le combat n'est plus automatique** — l'autre montre reçoit le défi et doit l'accepter, comme pour le mariage ; verdict « GAGNE / PERDU / ÉGALITÉ » et PV restants ; statut « Marié avec … · N combats » ; partition de l'application portée à 14 Mo pour les trois scènes. **Celui qui demande a toujours « Fermer »** (accepté, refusé, ou sans réponse) ; la réponse est livrée même si la notification échoue (le lien est renoué en client et le message écrit), la demande est renvoyée une fois à l'identique au bout de 9 s, et une montre déjà mariée confirme au lieu de refuser — les deux montres finissent d'accord. Garde de fraîcheur étendue au **code** : un binaire plus vieux que `tamagoshi_app.cpp` est marqué dépassé |
| 0.11 | 2026-11-28 | **Divorcer devient une scène** : animation propre à chaque montre (`divorce_asset.c`, champ « Animation de divorce » dans le panneau), puis effacement de la mémoire du couple des deux côtés et retour à « célibataire » ; bouton « Fermer » comme sur « Chercher » ; le divorce n'exige plus d'être marié |
| 0.10 | 2026-11-27 | **persistance du partenaire** : le choix est écrit tout de suite en NVS (schéma v2, `last_peer` + nom, migration v1 automatique) et repris au démarrage ; la recherche BLE part toute seule à l'ouverture (15 s) ; l'état est aussi écrit en `pause()` ; nouvelle vérification hôte « mémoire du partenaire » (1 279 contrôles) |
| 0.9 | 2026-11-27 | le libellé du partenaire suit son annonce : « Marié avec … » / « Divorcé de … » affichent le nom actuellement annoncé par l'autre montre (la mémoire garde l'identifiant et le dernier nom entendu) — renommer une montre met l'étiquette à jour à la recherche suivante |
| 0.8 | 2026-11-27 | advertising = nom du compagnon (11 octets, UTF-8 respecté) au lieu de `TP-XXXX` : la découverte BLE de l'autre montre affiche « Maki » / « Sushi » ; noms par défaut Maki (montre 1) et Sushi (montre 2) dans les fiches |
| 0.7 | 2026-11-27 | garde-fou de fraîcheur : `dist\<montre>\build.json` (empreintes GIF, icône, nom, binaire) ; le flash refuse un binaire dépassé, le panneau grise « Flasher » et nomme la raison ; `Get-FileHash` remplacé par SHA-256 .NET (absent du PowerShell du plugin) |
| 0.6 | 2026-11-15 | studio (panneau web `studio\studio.py`, lancé par `2pets-studio.cmd` ou la touche `S` de l'atelier) : deux écrans 410 × 502 à l'échelle 1:1 dessinés avec le vrai GIF et la vraie icône, nom du compagnon, dépôt de fichiers, compilation et flash depuis le panneau |
| 0.5 | 2026-11-15 | icône réseau retirée de l'accueil ; bouton « Fermer » de la recherche réparé (remontée de la chaîne des parents) ; variantes montre1/montre2 et atelier `plugin\tamagoshi.ps1` (GIF, icône, nom, build, flash, NVS) |
| 0.4 | 2026-11-15 | icônes transformées en tuiles 78 × 66 (pictogramme + légende) ; le dessin décoratif ne capte plus l'appui ; événement lu sur la cible courante ; journal d'appui |
| 0.3 | 2026-11-15 | lanceur réduit à une page (le compagnon seul), barre d'état orange supprimée, icônes de la page Maki enfin actives, mise en page sur 502 px |
| 0.2 | 2026-11-15 | correctif dalle (transferts 8 Ko, buffers 50 lignes), animation en images RGB565, glyphes bebe/divorce retravailles |
| 0.1 | 2026-11-15 | première version : 3 pages, 6 actions, BLE NimBLE, sauvegarde versionnée, tests hôte |
