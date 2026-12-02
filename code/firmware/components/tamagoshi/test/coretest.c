/*
 * Lancement des tests du coeur SUR LA MONTRE.
 *
 * Le meme fichier test_core.c que sur l'ordinateur : il est compile ici avec
 * main renomme, puis execute dans une tache a part (les tests posent des
 * etats de plus d'un kilo-octet sur la pile). Sert quand aucun compilateur
 * hote n'est disponible : les verifications portent alors sur le vrai code,
 * avec la vraie taille des types du ESP32-S3.
 *
 * Actif seulement avec -DTAMA_CORETEST=ON.
 */
#ifdef TAMA_CORETEST

#include <stdio.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* main() de test_core.c, renomme par CMake. */
int tama_test_main(void);

static const char *TAG = "TAMA/TEST";

static void runner(void *arg)
{
    (void)arg;
    const int fails = tama_test_main();
    if (fails == 0) {
        ESP_LOGI(TAG, "coeur : tous les tests passent");
    } else {
        ESP_LOGE(TAG, "coeur : %d test(s) en echec", fails);
    }
    fflush(stdout);
    vTaskDelete(NULL);
}

void tama_coretest_run(void)
{
    /* 12 Ko : les cas empilent deux etats complets. */
    xTaskCreate(runner, "coretest", 12288, NULL, 2, NULL);
}

#endif /* TAMA_CORETEST */
