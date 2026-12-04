# 04 · La fabrication

Comment on passe d'un GIF et d'un nom à une montre flashée. Trois entrées :
le **studio** (panneau web), l'**atelier** (menu texte) et les **commandes**
(`idf.py`, `esptool`). Les trois font exactement la même chose.

---

## 1. Le studio

```powershell
.\2pets-studio.cmd            # ou : python studio\studio.py
```

Ouvre `http://127.0.0.1:8099`. Trois colonnes :

```
+-------------+-----------------------------+------------------+
|  montres    |   lanceur      compagnon    |  nom, GIF, icône |
|  montre 1   |   (410x502)    (410x502)    |  port série      |
|  montre 2   |                             |  écrire / compiler / flasher |
+-------------+-----------------------------+------------------+
|  journal de la tâche en cours                                |
+--------------------------------------------------------------+
```

<img src="img/studio.png" alt="Le studio : deux montres, réglages, actions" width="100%">

### Ce que montre le studio

- les **deux fiches** (`plugin/variants/montre1.json` et `montre2.json`) : nom
  du compagnon, taille du binaire, date de compilation, port série ;
- les **aperçus** du lanceur et de la page du compagnon, à l'échelle 1:1,
  dessinés avec **le vrai GIF et la vraie icône** — les mêmes outils que la
  compilation, les mêmes positions que le firmware ;
- l'état de fraîcheur : si le binaire est plus vieux que le code ou que la
  fiche, « Flasher » est grisé et la raison est affichée.

### Les actions

| Bouton | Effet |
|---|---|
| **Écrire dans le firmware** | régénère `pet_asset.c` et l'icône, sans compiler |
| **Compiler** | écrit puis compile, et range le binaire dans `dist/<montre>/` |
| **Flasher** | envoie `dist/<montre>/` sur le port choisi, après confirmation nommée (`Flasher montre2 (Sushi) sur COM5 ?`) |
| **Effacer la mémoire** | NVS vierge : la montre repart avec un compagnon neuf |

Le studio **n'exécute rien lui-même** : il appelle `plugin/tamagoshi.ps1`. Les
deux entrées sont donc équivalentes, l'une à l'écran, l'autre en texte.

### Une seule montre branchée

Les deux montres ne peuvent pas être flashées en même temps. Chaque fiche garde
son port ; si ce port n'existe plus, « Flasher » et « Effacer la mémoire » sont
grisés et la raison s'affiche (`COM11 n'est pas branché`). On branche la montre
de la fiche, on clique **relire**, le port revient.

---

## 2. L'atelier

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
  9) Voir les variantes
  S) Ouvrir le studio
```

En mode automatique :

```powershell
.\plugin\tamagoshi.ps1 -Action build -Variant montre2
.\plugin\tamagoshi.ps1 -Action flash -Variant montre2 -Port COM6
```

### Les variantes

Le **code est le même** pour toutes les montres. Ce qui change d'une montre à
l'autre, ce sont les **ressources compilées** : le GIF, l'icône, éventuellement
le nom. Une variante est un fichier JSON :

```json
{
  "Name": "montre1",
  "Gif": "C:\\...\\maki.gif",
  "Icon": "C:\\...\\maki.png",
  "PetName": "Maki",
  "Port": "COM5",
  "DivorceGif": "C:\\...\\divorce.gif",
  "MarryGif": "C:\\...\\marry.gif",
  "FightGif": "C:\\...\\fight.gif"
}
```

Chaque compilation écrit aussi `dist/<variante>/build.json` : empreintes du GIF,
de l'icône, du nom et du binaire, date, variante. C'est ce qui permet au flash
de refuser un binaire dépassé.

> `tama_variant.h` est réécrit à chaque compilation : il porte l'étiquette de la
> variante et le nom imposé au compagnon. **Ne pas l'éditer à la main.**

---

## 3. Compiler à la main

```powershell
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\python_env\idf5.5_py3.11_env'
Set-Location C:\Espressif\frameworks\esp-idf-v5.5.1; . .\export.ps1
Set-Location C:\Herve\Download\esp32\2pets
idf.py build
idf.py -p COM5 flash
```

Pour ne flasher que l'application (sans bootloader ni partition) :

```powershell
& C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe -m esptool `
  --chip esp32s3 -p COM5 -b 460800 --before default_reset --after hard_reset `
  write_flash --flash_mode dio --flash_size 32MB --flash_freq 80m `
  0x200000 dist\montre1\montre.bin
