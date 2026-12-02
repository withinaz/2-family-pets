#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Demarre la radio WiFi.
 *
 * Elle ne part plus au demarrage : les deux montres de 2pets n'ont besoin que
 * du Bluetooth, et le WiFi en veille relancait une recherche d'accesseur
 * toutes les secondes — la radio etait partagee avec le BLE (trames perdues,
 * journal sature, courant gaspille).
 *
 * A appeler depuis le seul ecran qui en a besoin (Parametres > WiFi).
 * Sans effet si la radio est deja demarree.
 */
void montre_wifi_up(void);

#ifdef __cplusplus
}
#endif
