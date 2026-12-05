#include "tama_ble.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "TAMA/BLE";

/* 7a1e0001-3c4d-4e5f-8a9b-0c1d2e3f4a5b, en petit-boutiste. */
static const ble_uuid128_t s_svc_uuid = BLE_UUID128_INIT(
    0x5b, 0x4a, 0x3f, 0x2e, 0x1d, 0x0c, 0x9b, 0x8a,
    0x5f, 0x4e, 0x4d, 0x3c, 0x01, 0x00, 0x1e, 0x7a);
static const ble_uuid128_t s_rx_uuid = BLE_UUID128_INIT(
    0x5b, 0x4a, 0x3f, 0x2e, 0x1d, 0x0c, 0x9b, 0x8a,
    0x5f, 0x4e, 0x4d, 0x3c, 0x02, 0x00, 0x1e, 0x7a);
static const ble_uuid128_t s_tx_uuid = BLE_UUID128_INIT(
    0x5b, 0x4a, 0x3f, 0x2e, 0x1d, 0x0c, 0x9b, 0x8a,
    0x5f, 0x4e, 0x4d, 0x3c, 0x03, 0x00, 0x1e, 0x7a);

#define TAMA_BLE_MAX_LINKS 2
#define TAMA_BLE_MAX_PEERS 8
#define TAMA_BLE_MFG_LEN   13
/* Nom annonce : 31 octets d'advertising, moins les drapeaux (3), moins le bloc
 * constructeur (2 + 13). Reste 11 octets pour le nom du compagnon — celui que
 * l'autre montre affiche en decouvrant. Le nom technique TP-XXXX tient aussi
 * dedans, mais c'est le nom du compagnon qu'on annonce : c'est lui qui parle. */
#define TAMA_ADV_NAME_MAX  11

typedef struct {
    bool     used;
    uint16_t conn;
    uint32_t peer_id;
    uint8_t  addr[6];
    uint8_t  addr_type;
    uint8_t  central;       /* 1 = c'est nous qui avons connecte */
    uint8_t  ready;         /* decouverte + abonnement termines */
    uint8_t  subscribed;
    uint16_t svc_start;
    uint16_t svc_end;
    uint16_t peer_rx;
    uint16_t peer_tx;
    uint16_t cccd;
} link_t;

typedef struct {
    bool     used;
    uint32_t id;
    uint8_t  addr[6];
    uint8_t  addr_type;
    int8_t   rssi;
    uint32_t net_hash;
    char     name[TAMA_PEER_NAME_LEN];
    int64_t  last_report;
    int64_t  last_log;      /* derniere ligne de journal pour ce pair */
} peer_ent_t;

static struct {
    bool     stack_up;
    bool     started;
    bool     adv;
    bool     scanning;
    uint32_t id;
    uint32_t net_hash;
    char     name[TAMA_PEER_NAME_LEN];
    uint8_t  own_addr_type;
    tama_peer_cb peer_cb;
    tama_msg_cb  msg_cb;
    void        *ctx;
    SemaphoreHandle_t sync_sem;
    SemaphoreHandle_t ready_sem;
    /* Fin d'ecriture : on ne rend la main qu'une fois la reponse ATT arrivee,
       sinon fermer le lien juste apres pourrait couper la demande en route. */
    SemaphoreHandle_t write_sem;
    uint8_t  write_status;
    uint32_t pending_peer;
    bool     pending;
    /* Derniere annonce entendue, pour le jeu « cache-cache » : le rapport de
       pair est bride a une ligne toutes les 2 s, ce qui suffit a une liste mais
       pas a un distanciometre. Ici chaque advertising met a jour la valeur. */
    uint32_t live_id;
    int8_t   live_rssi;
    int64_t  live_at;
} s;

static link_t s_links[TAMA_BLE_MAX_LINKS];
static peer_ent_t s_peers[TAMA_BLE_MAX_PEERS];
static uint16_t s_rx_val_handle;
static uint16_t s_tx_val_handle;

static void start_adv(void);
static void start_scan(void);
static int gap_event(struct ble_gap_event *event, void *arg);