```

### Effacer la mémoire

Deux régions, et c'est tout :

```powershell
python -m esptool --chip esp32s3 -p COM5 erase_region 0x9000 0x32000
python -m esptool --chip esp32s3 -p COM5 erase_region 0x3B000 0xD2000
```

La première efface la NVS du système (dont les identifiants WiFi), la seconde
la NVS du jeu. Le compagnon est régénéré **identique** à partir de l'adresse
MAC : effacer la mémoire ne change pas son identité, seulement son histoire.

---

## 4. Les tests du cœur, sur la montre

```powershell
idf.py -DTAMA_CORETEST=ON build
idf.py -p COM5 flash monitor
```

Les tests tournent au démarrage, dans leur propre tâche (12 Ko de pile), et
impriment leur résultat avant tout le reste :

```
[ ok ] defaut et pet
...
1576 verifications, 0 test(s) en echec
```

Puis **recompiler avec `-DTAMA_CORETEST=OFF`** : la valeur reste dans le cache
CMake d'un `build/` à l'autre.

Sur l'ordinateur, si un compilateur hôte est présent :

```powershell
$gcc='<chemin>\gcc.exe'
$d='components\tamagoshi'
& $gcc -std=c11 -Wall -Wextra -O2 -I "$d\include" `
    "$d\tama_core.c" "$d\tama_msg.c" "$d\tama_codec.c" `
    "$d\test\test_core.c" -o "$d\test\test_core.exe"
& "$d\test\test_core.exe"
```

---

## 5. Les captures d'écran

La montre n'a pas de sortie vidéo : les captures passent par le port série.

```powershell
python tools\sniff.py COM5 60 reset     # lit 60 s, redémarre la montre
python tools\snap.py <log> <dossier>    # décode les blocs d'image
```

Le firmware embarque un banc de capture (`XZ_SNAP` / `XZ_BABYSNAP`) qui découpe
l'écran en blocs, les envoie en base64 et laisse le script reconstruire un PNG.
Le transfert prend environ 5 s par image à `XZ_SNAP_STEP=3` (136 × 167) : c'est
un outil de diagnostic, pas un diffuseur.

Les captures brutes ont des **artefacts de bande** (le transfert série coupe
parfois une ligne). C'est normal, et c'est pour cela que les images de ce dépôt
sont des **reconstitutions fidèles** : elles rejouent les positions, couleurs et
textes du firmware, et la géométrie exacte des silhouettes et des caractères.
Les captures de la fiche et du pouvoir (`tools/snaps/powers/`) ont servi de
contrôle : elles montrent les mêmes positions, avec les artefacts en plus.

---

## 6. Les bancs d'essai

| Option | Effet | À retirer après usage |
|---|---|---|
| `-DTAMA_CORETEST=ON` | exécute les 1 576 vérifications au démarrage | oui |
| `-DTAMA_FAST_BABY=ON` | grossesse de 90 s au lieu d'une heure | oui |
| `-DTAMA_DEMO_BABY=ON` | marie un faux pair, sème neuf bébés, arme une naissance | **oui, et effacer la NVS** |
| `XZ_BABYSNAP` | captures de la page Bébés | oui |
| `XZ_POWERSNAP` | captures de la fiche d'un bébé et de la carte de pouvoir | oui |
| `XZ_AUTOTEST` | parcourt les pages et les icônes | oui |

> `TAMA_DEMO_BABY` **écrit en mémoire** : il pollue la NVS avec un faux couple
> et de faux bébés. Il faut effacer la mémoire après, sinon la montre garde ces
> bébés pour de vrai.

---

## 7. Dépannage

| Symptôme | Cause probable | Ce qu'il faut faire |
|---|---|---|
| `COM5 n'est pas branché` | la fiche garde un port qui n'existe plus | brancher la montre de la fiche, cliquer **relire** |
| « Flasher » grisé | binaire plus vieux que le code ou la fiche | recompiler |
| L'écran reste strié | réglages de dalle perdus (`max_transfer_sz`, tampons LVGL) | vérifier les deux réglages du § 8 de [la technique](03-technique.md) |
| `BLE_INIT: Malloc failed` | tampons LVGL trop gros | `CONFIG_BSP_DISPLAY_LVGL_BUF_HEIGHT=50` |
| La montre redémarre pendant une demande | pile NimBLE trop petite | `CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=8192` |
| Les tests ne s'arrêtent pas | cache CMake | recompiler avec `-DTAMA_CORETEST=OFF` |
| Le compagnon a gardé son ancien nom | une montre qui a déjà vécu garde sa mémoire | **Effacer la mémoire**, puis rouvrir l'application |
| Le binaire compile mais rien ne change | mauvais dossier `dist/` flashé | vérifier `build.json` (variante, date) |

### Les journaux à lire en premier

```
TAMA: demarrage precedent : panic (4)                -> plantage logiciel
TAMA: demarrage precedent : tension trop basse (9)   -> alimentation
TAMA: demarrage precedent : watchdog de tache (6)    -> tache bloquee
TAMA: etat v4 charge (main), seq 6, pet 0258CE0B
TAMA: grossesse : Miette (garde 191F4E80) naitra dans 2454 s
TAMA: compte a rebours : Bebe dans 42 min (2454 s)
```

---

## 8. Ce qui n'est pas dans le dépôt

Pour rester lisible et léger, le dépôt ne contient pas :

- les **assets générés** (`pet_asset.c`, `marry_asset.c`, `fight_asset.c`,
  `divorce_asset.c`, `icons/app_icon_*.c`) : plusieurs mégaoctets de tableaux C,
  régénérables par les outils ;
- les **GIF sources** du projet ;
- `build/`, `dist/`, `managed_components/`, les journaux de mise au point.

Tout le reste — le cœur, l'application, les outils, le studio, les tests — est
publié tel quel. Voir [`code/README.md`](../code/README.md).
