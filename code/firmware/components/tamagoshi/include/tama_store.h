/*
 * tama_store - sauvegarde versionnee dans la NVS.
 *
 * Trois cles :
 *   main : l'etat courant (en-tete TMSV + CRC)
 *   bak  : la sauvegarde precedente, recopiee avant chaque ecriture
 *   devid: l'identifiant stable de la montre (jamais reecrit)
 *
 * Une lecture essaie main, puis bak, puis repart sur un etat neuf. Le numero
 * de sequence (save_seq) permet de savoir quelle copie est la plus recente.
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "tama_core.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t tama_store_init(void);

/* Identifiant stable, derive de la MAC WiFi au premier demarrage. */
uint32_t tama_store_device_id(void);

/* 0 = charge, 1 = etat neuf, <0 = erreur NVS. */
esp_err_t tama_store_load(tama_state_t *s);

/* Incremente save_seq puis ecrit main (l'ancien main devient bak). */
esp_err_t tama_store_save(tama_state_t *s);

/* Efface tout et repart d'un pet neuf. */
esp_err_t tama_store_reset(tama_state_t *s);

/* Derniere sauvegarde connue (pour l'ecran Reseau). */
uint32_t tama_store_last_seq(void);

#ifdef __cplusplus
}
#endif