/* ------------------------------------------------------------------ */
/* table des pairs                                                     */
/* ------------------------------------------------------------------ */
static peer_ent_t *peer_find_id(uint32_t id)
{
    for (int i = 0; i < TAMA_BLE_MAX_PEERS; i++) {
        if (s_peers[i].used && s_peers[i].id == id) {
            return &s_peers[i];
        }
    }
    return NULL;
}

static peer_ent_t *peer_slot(void)
{
    for (int i = 0; i < TAMA_BLE_MAX_PEERS; i++) {
        if (!s_peers[i].used) {
            return &s_peers[i];
        }
    }
    /* Le plus ancien. */
    peer_ent_t *old = &s_peers[0];
    for (int i = 1; i < TAMA_BLE_MAX_PEERS; i++) {
        if (s_peers[i].last_report < old->last_report) {
            old = &s_peers[i];
        }
    }
    return old;
}

static void report_peer(const tama_peer_t *p)
{
    if (s.peer_cb) {
        s.peer_cb(p, s.ctx);
    }
}

/* ------------------------------------------------------------------ */
/* liens                                                               */
/* ------------------------------------------------------------------ */
static link_t *link_find_conn(uint16_t conn)
{
    for (int i = 0; i < TAMA_BLE_MAX_LINKS; i++) {
        if (s_links[i].used && s_links[i].conn == conn) {
            return &s_links[i];
        }
    }
    return NULL;
}

static link_t *link_find_peer(uint32_t peer_id)
{
    for (int i = 0; i < TAMA_BLE_MAX_LINKS; i++) {
        if (s_links[i].used && s_links[i].peer_id == peer_id) {
            return &s_links[i];
        }
    }
    return NULL;
}

static link_t *link_alloc(void)
{
    for (int i = 0; i < TAMA_BLE_MAX_LINKS; i++) {
        if (!s_links[i].used) {
            memset(&s_links[i], 0, sizeof(s_links[i]));
            s_links[i].used = true;
            return &s_links[i];
        }
    }
    return NULL;
}

static void link_free(link_t *l)
{
    if (l) {
        memset(l, 0, sizeof(*l));
    }
}

/* ------------------------------------------------------------------ */
/* GATT serveur                                                        */
/* ------------------------------------------------------------------ */
/*
 * Une ecriture recue est seulement RECOPIEE ici, dans une petite file. Rien
 * d'autre ne s'execute sur la tache NimBLE : ni decodage, ni recherche de
 * lien, ni journal. Cette tache n'a que 8 Ko de pile et c'est justement une
 * reception (une demande de mariage) qui faisait redemarrer la montre qui la
 * recevait. Le traitement se fait dans tama_ble_poll(), appele par la tache de
 * travail de l'application, qui a 10 Ko.
 */
#define TAMA_RX_RING 4

static struct {
    bool     used;
    uint16_t conn;
    uint16_t len;
    uint8_t  buf[TAMA_MSG_MAX];
} s_rx[TAMA_RX_RING];

static int gatt_access(uint16_t conn, uint16_t attr,
                       struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr;
    (void)arg;

    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return 0;
    }

    const uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len < TAMA_MSG_MAX) {
        return 0;
    }

    int slot = -1;
    for (int i = 0; i < TAMA_RX_RING; i++) {
        if (!s_rx[i].used) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return 0;                       /* file pleine : on laisse tomber */
    }

    uint16_t copied = 0;
    if (ble_hs_mbuf_to_flat(ctxt->om, s_rx[slot].buf, TAMA_MSG_MAX, &copied) != 0 ||
        copied < TAMA_MSG_MAX) {
        return 0;
    }
    s_rx[slot].len = copied;
    s_rx[slot].conn = conn;
    s_rx[slot].used = true;
    return 0;
}

