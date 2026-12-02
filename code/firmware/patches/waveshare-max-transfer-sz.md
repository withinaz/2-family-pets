# Correctif du pilote d'écran Waveshare

Le pilote livré avec la carte réserve un tampon de rebond de la taille d'un
écran entier **par transaction**. Avec le Bluetooth actif, la RAM interne n'en
a plus assez : `spi_device_queue_trans()` renvoie `ESP_ERR_NO_MEM` (0x101) et
l'écran reste strié.

Correctif appliqué dans :

`managed_components/waveshare__esp32_s3_touch_amoled_2_06/esp32_s3_touch_amoled_2_06.c`
(autour de la ligne 501)

```diff
-    .max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * BSP_LCD_BITS_PER_PIXEL / 8,
+    .max_transfer_sz = 8 * 1024,
```

Les transferts sont découpés en 8 Ko : le tampon tient en RAM interne.

À compléter par le réglage `sdkconfig` :

```
CONFIG_BSP_DISPLAY_LVGL_BUF_HEIGHT=50
```

(au lieu de 100) pour ramener les tampons LVGL de 164 Ko à 82 Ko et laisser à
NimBLE la place dont il a besoin.

**Preuve** : avant, jusqu'à 216 erreurs SPI en 48 s ; après, 0 erreur sur 42 s
avec l'animation à 60 ms.

> Ce fichier est un correctif documenté, pas un composant redistribué : le
> dossier `managed_components/` est régénéré par le gestionnaire de composants
> ESP-IDF à chaque `idf.py reconfigure`.
