# Le code

Cette partie contient le code du projet **tel quel**, copié depuis l'atelier de
développement. Elle n'est pas une démonstration réécrite pour la vitrine : les
fichiers sont ceux qui ont produit les binaires décrits dans le README.

---

## Ce qu'il y a

```
code/
├── firmware/
│   ├── components/tamagoshi/     le composant « compagnon »
│   │   ├── include/              les en-têtes publics
│   │   ├── tama_core.c           modèle métier (C pur, testable)
│   │   ├── tama_msg.c            trame BLE de 72 octets, CRC16
│   │   ├── tama_codec.c          sauvegarde versionnée
│   │   ├── tama_store.c          NVS : main, bak, devid
│   │   ├── tama_ble.c            advertising, scan, GATT client + serveur
│   │   ├── tamagoshi_app.cpp     pages, surcouches, dessins, tâche de travail
│   │   ├── test/                 les 1 576 vérifications
│   │   ├── tools/                GIF → C, icône 150 × 150
│   │   ├── CMakeLists.txt
│   │   └── README.md             mode d'emploi du composant (41 Ko)
│   ├── main/                     branchement dans le lanceur de la montre
│   ├── patches/                  correctif du pilote d'écran
│   ├── CMakeLists.txt
│   ├── partitions.csv
│   ├── sdkconfig.defaults
│   └── dependencies.lock
├── outils/
│   ├── plugin/                   atelier PowerShell (build, flash, variantes)
│   ├── studio/                   panneau web local (HTML/CSS/JS + Python)
│   └── tools/                    captures série, sniff, aperçus, générateurs
└── README.md
```

## Par où commencer

| Objectif | Fichier |
|---|---|
| comprendre le jeu | [`tama_core.h`](firmware/components/tamagoshi/include/tama_core.h) |
| comprendre les caractères et les pouvoirs | `tama_power_fire()` et `tama_power_tick()` dans [`tama_core.c`](firmware/components/tamagoshi/tama_core.c) |
| comprendre le protocole | [`tama_msg.c`](firmware/components/tamagoshi/tama_msg.c) |
| comprendre l'écran | [`tamagoshi_app.cpp`](firmware/components/tamagoshi/tamagoshi_app.cpp) |
| comprendre la mémoire | [`tama_codec.c`](firmware/components/tamagoshi/tama_codec.c) |
| comprendre le Bluetooth | [`tama_ble.c`](firmware/components/tamagoshi/tama_ble.c) |
| voir ce que le projet tient pour vrai | [`test/test_core.c`](firmware/components/tamagoshi/test/test_core.c) |

`tamagoshi_app.cpp` fait environ 3 500 lignes : c'est le plus gros fichier, et
le plus commenté. Il est organisé en sections (palette, pictogrammes, dessins de
bébés, pages, surcouches, tâche de travail).

---

## Ce qui n'est pas là, et pourquoi

| Absent | Raison | Comment le régénérer |
|---|---|---|
| `pet_asset.c`, `marry_asset.c`, `fight_asset.c`, `divorce_asset.c` | tableaux C de plusieurs mégaoctets, générés depuis des GIF | `python components/tamagoshi/tools/pet_gif.py <gif>` |
| `icons/app_icon_*.c` | icônes 150 × 150 générées | `python components/tamagoshi/tools/tama_icon.py <png>` |
| les GIF sources | contenus du projet, non nécessaires à la lecture | — |
| `build/`, `dist/` | artefacts de compilation | `idf.py build` |
| `managed_components/` | dépendances récupérées par le gestionnaire de composants | `idf.py reconfigure` |
| les journaux de mise au point | volumineux, propres à chaque machine | — |

Sans les assets, le projet **ne compile pas tel quel** : c'est volontaire. Le
dépôt est une référence de lecture et d'évaluation, pas une distribution
binaire. Le composant, lui, est complet : copié dans un projet dérivé de
`montre206`, il compile après génération des assets.

---

## Le firmware hôte

`main/` est celui de la base **montre206** : le lanceur y installe plusieurs
applications (Paramètres, Assistant, Musique, Perplexe, Guerre, Fight) **et**
le compagnon. C'est l'état réel du prototype de développement.

Pour un produit, le firmware serait dédié : le composant `tamagoshi` est prévu
pour être **la seule application** du lanceur (une page, une icône). Le
branchement tient en trois lignes :

```cpp
#include "tamagoshi_app.hpp"

AppTamagoshi *tama = new AppTamagoshi();
ESP_BROOKESIA_CHECK_FALSE_EXIT(
    (s_phone->installApp(tama) >= 0), "Installation de l'app Tamagoshi echouee");
```

---

## Compiler

Les commandes complètes sont dans
[`docs/04-fabrication.md`](../docs/04-fabrication.md). Résumé :

```powershell
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\python_env\idf5.5_py3.11_env'
Set-Location C:\Espressif\frameworks\esp-idf-v5.5.1; . .\export.ps1
Set-Location <ce-projet>\code\firmware
idf.py build
```

Les tests du cœur, sans matériel :

```powershell
gcc -std=c11 -Wall -Wextra -O2 -I components/tamagoshi/include `
    components/tamagoshi/tama_core.c components/tamagoshi/tama_msg.c `
    components/tamagoshi/tama_codec.c components/tamagoshi/test/test_core.c `
    -o test_core.exe
./test_core.exe
```

Sur la montre, quand il n'y a pas de compilateur hôte :

```powershell
idf.py -DTAMA_CORETEST=ON build
idf.py -p COM5 flash monitor
```

---

## Conventions de lecture

- Les commentaires sont en **français**, sans accents dans le code (ASCII).
- Les noms de fonctions sont en `snake_case` pour le C, `CamelCase` pour les
  classes C++.
- Chaque fichier commence par un commentaire qui dit **pourquoi** il existe.
- Le code est compilé en `-Og` ; ne pas ajouter `-O2` sur `main` (voir
  [les pièges](../docs/03-technique.md#10-les-pièges-de-compilation)).