void tama_ble_poll(void)
{
    for (int i = 0; i < TAMA_RX_RING; i++) {
        if (!s_rx[i].used) {
            continue;
        }
        const uint16_t conn = s_rx[i].conn;
        const uint16_t len = s_rx[i].len;
        uint8_t buf[TAMA_MSG_MAX];
        memcpy(buf, s_rx[i].buf, sizeof(buf));
        s_rx[i].used = false;

        tama_msg_t m;
        if (tama_msg_decode(buf, len, &m) != 0) {
            ESP_LOGW(TAG, "trame invalide de la connexion %u", conn);
            continue;
        }

        link_t *l = link_find_conn(conn);
        if (l != NULL && l->peer_id == 0) {
            l->peer_id = m.src;
            peer_ent_t *p = peer_find_id(m.src);
            if (p == NULL) {
                p = peer_slot();
                memset(p, 0, sizeof(*p));
                p->used = true;
                p->id = m.src;
                memcpy(p->addr, l->addr, 6);
                p->addr_type = l->addr_type;
            }
            snprintf(p->name, sizeof(p->name), "%s", m.name);
        }
        const uint32_t peer_id = (l != NULL && l->peer_id != 0) ? l->peer_id : m.src;

        ESP_LOGI(TAG, "recu %s de %08X (%u o)", tama_msg_name(m.type),
                 (unsigned)peer_id, (unsigned)len);
        if (s.msg_cb) {
            s.msg_cb(&m, peer_id, s.ctx);
        }
    }
}

static const struct ble_gatt_svc_def s_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &s_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]){
            {
                .uuid = &s_rx_uuid.u,
                .access_cb = gatt_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
                .val_handle = &s_rx_val_handle,
            },
            {
                .uuid = &s_tx_uuid.u,
                .access_cb = gatt_access,
                .flags = BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &s_tx_val_handle,
            },
            {0},
        },
    },
    {0},
};

/* ------------------------------------------------------------------ */
/* advertising / scan                                                  */
/* ------------------------------------------------------------------ */
static void start_adv(void)
{
    if (!s.stack_up || !s.started) {
        return;
    }

    static uint8_t mfg[TAMA_BLE_MFG_LEN];
    mfg[0] = 0xFF;
    mfg[1] = 0xFF;
    mfg[2] = 'T';
    mfg[3] = 'P';
    mfg[4] = TAMA_MSG_VERSION;
    mfg[5] = (uint8_t)(s.id & 0xFFu);
    mfg[6] = (uint8_t)((s.id >> 8) & 0xFFu);
    mfg[7] = (uint8_t)((s.id >> 16) & 0xFFu);
    mfg[8] = (uint8_t)((s.id >> 24) & 0xFFu);
    mfg[9] = (uint8_t)(s.net_hash & 0xFFu);
    mfg[10] = (uint8_t)((s.net_hash >> 8) & 0xFFu);
    mfg[11] = (uint8_t)((s.net_hash >> 16) & 0xFFu);
    mfg[12] = (uint8_t)((s.net_hash >> 24) & 0xFFu);

    /* Longueur du nom qui tient dans l'advertising, sans couper un caractere
     * UTF-8 en deux (les noms de compagnon peuvent en contenir). */
    size_t name_len = strlen(s.name);
    if (name_len > TAMA_ADV_NAME_MAX) {
        name_len = TAMA_ADV_NAME_MAX;
        while (name_len > 0 && ((uint8_t)s.name[name_len] & 0xC0u) == 0x80u) {
            name_len--;
        }
    }

    struct ble_hs_adv_fields f;
    memset(&f, 0, sizeof(f));
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.name = (const uint8_t *)s.name;
    f.name_len = (uint8_t)name_len;
    f.name_is_complete = (name_len == strlen(s.name)) ? 1 : 0;
    f.mfg_data = mfg;
    f.mfg_data_len = sizeof(mfg);

    int rc = ble_gap_adv_set_fields(&f);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv fields : %d", rc);
        return;
    }

    struct ble_gap_adv_params p;
    memset(&p, 0, sizeof(p));
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = 0x20;   /* 20 ms */
    p.itvl_max = 0x30;   /* 30 ms */
    rc = ble_gap_adv_start(s.own_addr_type, NULL, BLE_HS_FOREVER, &p,
                           gap_event, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "adv start : %d", rc);
        return;
    }
    s.adv = true;
    ESP_LOGI(TAG, "advertising «%.*s» (net %08X, id %08X)", (int)name_len, s.name,
             (unsigned)s.net_hash, (unsigned)s.id);
}

