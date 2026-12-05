# 03 · La technique

> Tout ce qui est décrit ici est dans le code publié dans [`code/`](../code/README.md).
> Les mesures datent du prototype (décembre 2026) et sont reproductibles.

---

## 1. La plateforme

| Élément | Valeur |
|---|---|
| Carte | **Waveshare ESP32-S3-Touch-AMOLED-2.06** |
| Microcontrôleur | ESP32-S3, double cœur, **8 Mo de PSRAM**, **32 Mo de flash** |
| Écran | AMOLED **410 × 502**, piloté en QSPI, tactile capacitif |
| Sans fil | Bluetooth 5 LE (NimBLE), WiFi disponible mais non utilisé par le jeu |
| Alimentation | USB-C, batterie (autonomie non mesurée) |
| Framework | **ESP-IDF 5.5.1** |
| Interface | **LVGL 9.3** + esp-brookesia 0.5.0 |
| Compilation | `-Og` sur `main` (jamais `-O2` : voir § 10) |

Le choix de l'ESP32-S3 s'explique par trois besoins : assez de RAM pour un
écran 410 × 502 et une pile Bluetooth simultanément, assez de flash pour les
animations, et un écosystème qui permet de maîtriser la consommation.

---

## 2. Le découpage mémoire

`partitions.csv` :

| Partition | Offset | Taille | Rôle |
|---|---|---|---|
| `nvs` | `0x3B000` | `0xD2000` (840 Ko) | état du jeu, identité, WiFi |
| `factory` | `0x200000` | `0xE00000` (**14 Mo**) | l'application et ses animations |
| `storage` | `0x1000000` | `0x600000` (6 Mo) | ressources SPIFFS |

L'application est passée à 14 Mo quand les trois scènes (mariage, combat,
divorce) ont été ajoutées : chaque scène coûte 190 × 190 × 2 octets × 24 images
au maximum, soit **72 Ko par image**, et un firmware avec sept applications de
base plus le compagnon dépasse vite 6 Mo.

Mesure du binaire : **6 613 392 octets**, soit **~55 % de marge** sur la
partition.

### Pourquoi des images RGB565 et pas des GIF

