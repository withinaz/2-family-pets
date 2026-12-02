#include "tama_store.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "tama_codec.h"

static const char *TAG = "TAMA/NVS";
static const char *NS = "tama";

static uint32_t s_devid = 0;
static uint32_t s_last_seq = 0;

static esp_err_t open_nvs(nvs_open_mode_t mode, nvs_handle_t *h)
{
    return nvs_open(NS, mode, h);
}

esp_err_t tama_store_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS a reformater (%s)", esp_err_to_name(err));
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

uint32_t tama_store_device_id(void)
{
    if (s_devid != 0) {
        return s_devid;
    }
    nvs_handle_t h;
    if (open_nvs(NVS_READONLY, &h) == ESP_OK) {
        uint32_t v = 0;
        if (nvs_get_u32(h, "devid", &v) == ESP_OK && v != 0) {
            s_devid = v;
            nvs_close(h);
            return s_devid;
        }
        nvs_close(h);
    }

    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    uint32_t id = tama_fnv1a(mac, sizeof(mac));
    if (id == 0) {
        id = 0x1A2B3C4Du;
    }
    s_devid = id;

    if (open_nvs(NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "devid", id);
        nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI(TAG, "identifiant de montre : %08X", (unsigned)id);
    return id;
}

static esp_err_t read_blob(nvs_handle_t h, const char *key, uint8_t *buf,
                           size_t cap, size_t *out_len)
{
    size_t len = cap;
    const esp_err_t err = nvs_get_blob(h, key, buf, &len);
    if (err == ESP_OK) {
        *out_len = len;
    }
    return err;
}

esp_err_t tama_store_load(tama_state_t *s)
{
    uint8_t *buf = (uint8_t *)malloc(TAMA_CODEC_MAX);
    if (buf == NULL) {
        return ESP_ERR_NO_MEM;
    }

    nvs_handle_t h;
    esp_err_t err = open_nvs(NVS_READONLY, &h);
    if (err != ESP_OK) {
        free(buf);
        return err;
    }

    int rc = -1;
    const char *used = NULL;
    for (int attempt = 0; attempt < 2; attempt++) {
        const char *key = (attempt == 0) ? "main" : "bak";
        size_t len = 0;
        if (read_blob(h, key, buf, TAMA_CODEC_MAX, &len) == ESP_OK) {
            rc = tama_codec_unpack(buf, len, s);
            if (rc == 0) {
                used = key;
                break;
            }
            ESP_LOGW(TAG, "%s illisible (rc=%d)", key, rc);
        }
    }
    if (used == NULL) {
        uint32_t seq = 0;
        nvs_get_u32(h, "seq", &seq);
        s_last_seq = seq;
    }
    nvs_close(h);
    free(buf);

    if (used == NULL) {
        ESP_LOGW(TAG, "aucune sauvegarde valide : etat neuf");
        return ESP_ERR_NOT_FOUND;
    }

    if (strcmp(used, "bak") == 0) {
        ESP_LOGW(TAG, "reprise sur la sauvegarde de secours");
    }
    s_last_seq = s->save_seq;
    ESP_LOGI(TAG, "etat v%u charge (%s), seq %u, pet %08X",
             (unsigned)s->schema, used, (unsigned)s->save_seq,
             (unsigned)s->pet.id);
    return ESP_OK;
}

esp_err_t tama_store_save(tama_state_t *s)
{
    if (s == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t *buf = (uint8_t *)malloc(TAMA_CODEC_MAX);
    if (buf == NULL) {
        return ESP_ERR_NO_MEM;
    }

    nvs_handle_t h;
    esp_err_t err = open_nvs(NVS_READWRITE, &h);
    if (err != ESP_OK) {
        free(buf);
        return err;
    }

    /* L'ancien main devient la sauvegarde de secours, sans levalider. */
    size_t cur_len = 0;
    if (read_blob(h, "main", buf, TAMA_CODEC_MAX, &cur_len) == ESP_OK &&
        cur_len > 0) {
        nvs_set_blob(h, "bak", buf, cur_len);
    }

    s->save_seq++;
    const int n = tama_codec_pack(s, buf, TAMA_CODEC_MAX);
    if (n < 0) {
        ESP_LOGE(TAG, "serialisation impossible");
        nvs_close(h);
        free(buf);
        return ESP_ERR_INVALID_SIZE;
    }
    err = nvs_set_blob(h, "main", buf, (size_t)n);
    if (err == ESP_OK) {
        err = nvs_set_u32(h, "seq", s->save_seq);
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    free(buf);

    if (err == ESP_OK) {
        s_last_seq = s->save_seq;
        ESP_LOGI(TAG, "sauvegarde seq %u (%d o)", (unsigned)s->save_seq, n);
    } else {
        ESP_LOGE(TAG, "sauvegarde impossible : %s", esp_err_to_name(err));
    }
    return err;
}

esp_err_t tama_store_reset(tama_state_t *s)
{
    nvs_handle_t h;
    esp_err_t err = open_nvs(NVS_READWRITE, &h);
    if (err == ESP_OK) {
        nvs_erase_key(h, "main");
        nvs_erase_key(h, "bak");
        nvs_erase_key(h, "seq");
        nvs_commit(h);
        nvs_close(h);
    }
    const uint32_t id = tama_store_device_id();
    char name[TAMA_NAME_LEN];
    tama_make_device_name(name, id);
    tama_state_default(s, id, name);
    return tama_store_save(s);
}

uint32_t tama_store_last_seq(void)
{
    return s_last_seq;
}
