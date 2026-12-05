/*
 * tama_ble - transport BLE du Tamagoshi (NimBLE).
 *
 * Une montre est a la fois serveur GATT (elle accepte les connexions) et
 * client (elle se connecte pour parler). Le service expose deux
 * caracteristiques : RX (ecriture) et TX (notification). Chaque message tient
 * en une seule ecriture de 72 octets, donc pas de fragmentation.
 *
 * L'advertising transporte l'identite : "TP-XXXX" + un bloc constructeur de
 * 13 octets (magic, version, identifiant, empreinte du reseau WiFi prive).
 * Deux montres ne se voient que si leur empreinte reseau concorde (ou si l'une
 * n'a pas encore de WiFi configure).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "tama_msg.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TAMA_PEER_NAME_LEN 12

typedef struct {
    uint32_t id;
    uint8_t  addr[6];
    uint8_t  addr_type;
    int8_t   rssi;
    uint32_t net_hash;
    char     name[TAMA_PEER_NAME_LEN];
} tama_peer_t;

/*
 * Appeles depuis la tache NimBLE : ne rien y faire de bloquant, et surtout
 * jamais toucher a LVGL. L'application se contente d'empiler.
 */
typedef void (*tama_peer_cb)(const tama_peer_t *p, void *ctx);
typedef void (*tama_msg_cb)(const tama_msg_t *m, uint32_t peer_id, void *ctx);

esp_err_t tama_ble_start(uint32_t device_id, const char *name, uint32_t net_hash,
                         tama_peer_cb on_peer, tama_msg_cb on_msg, void *ctx);

/* Coupe l'activite radio (advertising, scan, connexions). La pile reste init. */
void tama_ble_stop(void);

esp_err_t tama_ble_scan(bool on);

/*
 * Derniere annonce entendue d'une autre montre : identifiant, RSSI et age en
 * millisecondes. Sert au jeu « cache-cache » : le rapport de pair est bride a
 * une ligne toutes les 2 s, ce qui suffit a remplir une liste mais pas a faire
 * bouger un distanciometre. Retourne false si rien depuis 3 s.
 */
bool tama_ble_live_rssi(uint32_t *id, int8_t *rssi, uint32_t *age_ms);

/* Change l'empreinte du reseau prive et relance l'advertising. */
void tama_ble_set_net_hash(uint32_t net_hash);

/* Envoie un message ; se connecte d'abord si necessaire. Bloque au plus
 * timeout_ms. A appeler depuis la tache de travail, pas depuis LVGL. */
esp_err_t tama_ble_send(uint32_t peer_id, const tama_msg_t *m,
                        uint32_t timeout_ms);

/*
 * Ferme le lien avec ce pair (s'il existe) et attend que la pile l'ait
 * vraiment libere. Sert quand une notification n'arrive pas : on repart en
 * client, et l'ecriture, elle, passe toujours.
 */
void tama_ble_close(uint32_t peer_id);

/*
 * Traite les trames recues depuis le dernier appel.
 *
 * Une ecriture BLE est d'abord recopiee brute par la tache NimBLE ; c'est ici,
 * sur la tache de travail de l'application (10 Ko de pile), qu'elle est
 * decodee et transmise. A appeler regulierement (la boucle de travail le fait
 * a chaque tour) : sans cela, les messages recus restent dans la file.
 */
void tama_ble_poll(void);

bool tama_ble_connected(uint32_t peer_id);
bool tama_ble_started(void);

#ifdef __cplusplus
}
#endif