static void start_scan(void)
{
    if (!s.stack_up || !s.started || s.scanning) {
        return;
    }
    struct ble_gap_disc_params p;
    memset(&p, 0, sizeof(p));
    p.filter_duplicates = 0;
    p.passive = 0;
    p.itvl = 0;
    p.window = 0;

    const int rc = ble_gap_disc(s.own_addr_type, BLE_HS_FOREVER, &p,
                                gap_event, NULL);
    if (rc == 0 || rc == BLE_HS_EALREADY) {
        s.scanning = true;
        ESP_LOGI(TAG, "scan actif");
    } else {
        ESP_LOGE(TAG, "scan : %d", rc);
    }
}

static void stop_scan(void)
{
    if (!s.scanning) {
        return;
    }
    ble_gap_disc_cancel();
    s.scanning = false;
}

/* ------------------------------------------------------------------ */
/* decouverte GATT cote client                                         */
/* ------------------------------------------------------------------ */
static int on_cccd(uint16_t conn, const struct ble_gatt_error *err,
                   struct ble_gatt_attr *attr, void *arg)
{
    (void)attr;
    link_t *l = (link_t *)arg;
    if (l == NULL) {
        return 0;
    }
    if (err->status == 0) {
        l->subscribed = 1;
        l->ready = 1;
        ESP_LOGI(TAG, "lien pret avec %08X (conn %u)", (unsigned)l->peer_id, conn);
        if (s.ready_sem) {
            xSemaphoreGive(s.ready_sem);
        }
    } else {
        ESP_LOGW(TAG, "abonnement TX echoue : %d", err->status);
        ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    }
    return 0;
}

static int on_dsc(uint16_t conn, const struct ble_gatt_error *err,
                  uint16_t chr_val, const struct ble_gatt_dsc *dsc, void *arg)
{
    (void)chr_val;
    link_t *l = (link_t *)arg;
    if (err->status == BLE_HS_EDONE) {
        if (l != NULL && l->cccd != 0) {
            uint8_t v[2] = {1, 0};
            const int rc = ble_gattc_write_flat(conn, l->cccd, v, sizeof(v),
                                                on_cccd, l);
            if (rc != 0) {
                ESP_LOGW(TAG, "ecriture CCCD : %d", rc);
                ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
            }
        } else {
            ESP_LOGW(TAG, "pas de CCCD sur TX");
            ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
        }
        return 0;
    }
    if (err->status != 0) {
        return 0;
    }
    if (dsc != NULL && ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
        l->cccd = dsc->handle;
    }
    return 0;
}

static int on_chr(uint16_t conn, const struct ble_gatt_error *err,
                  const struct ble_gatt_chr *chr, void *arg)
{
    link_t *l = (link_t *)arg;
    if (l == NULL) {
        return 0;
    }
    if (err->status == BLE_HS_EDONE) {
        if (l->peer_rx != 0 && l->peer_tx != 0) {
            const int rc = ble_gattc_disc_all_dscs(conn, l->peer_tx, l->svc_end,
                                                   on_dsc, l);
            if (rc != 0) {
                ESP_LOGW(TAG, "decouverte descripteurs : %d", rc);
                ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
            }
        } else {
            ESP_LOGW(TAG, "RX/TX introuvables (rx=%u tx=%u)",
                     l->peer_rx, l->peer_tx);
            ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
        }
        return 0;
    }
    if (err->status != 0 || chr == NULL) {
        return 0;
    }
    if (ble_uuid_cmp(&chr->uuid.u, &s_rx_uuid.u) == 0) {
        l->peer_rx = chr->val_handle;
    } else if (ble_uuid_cmp(&chr->uuid.u, &s_tx_uuid.u) == 0) {
        l->peer_tx = chr->val_handle;
    }
    return 0;
}

static int on_svc(uint16_t conn, const struct ble_gatt_error *err,
                  const struct ble_gatt_svc *svc, void *arg)
{
    link_t *l = (link_t *)arg;
    if (l == NULL) {
        return 0;
    }
    if (err->status == 0 && svc != NULL) {
        l->svc_start = svc->start_handle;
        l->svc_end = svc->end_handle;
        const int rc = ble_gattc_disc_all_chrs(conn, l->svc_start, l->svc_end,
                                               on_chr, l);
        if (rc != 0) {
            ESP_LOGW(TAG, "decouverte caracteristiques : %d", rc);
            ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
        }
    } else if (err->status == BLE_HS_EDONE) {
        if (l->svc_start == 0) {
            ESP_LOGW(TAG, "service Tamagoshi absent chez le pair");
            ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
        }
    }
    return 0;
}