Le décodeur GIF de LVGL coûtait assez de CPU pour saturer la file du pilote
QSPI de la dalle (bandes striées à l'écran). Les GIF sont donc convertis en
**images brutes RGB565** à la compilation (`pet_gif.py`), et un simple blit
suffit à l'affichage. Le GIF reste la source d'entrée ; il n'est plus embarqué
tel quel.

Une frame de 190 × 190 en RGB565 pèse **72 200 octets**. Seize frames = 1,1 Mo.
C'est le poste de dépense principal du firmware, et la raison pour laquelle les
bébés sont **dessinés** et non imageés.

---

## 3. Les tâches

| Tâche | Priorité | Pile | Rôle |
|---|---|---|---|
| LVGL | 4 | — | dessine, reçoit le doigt, ne fait **jamais** de Bluetooth bloquant |
| `tama` (travail) | 3 | 10 Ko | file de commandes, file de messages, protocole, envois BLE |
| NimBLE host | — | **8 Ko** | callbacks GAP/GATT ; empile dans des files, ne touche pas à LVGL |
| tests du cœur | — | 12 Ko | au démarrage, uniquement avec `-DTAMA_CORETEST=ON` |
| `tama_bip` | 4 | 6 Ko | le bip du cache-cache, créé à l'ouverture de la page, arrêté en la quittant |

Trois règles :

1. **Aucun appel LVGL depuis une autre tâche.** Un timer de 100 ms vide la file
   d'événements d'interface (toasts, partenaires, confirmations, résultats).
2. **La tâche LVGL ne bloque jamais.** Les envois BLE partent de la tâche de
   travail, qui peut attendre un accusé sans figer l'écran.
3. **L'ordre des effets est explicite** : état → écran → réponse. C'est une
   correction de bug, pas un détail (voir [bugs](05-bugs.md), n° 6).

```mermaid
flowchart TB
    subgraph UI["Tâche LVGL (priorité 4)"]
        A["dessin + tactile"]
        Q1["file d'événements UI<br/>timer 100 ms"]
        A --> Q1
    end
    subgraph W["Tâche tama (priorité 3, 10 Ko)"]
        B["file de commandes"]
        C["protocole / état"]
        D["envois BLE + réessais"]
        B --> C --> D
    end
    subgraph BLE["NimBLE host (8 Ko)"]
        E["GAP / GATT"]
        F["file de messages"]
        E --> F
    end
    Q1 --> B
    F --> B
    D --> E
    C <--> NVS[("NVS")]
```

---

## 4. Le Bluetooth

### Le service

| Élément | UUID |
|---|---|
| Service | `7a1e0001-3c4d-4e5f-8a9b-0c1d2e3f4a5b` |
| RX (écriture) | `7a1e0002-…` |
| TX (notification) | `7a1e0003-…` |

- La montre **advertise en permanence** quand l'application tourne.
- Elle **scanne à la demande** : 15 s pour la recherche, et **en continu**
  uniquement pendant le cache-cache — le scan *est* le jeu. C'est ce qui a
  corrigé la **recherche qui ne s'arrêtait jamais**.
- Pour parler, elle se connecte en **central**, demande un **MTU de 247**,
  découvre le service, s'abonne à TX, puis écrit RX.
- **Deux liens simultanés** au maximum.
- Une seule écriture de 72 octets par message : pas de fragmentation.

### L'advertising

31 octets, répartis ainsi :

```
[ flags 3 ][ nom 2 + n ][ constructeur 2 + 13 ]
             n ≤ 11
```

Le bloc constructeur de 13 octets :

| Offset | Contenu |
|---|---|
| 0–1 | `0xFF 0xFF` (identifiant de société réservé au prototype) |
| 2–3 | `'T' 'P'` |
| 4 | version du protocole |
| 5–8 | identifiant 32 bits de la montre |
| 9–12 | empreinte réseau FNV-1a du SSID (0 = aucun réseau) |

Le nom annoncé est celui du **compagnon**, pas le nom technique `TP-XXXX` :
c'est lui que l'autre montre affiche. Onze octets maximum, et la coupure
respecte l'UTF-8 (on ne coupe jamais un caractère en deux).

### La réponse : pourquoi elle ne passe pas par une notification

Une montre qui a ouvert la connexion est **client**. Elle peut écrire dans RX,
mais elle ne peut pas être notifiée sur un abonnement qu'elle n'a pas ouvert.
Quand l'autre montre veut répondre, elle n'a donc aucun lien exploitable.

La solution est un **retournement de lien** :

1. la demande est écrite, l'accusé ATT est attendu (2,5 s maximum) ;
2. le lien est **fermé** ;
3. l'autre montre, au moment de répondre, ouvre une **connexion neuve** et
   écrit sa réponse dans RX ;
4. le demandeur attend 9 s ; sans réponse, il renvoie **la même demande**, avec
   le même numéro de séquence ;
5. la montre qui a déjà traité cette séquence **rejoue sa réponse** sans
   redemander à l'utilisateur, et sans recompter un combat.

C'est ce qui rend le protocole **idempotent** là où ça compte.

### Le déterminisme

Deux montres doivent trouver **le même vainqueur** et **le même bébé**. Elles
partagent une graine calculée des deux nonces et des deux identifiants, puis
**ordonnent les deux compagnons par identifiant** avant de simuler :

```c
seed = fnv1a(nonce_a, nonce_b, id_a, id_b);
// les deux côtés trient (self, peer) par id croissant
int result = tama_fight_sim(&first, &second, seed, ...);
// puis on remet le résultat dans le sens « moi / l'autre »
```

Sans ce tri, chaque montre simulerait « A frappe avant B » et obtiendrait un
résultat différent. Le test `determinisme du combat` vérifie les 300 premières
graines **dans les deux sens**. Le même principe s'applique aux bébés
(`tama_baby_make_sym`).

---

## 4 bis. Le cache-cache

Le jeu n'ajoute **aucun message** et **aucune sauvegarde**. Il lit la force des
annonces BLE de l'autre montre.

### La mesure

`tama_ble_live_rssi(&id, &rssi, &age)` rend la **dernière annonce entendue**
(identifiant, RSSI, âge). Au-delà de **3 s** sans annonce, la fonction répond
`false` : l'autre montre est sortie de portée ou éteinte, et la page affiche
`signal perdu` plutôt qu'une valeur périmée.

| Constante | Valeur | Rôle |
|---|---|---|
| `k_rssi_1m` | −52 dBm | signal attendu à un mètre |
| `k_path_n` | 2,2 | atténuation en intérieur |
| `k_found_m` | 1,0 m | seuil de victoire, tenu 1,2 s |
| lissage | 0,72 / 0,28 | ancienne / nouvelle mesure |
| barre | log(0,3 → 15,5 m) | rend la zone « chaud » sensible |

La distance est `10 ^ ((k_rssi_1m − RSSI) / (10 × n))`, bornée à **0,15–60 m**.
Le RSSI brut saute de 10 dBm sans qu'on bouge : le lissage est là pour ça. La
barre, elle, est **volontairement logarithmique** — c'est un jeu, pas un
télémètre.

### Le bip

Une tâche `tama_bip` ouvre le codec à **24 kHz**, écrit un « tic » de **6 ms à
1,4 kHz** (sinusoïde avec fondus de 2 ms) puis du **silence écrit** jusqu'à la
période suivante. La période va de **90 ms** (≤ 1 m) à **1,6 s** (loin).

Trois précautions, toutes apprises à l'essai :

- une **sinusoïde** à 1,4 kHz, pas une onde carrée à 3 kHz : la première
  traversait la pièce et agressait ;
- **ne jamais laisser le flux I2S se vider** : la DMA rejoue le dernier tampon
  et le bip devient un sifflement continu ;
- **silence puis mute avant de fermer** le codec : couper en plein flux laissait
  un sifflement strident en revenant à l'écran précédent.

Sans haut-parleur, la tâche s'arrête et le jeu continue, muet.

### Ce que ça coûte

Le scan reste ouvert tant que la page est affichée (fenêtre infinie, filtrage
des doublons désactivé). C'est nécessaire pour avoir un RSSI frais ; c'est aussi
la seule partie du firmware qui scanne en continu, donc le premier poste à
mesurer pour l'autonomie.

---

## 5. Le protocole

### La trame

72 octets fixes, petit-boutiste, CRC16-CCITT sur les 70 premiers octets.

| Offset | Taille | Champ | Rôle |
|---|---|---|---|
| 0 | 1 | `'T'` | magie |
| 1 | 1 | `'P'` | magie |
| 2 | 1 | version | 1 |
| 3 | 1 | type | 1 à 14 |
| 4 | 1 | accept | 0/1 |
| 5 | 1 | flags | drapeaux ; le caractère pour `POWER` |
| 6 | 4 | `src` | identifiant de la montre émettrice |
| 10 | 4 | `seq` | numéro de demande (idempotence) |
| 14 | 4 | `net_hash` | empreinte réseau |
| 18 | 4 | `pet_id` | compagnon |
| 22 | 4 | `partner_id` | montre concernée |
| 26 | 4 | `baby_id` | bébé (auteur, pour `POWER`) |
| 30 | 4 | `baby_owner` | gardien du bébé |
| 34 | 4 | `nonce` | graine de combat ; heure du pouvoir pour `POWER` |
| 38 | 8 | `genome` | huit gènes |
| 46 | 2 | `hp` | points de vie |
| 48 | 2 | `atk` | attaque |
| 50 | 2 | `def` | défense |
| 52 | 2 | `spd` | vitesse |
| 54 | 1 | `generation` | génération |
| 55 | 1 | `stage` | œuf / bébé / adulte |
| 56 | 1 | `hunger` | faim (0–100) |
| 57 | 1 | `joy` | joie (0–100) |
| 58 | 12 | `name` | nom, UTF-8, terminé par zéro |
| 70 | 2 | `crc16` | contrôle |

### Les types

| # | Type | Sens | Contenu utile |
|---|---|---|---|
| 1 | `HELLO` | découverte | identité, nom, réseau |
| 2 | `MARRY_REQ` | demande | identité, nom |
| 3 | `MARRY_ACK` | réponse | `accept` |
| 4 | `FIGHT_REQ` | défi | nonce, caractéristiques |
| 5 | `FIGHT_ACK` | réponse | `accept`, nonce, caractéristiques |
| 6 | `DIVORCE` | annonce | — |
| 7 | `DIVORCE_ACK` | acquittement | — |
| 8 | `BABY_REQ` | demande | nonce, génome des parents |
| 9 | `BABY_ACK` | réponse | bébé (id, génome, nom, couleur, forme) |
| 10 | `STEAL` | vol | bébé, nouveau gardien |
| 11 | `STEAL_ACK` | confirmation | bébé complet |
| 12 | `STATE` | résumé | état du couple |
| 13 | `POWER` | pouvoir | bébé, heure de déclenchement, caractère |
| 14 | `POWER_ACK` | acquittement | le même `nonce`, le même bébé |

### Un pouvoir se rejoue, il ne se transmet pas

Un `POWER` ne contient **aucun dégât** : l'identifiant du bébé, son **génome**
(`genome[8]`), le **caractère** (`flags`) et l'heure du déclenchement (`nonce`).
Le destinataire compare le génome avant de toucher à sa collection :

- **même génome** : il appelle `tama_power_fire()` sur son propre bébé. Il utilise
  **sa** propre horloge, pas celle de l'émetteur : les deux montres ne se
  synchronisent jamais, et forcer l'heure d'en face donnerait des effets absurdes
  si elle retarde. L'écart de départ se compte en secondes ;
- **génome différent** (ce n'est pas le même bébé) ou **bébé épuisé** : il
  affiche la **carte miroir** — même animation, nom du compagnon d'en face, et
  **rien n'est appliqué** : aucun PV, aucun effet, aucune sauvegarde. Pas de
  compte à rebours non plus : sans effet local à suivre, un chiffre serait faux ;
- le `nonce` sert à l'**idempotence** (`power_seq` + `power_last`) et à
  l'acquittement, pas à recalculer les dégâts chez l'autre.

L'`ACK` exige de **refermer le lien** après l'envoi, comme pour le mariage :
sans cela, l'autre montre ne peut pas ouvrir le sien et l'acquittement n'arrive
jamais. Si le pair a quitté le cache, un **balayage de 4 s** précède le renvoi.

Trois garde-fous, côté calcul :

- **l'aura ne consume pas la piranha** : `tama_power_fire()` rend `-1` sans
  écrire `used`, donc elle pourra repartir ;
- **le terroriste meurt même protégé** : l'aura annule les dégâts, pas
  l'explosion ;
- **le rattrapage est borné** : 64 coups au maximum, et un effet dont
  l'échéance est à plus de deux durées dans le futur (horloge qui recule) est
  effacé.

Si l'autre montre est hors de portée, l'émetteur réessaie trois fois puis
l'inscrit dans son journal ; les collections divergent jusqu'au prochain
pouvoir. Le protocole ne rejoue pas l'histoire.

### Le décodage est défensif

- Taille minimale vérifiée avant lecture (`len < 72` → refus).
- Magie et version vérifiées avant tout accès aux champs.
- CRC recalculé et comparé ; une trame corrompue est **rejetée**, pas réparée.
- Le nom est terminé de force (`name[11] = '\0'`) : une trame ne peut pas
  déborder.

---

## 6. La persistance

### Les clés NVS

| Clé | Contenu | Écriture |
|---|---|---|
| `main` | état courant : `TMSV`, version 16 bits, longueur, CRC32, charge | à chaque changement |
| `bak` | état précédent, écrit **avant** `main` | à chaque sauvegarde |
| `devid` | identifiant stable, dérivé de la MAC WiFi au premier boot | une fois |

La lecture essaie `main`, puis `bak`, puis un état neuf. Le numéro `save_seq`
s'incrémente à chaque écriture.

### Le format

La sérialisation est **explicite, champ par champ** — jamais un `memcpy` de la
structure. C'est la règle qui permet les migrations :

```c
// extrait de tama_codec.c
put_u8 (&i, s->schema);
put_u32(&i, s->device_id);
put_str(&i, s->device_name, TAMA_NAME_LEN);
...
// v3 : la collection remplace le bébé unique
put_u8 (&i, s->baby_count);
for (int k = 0; k < s->baby_count; k++) { put_baby(&i, &s->babies[k]); }
// v3 : la grossesse est ajoutée APRÈS les champs v2
```

### Les versions

| Version | Apport | Relecture d'une version antérieure |
|---|---|---|
| v1 | compagnon, couples, journal | — |
| v2 | `last_peer` + son nom, en fin de charge | une v1 s'arrête avant : le partenaire retenu repart à zéro, le reste est conservé |
| v3 | `baby_count` + liste + grossesse | le bébé unique entre dans la collection, avec une teinte tirée de son génome |
| v4 | un octet `shape` par bébé | la silhouette est attribuée à la lecture, une par bébé, teinte conservée |
| v5 | `perso`, `hp`, `used` par bébé + l'effet en cours | le caractère est tiré du génome, les PV sont rendus pleins, le pouvoir est disponible |

**Sens unique** : une fois qu'une montre a écrit en v5, un firmware antérieur
refuserait le blob (`-2`) et repartirait d'un état neuf. Pour redescendre, il
faut effacer la mémoire.

### Les mesures

| Élément | Taille |
|---|---|
| un bébé | 45 octets + son nom (~50 octets) |
| dix bébés | ~500 octets ajoutés au blob |
| tampon alloué (`TAMA_CODEC_MAX`) | 2 048 octets |

Le calcul se lit dans `w_baby()` : quatre identifiants 32 bits, huit gènes, la
génération, la date de naissance, le nom, la présence, la teinte, la silhouette,
le caractère, les points de vie et le pouvoir usé. Dix bébés tiennent largement
dans le tampon, avec de la marge pour les champs futurs.

### Ce qui survit, et ce qui ne survit pas

| Donnée | Survit à l'extinction ? |
|---|---|
| compagnon (nom, génome, faim, joie) | oui |
| couples, mariages, divorces, journal | oui |
| dernier partenaire choisi | oui (v2) |
| collection de bébés | oui (v3) |
| grossesse en cours | oui (v3), avec échéance absolue |
| caractère, points de vie, pouvoir usé | oui (v5) |
| effet en cours (piranha, aura) | oui (v5) : il continue montre éteinte et se rattrape au rallumage |
| **liste des montres trouvées** | **non** — c'est une découverte Bluetooth, la recherche repart à l'ouverture |

---

## 7. Les tests

Le cœur (`tama_core.c`, `tama_msg.c`, `tama_codec.c`) est du **C pur**, sans
ESP-IDF. Il se compile sur l'ordinateur — et, la machine de développement
n'ayant plus de compilateur hôte, **sur la montre** :

```powershell
idf.py -DTAMA_CORETEST=ON build
idf.py -p COM5 flash monitor
```

Résultat du dernier passage : **1 576 vérifications, 0 échec**.

| Test | Ce qu'il couvre |
|---|---|
| `defaut et pet` | état neuf, génome, nom, statistiques |
| `mariage, divorce, troisieme` | cycle complet, troisième montre, historique |
| `bebe partage et codec` | même bébé des deux côtés, aller-retour de sérialisation |
| `relecture d'une sauvegarde v2` | migration, champs manquants |
| `relecture d'une sauvegarde v3` | teintes conservées, silhouettes attribuées |
| `relecture d'une sauvegarde v4` | caractère tiré du génome, PV rendus pleins |
| `personnalites et pouvoirs` | tirage stable des cinq caractères, piranha (un bébé toutes les dix minutes, arrêt au bout de trente), aura qui annule sans consumer, terroriste qui tue 80 % et meurt, solaire qui rend les PV, neutre consommé sans effet, divorce qui efface l'effet |
| `grossesse, portee et divorce` | échéance, horloge qui recule, dix teintes distinctes, divorce qui efface tout |
| `memoire du partenaire` | choix persistant, relecture |
| `garde et vol` | un seul propriétaire, transfert |
| `determinisme du combat` | 300 graines, dans les deux sens |
| `messages` | encodage/décodage, CRC, trames corrompues |
| `journal circulaire` | seize événements, débordement |

Ce qui **n'est pas** testable sans les montres : la pile Bluetooth réelle, la
portée, la consommation, le rendu AMOLED et le tactile. Ces campagnes se font
par captures série ([fabrication](04-fabrication.md)).

---

## 8. Le rendu et le tactile

### La dalle

Deux réglages ont été indispensables pour que l'écran cesse de se déchirer :

1. **Transferts en 8 Ko** dans le pilote Waveshare
   (`max_transfer_sz = 8 * 1024` au lieu de la taille d'un écran entier) :
   le tampon de rebond tient en RAM interne.
2. **Tampons LVGL à 50 lignes** (`CONFIG_BSP_DISPLAY_LVGL_BUF_HEIGHT=50`) au
   lieu de 100 : 82 Ko au lieu de 164 Ko, ce qui laisse à NimBLE la place dont
   il a besoin.

Sans ces réglages : `spi_device_queue_trans()` renvoyait `ESP_ERR_NO_MEM`
(0x101), le pilote abandonnait la bande et l'écran restait strié — jusqu'à
**216 erreurs en 48 s** mesurées. Après correction : **0 erreur** sur la même
durée.

### Le tactile

- Les tuiles font **78 × 66** : le pictogramme et sa légende sont dans la même
  cible.
- Les dessins décoratifs sont **non cliquables** et laissent remonter
  l'événement (`LV_OBJ_FLAG_EVENT_BUBBLE`).
- Le bouton retour utilise une cible de **62 × 62** avec le rond dessiné à
  +9, +9 : à 22 px du bord, il est atteignable au pouce.
- L'événement est lu sur la **cible courante** (`lv_event_get_current_target`),
  pas sur l'objet d'origine : c'est ce qui évite les doublons et les appuis
  perdus.

---

## 9. La sécurité (état et limites)

**Aujourd'hui** : pas d'appairage cryptographique, pas de chiffrement, pas de
secret de couple. N'importe qui connaissant le service peut écrire une trame.
Pour un jouet entre amis, c'est acceptable ; pour un produit commercial, non.

**Ce qu'il faudra** :

1. un **appairage** (bonding NimBLE) à la première rencontre ;
2. un **secret de couple** dérivé de l'appairage, qui signe les trames ;
3. un **anti-rejeu** par séquence (déjà en place) et une fenêtre temporelle ;
4. éventuellement un mode « enfant » sans appairage, explicitement signalé.

Le protocole est prêt pour cela : la trame a des drapeaux libres et un champ
`seq` déjà utilisé pour l'idempotence. Ajouter un champ d'authentification
demande une version 2 du protocole, pas une refonte.

---

## 10. Les pièges de compilation

- **`-Og` obligatoire sur `main`.** Un `-O2` a provoqué un gel du système une
  seconde après l'ouverture de l'application Musique (plus aucun journal, ni
  plantage, ni watchdog). La marge se gagne en réduisant le travail, pas en
  optimisant.
- **La tâche NimBLE à 8 Ko.** À 4 Ko, la réception d'un mariage ou d'un combat
  faisait redémarrer la montre. Le décodage a aussi été déplacé du callback
  vers la tâche de travail.
- **`TAMA_CORETEST` reste dans le cache CMake.** Après un passage de tests, il
  faut recompiler avec `-DTAMA_CORETEST=OFF`, sinon le firmware embarque les
  tests.
- **La fraîcheur du binaire.** Chaque compilation écrit `dist/<montre>/build.json`
  (empreintes du GIF, de l'icône, du nom et du binaire) ; le flash refuse un
  binaire plus vieux que le code. C'est un garde-fou, pas une politesse.

---

## 11. Les limites techniques connues

| Limite | Détail | Contournement |
|---|---|---|
| autonomie | non mesurée | instrumenter avant le boîtier |
| sécurité | pas d'appairage | lien de couple avant commercialisation |
| portée | non mesurée | à caractériser en extérieur |
| dix bébés | `TAMA_BABY_SLOTS` | hypothèse produit, peut évoluer |
| police ASCII | pas d'accents | police étendue à prévoir |
| une montre à la fois | en développement | deux ports série suffisent en production |
| pile BLE non arrêtée | ~50 Ko de RAM réservés après fermeture | acceptable, à optimiser |
| page réseau | bloque le dessin ~2 s pendant un scan | hors jeu |

---

## 12. La carte du code

| Fichier | Lignes | Rôle |
|---|---|---|
| `tama_core.h` | 353 | le modèle métier, lisible d'un trait |
| `tama_core.c` | 1 019 | compagnons, couples, bébés, combats, journal |
| `tama_msg.c` | 176 | encodage/décodage de la trame, CRC16 |
| `tama_codec.c` | 468 | sauvegarde versionnée, migrations |
| `tama_store.c` | 202 | NVS, double copie, identité |
| `tama_ble.c` | 1 014 | advertising, scan, GATT client et serveur |
| `tamagoshi_app.cpp` | 4 973 | les pages, les dessins, la tâche de travail |
| `test/test_core.c` | 998 | les 1 576 vérifications |

Le fichier le plus gros est `tamagoshi_app.cpp` : c'est là que vivent le dessin
des silhouettes et des caractères, les surcouches, la mise en page et
l'orchestration. Il est commenté en français, section par section.