static int on_mtu(uint16_t conn, const struct ble_gatt_error *err,
                  uint16_t mtu, void *arg)
{
    link_t *l = (link_t *)arg;
    ESP_LOGI(TAG, "MTU %u (status %d)", mtu, err->status);
    if (l == NULL) {
        return 0;
    }
    const int rc = ble_gattc_disc_svc_by_uuid(conn, &s_svc_uuid.u, on_svc, l);
    if (rc != 0) {
        ESP_LOGW(TAG, "decouverte service : %d", rc);
        ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* envoi                                                               */
/* ------------------------------------------------------------------ */
static int on_write(uint16_t conn, const struct ble_gatt_error *err,
                    struct ble_gatt_attr *attr, void *arg)
{
    (void)conn;
    (void)attr;
    (void)arg;
    s.write_status = (err != NULL) ? (uint8_t)err->status : 0;
    if (s.write_sem) {
        xSemaphoreGive(s.write_sem);
    }
    return 0;
}

static esp_err_t send_on_link(link_t *l, const tama_msg_t *m)
{
    uint8_t buf[TAMA_MSG_MAX];
    const int n = tama_msg_encode(m, buf, sizeof(buf));
    if (n < 0) {
        return ESP_ERR_INVALID_SIZE;
    }

    if (l->central) {
        if (l->peer_rx == 0) {
            return ESP_ERR_INVALID_STATE;
        }
        xSemaphoreTake(s.write_sem, 0);      /* vide un jeton ancien */
        const int rc = ble_gattc_write_flat(l->conn, l->peer_rx, buf, (uint16_t)n,
                                            on_write, NULL);
        if (rc != 0) {
            ESP_LOGW(TAG, "write : %d", rc);
            return ESP_FAIL;
        }
        /* On attend l'accuse ATT : c'est la preuve que l'autre montre a
           reellement recu la trame. */
        if (xSemaphoreTake(s.write_sem, pdMS_TO_TICKS(2500)) != pdTRUE) {
            ESP_LOGW(TAG, "write sans accuse");
            return ESP_ERR_TIMEOUT;
        }
        if (s.write_status != 0) {
            ESP_LOGW(TAG, "write refusee : %d", s.write_status);
            return ESP_FAIL;
        }
    } else {
        /* Il faut que le central se soit abonne avant de notifier. */
        for (int i = 0; i < 20 && !l->subscribed; i++) {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
        if (!l->subscribed) {
            return ESP_ERR_INVALID_STATE;
        }
        struct os_mbuf *om = ble_hs_mbuf_from_flat(buf, (uint16_t)n);
        if (om == NULL) {
            return ESP_ERR_NO_MEM;
        }
        const int rc = ble_gatts_notify_custom(l->conn, s_tx_val_handle, om);
        if (rc != 0) {
            ESP_LOGW(TAG, "notify : %d", rc);
            return ESP_FAIL;
        }
    }
    ESP_LOGI(TAG, "envoi %s a %08X", tama_msg_name(m->type), (unsigned)l->peer_id);
    return ESP_OK;
}

/* ------------------------------------------------------------------ */
/* evenements GAP                                                      */
/* ------------------------------------------------------------------ */
static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;

    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT: {
        if (event->connect.status != 0) {
            ESP_LOGW(TAG, "connexion echouee : %d", event->connect.status);
            s.pending = false;
            if (s.ready_sem) {
                xSemaphoreGive(s.ready_sem);
            }
            start_adv();
            return 0;
        }
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->connect.conn_handle, &desc) != 0) {
            return 0;
        }
        link_t *l = link_alloc();
        if (l == NULL) {
            ESP_LOGW(TAG, "deux liens deja ouverts");
            ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
            return 0;
        }
        l->conn = event->connect.conn_handle;
        l->central = (desc.role == BLE_GAP_ROLE_MASTER) ? 1 : 0;
        memcpy(l->addr, desc.peer_ota_addr.val, 6);
        l->addr_type = desc.peer_ota_addr.type;

        if (l->central) {
            l->peer_id = s.pending ? s.pending_peer : 0;
            ESP_LOGI(TAG, "connecte a %08X, decouverte...", (unsigned)l->peer_id);
            const int rc = ble_gattc_exchange_mtu(l->conn, on_mtu, l);
            if (rc != 0) {
                ble_gattc_disc_svc_by_uuid(l->conn, &s_svc_uuid.u, on_svc, l);
            }
        } else {
            /* Le pair nous a connectes : son identite arrivera avec HELLO. */
            l->ready = 1;
            ESP_LOGI(TAG, "connexion entrante (conn %u)", l->conn);
        }
        s.pending = false;
        start_adv();
        return 0;
    }

    case BLE_GAP_EVENT_DISCONNECT: {
        link_t *l = link_find_conn(event->disconnect.conn.conn_handle);
        ESP_LOGI(TAG, "deconnexion (raison %d)", event->disconnect.reason);
        if (l != NULL && l->central && s.ready_sem) {
            xSemaphoreGive(s.ready_sem);
        }
        link_free(l);
        start_adv();
        return 0;
    }

    case BLE_GAP_EVENT_ADV_COMPLETE:
        s.adv = false;
        if (s.started) {
            start_adv();
        }
        return 0;

    case BLE_GAP_EVENT_DISC: {
        struct ble_hs_adv_fields f;
        if (ble_hs_adv_parse_fields(&f, event->disc.data,
                                    event->disc.length_data) != 0) {
            return 0;
        }
        if (f.mfg_data == NULL || f.mfg_data_len < TAMA_BLE_MFG_LEN) {
            return 0;
        }
        const uint8_t *m = f.mfg_data;
        if (m[0] != 0xFF || m[1] != 0xFF || m[2] != 'T' || m[3] != 'P') {
            return 0;
        }
        if (m[4] != TAMA_MSG_VERSION) {
            return 0;
        }
        const uint32_t id = (uint32_t)m[5] | ((uint32_t)m[6] << 8) |
                            ((uint32_t)m[7] << 16) | ((uint32_t)m[8] << 24);
        const uint32_t net = (uint32_t)m[9] | ((uint32_t)m[10] << 8) |
                             ((uint32_t)m[11] << 16) | ((uint32_t)m[12] << 24);
        if (id == 0 || id == s.id) {
            return 0;
        }
        /* Meme reseau prive : si les deux en ont un, il doit concorder. */
        if (s.net_hash != 0 && net != 0 && s.net_hash != net) {
            return 0;
        }

        peer_ent_t *p = peer_find_id(id);
        if (p == NULL) {
            p = peer_slot();
            memset(p, 0, sizeof(*p));
            p->used = true;
            p->id = id;
            p->last_report = 0;
        }
        memcpy(p->addr, event->disc.addr.val, 6);
        p->addr_type = event->disc.addr.type;
        p->rssi = event->disc.rssi;
        p->net_hash = net;
        /* Chaque annonce, sans filtre : c'est la mesure brute du jeu. */
        s.live_id = id;
        s.live_rssi = event->disc.rssi;
        s.live_at = esp_timer_get_time();
        if (f.name != NULL && f.name_len > 0) {
            const size_t n = (f.name_len < sizeof(p->name) - 1)
                                 ? f.name_len : sizeof(p->name) - 1;
            memcpy(p->name, f.name, n);
            p->name[n] = '\0';
        } else if (p->name[0] == '\0') {
            snprintf(p->name, sizeof(p->name), "TP-%04X", (unsigned)(id & 0xFFFFu));
        }

        const int64_t now = esp_timer_get_time();
        if (now - p->last_report > 2000000) {
            p->last_report = now;
            tama_peer_t out;
            memset(&out, 0, sizeof(out));
            out.id = p->id;
            memcpy(out.addr, p->addr, 6);
            out.addr_type = p->addr_type;
            out.rssi = p->rssi;
            out.net_hash = p->net_hash;
            snprintf(out.name, sizeof(out.name), "%s", p->name);
            report_peer(&out);
            /* Une ligne toutes les 10 s au plus : a 115200 bauds, un pair
               annonce se payait sinon 2 a 3 lignes par seconde, et le port
               serie ralentissait tout le reste. */
            if (now - p->last_log > 10000000) {
                p->last_log = now;
                ESP_LOGI(TAG, "pair %s (%08X) %d dBm", out.name, (unsigned)out.id,
                         out.rssi);
            }
        }
        return 0;
    }

    case BLE_GAP_EVENT_SUBSCRIBE: {
        link_t *l = link_find_conn(event->subscribe.conn_handle);
        if (l != NULL && event->subscribe.attr_handle == s_tx_val_handle) {
            l->subscribed = event->subscribe.cur_notify ? 1 : 0;
            ESP_LOGI(TAG, "abonnement TX : %d", l->subscribed);
        }
        return 0;
    }

    case BLE_GAP_EVENT_MTU:
        return 0;

    case BLE_GAP_EVENT_REPEAT_PAIRING:
        return BLE_GAP_REPEAT_PAIRING_RETRY;

    default:
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/* cycle de vie                                                        */
/* ------------------------------------------------------------------ */
static void on_reset(int reason)
{
    ESP_LOGW(TAG, "pile NimBLE reinitialisee (%d)", reason);
}

static void on_sync(void)
{
    if (ble_hs_util_ensure_addr(0) != 0 ||
        ble_hs_id_infer_auto(0, &s.own_addr_type) != 0) {
        ESP_LOGE(TAG, "adresse BLE introuvable");
        return;
    }
    ble_svc_gap_device_name_set(s.name);
    s.stack_up = true;
    if (s.sync_sem) {
        xSemaphoreGive(s.sync_sem);
    }
    if (s.started) {
        start_adv();
    }
}

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t tama_ble_start(uint32_t device_id, const char *name, uint32_t net_hash,
                         tama_peer_cb on_peer, tama_msg_cb on_msg, void *ctx)
{
    s.id = device_id;
    s.net_hash = net_hash;
    snprintf(s.name, sizeof(s.name), "%s", name ? name : "TP-0000");
    s.peer_cb = on_peer;
    s.msg_cb = on_msg;
    s.ctx = ctx;

    if (s.started) {
        return ESP_OK;
    }

    if (!s.sync_sem) {
        s.sync_sem = xSemaphoreCreateBinary();
        s.ready_sem = xSemaphoreCreateBinary();
        s.write_sem = xSemaphoreCreateBinary();
    }

    if (!s.stack_up) {
        const esp_err_t err = nimble_port_init();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "nimble_port_init : %s", esp_err_to_name(err));
            return err;
        }
        ble_hs_cfg.reset_cb = on_reset;
        ble_hs_cfg.sync_cb = on_sync;
        ble_svc_gap_init();
        ble_svc_gatt_init();
        ble_gatts_count_cfg(s_svcs);
        ble_gatts_add_svcs(s_svcs);
        ble_att_set_preferred_mtu(247);
        nimble_port_freertos_init(host_task);
    }

    s.started = true;

    if (s.stack_up) {
        start_adv();
        return ESP_OK;
    }

    /* Attend la synchronisation de la pile (2 s au plus). */
    if (xSemaphoreTake(s.sync_sem, pdMS_TO_TICKS(2000)) != pdTRUE) {
        ESP_LOGW(TAG, "pile non synchronisee, on continue quand meme");
    }
    start_adv();
    return ESP_OK;
}

void tama_ble_stop(void)
{
    if (!s.started) {
        return;
    }
    s.started = false;
    stop_scan();
    if (s.adv) {
        ble_gap_adv_stop();
        s.adv = false;
    }
    for (int i = 0; i < TAMA_BLE_MAX_LINKS; i++) {
        if (s_links[i].used) {
            ble_gap_terminate(s_links[i].conn, BLE_ERR_REM_USER_CONN_TERM);
            link_free(&s_links[i]);
        }
    }
    ESP_LOGI(TAG, "radio coupee");
}

esp_err_t tama_ble_scan(bool on)
{
    if (!s.started) {
        return ESP_ERR_INVALID_STATE;
    }
    if (on) {
        start_scan();
    } else {
        stop_scan();
    }
    return ESP_OK;
}

bool tama_ble_live_rssi(uint32_t *id, int8_t *rssi, uint32_t *age_ms)
{
    if (!s.started || s.live_at == 0) {
        return false;
    }
    const int64_t now = esp_timer_get_time();
    const int64_t age = now - s.live_at;
    /* Trois secondes sans annonce : l'autre montre est sortie de portee, ou
       eteinte. Mieux vaut le dire que d'afficher une valeur perimee. */
    if (age > 3000000) {
        return false;
    }
    if (id != NULL) {
        *id = s.live_id;
    }
    if (rssi != NULL) {
        *rssi = s.live_rssi;
    }
    if (age_ms != NULL) {
        *age_ms = (uint32_t)(age / 1000);
    }
    return true;
}

void tama_ble_set_net_hash(uint32_t net_hash)
{
    if (s.net_hash == net_hash) {
        return;
    }
    s.net_hash = net_hash;
    if (s.started && s.adv) {
        ble_gap_adv_stop();
        s.adv = false;
        start_adv();
    }
}

bool tama_ble_connected(uint32_t peer_id)
{
    link_t *l = link_find_peer(peer_id);
    return l != NULL && l->ready;
}

bool tama_ble_started(void)
{
    return s.started;
}

static esp_err_t connect_peer(uint32_t peer_id)
{
    peer_ent_t *p = peer_find_id(peer_id);
    if (p == NULL) {
        return ESP_ERR_NOT_FOUND;
    }
    if (link_find_peer(peer_id) != NULL) {
        return ESP_OK;
    }
    stop_scan();
    s.pending = true;
    s.pending_peer = peer_id;

    ble_addr_t addr;
    memset(&addr, 0, sizeof(addr));
    addr.type = p->addr_type;
    memcpy(addr.val, p->addr, 6);

    const int rc = ble_gap_connect(s.own_addr_type, &addr, 5000, NULL,
                                   gap_event, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGW(TAG, "connect : %d", rc);
        s.pending = false;
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t tama_ble_send(uint32_t peer_id, const tama_msg_t *m,
                        uint32_t timeout_ms)
{
    if (!s.started || m == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    link_t *l = link_find_peer(peer_id);

    /*
     * On n'ecrit JAMAIS sur un lien entrant : l'autre montre ne s'abonne pas a
     * notre caracteristique TX, donc une notification y est refusee (et le lien
     * est en train d'etre coupe par l'autre, ce qui rendait la suite fragile).
     * On coupe et on repart en client : la connexion neuve ecrit dans RX, sens
     * qui marche toujours.
     */
    if (l != NULL && !l->central) {
        ESP_LOGI(TAG, "envoi %s : lien entrant, on repart en client",
                 tama_msg_name(m->type));
        tama_ble_close(peer_id);
        vTaskDelay(pdMS_TO_TICKS(150));
        l = NULL;
    }

    if (l == NULL || !l->ready) {
        xSemaphoreTake(s.ready_sem, 0);   /* vide un eventuel jeton ancien */
        const esp_err_t err = connect_peer(peer_id);
        if (err != ESP_OK) {
            return err;
        }
        if (xSemaphoreTake(s.ready_sem, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
            ESP_LOGW(TAG, "pas de lien avec %08X", (unsigned)peer_id);
            return ESP_ERR_TIMEOUT;
        }
        l = link_find_peer(peer_id);
        if (l == NULL || !l->ready) {
            return ESP_FAIL;
        }
    }
    return send_on_link(l, m);
}

void tama_ble_close(uint32_t peer_id)
{
    link_t *l = link_find_peer(peer_id);
    if (l == NULL) {
        return;
    }
    const uint16_t conn = l->conn;
    ESP_LOGI(TAG, "fermeture du lien %08X (conn %u)", (unsigned)peer_id, conn);
    ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);

    /* La liberation se fait dans l'evenement DISCONNECT : on l'attend, sinon
     * l'envoi suivant retrouverait le meme lien et retenterait la notification
     * qui vient justement d'echouer. */
    for (int i = 0; i < 50 && link_find_peer(peer_id) != NULL; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
