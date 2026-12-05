#pragma once

#include "lvgl.h"
#include "esp_brookesia.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "tama_ble.h"
#include "tama_core.h"
#include "tama_msg.h"

/*
 * AppTamagoshi - le compagnon virtuel, 7eme application du lanceur.
 *
 * Trois pages : accueil (le pet, les six actions), reseau WiFi, bebe.
 * Le transport est BLE (NimBLE) : chaque montre advertise, scanne a la
 * demande, et ouvre une connexion GATT pour parler. La logique metier est
 * dans tama_core.c (testee sur l'ordinateur), la sauvegarde dans tama_store.c
 * (NVS versionnee), le protocole dans tama_msg.c (72 octets par message).
 *
 * Threads : LVGL ne touche jamais au BLE. Les callbacks NimBLE empilent dans
 * des files FreeRTOS ; une tache de travail traite le protocole, et un timer
 * LVGL de 100 ms vide la file d'evenements d'interface.
 */
class AppTamagoshi : public ESP_Brookesia_PhoneApp {
public:
    AppTamagoshi();
    ~AppTamagoshi() override;

    bool init(void) override;
    bool run(void) override;
    bool back(void) override;
    bool pause(void) override;
    bool resume(void) override;

private:
    /* ---- pages ---------------------------------------------------- */
    enum { PAGE_HOME = 0, PAGE_NET, PAGE_BABY, PAGE_HIDE };
    enum { GLYPH_NET = 0, GLYPH_FIND, GLYPH_MARRY, GLYPH_FIGHT,
           GLYPH_DIVORCE, GLYPH_BABY, GLYPH_BACK, GLYPH_HIDE = 8 };

    struct Cmd {
        uint8_t  op;
        uint32_t peer;
        /* Deux arguments libres : heure du pouvoir et bebe concerne. */
        uint32_t a;
        uint32_t b;
        /* Pour OP_POWER : le caractere et le genome du bebe, figes au moment
           du tir (le terroriste disparait en explosant). */
        uint8_t  kind;
        uint8_t  genome[TAMA_GENOME_LEN];
    };
    enum { OP_NONE = 0, OP_BLE_ON, OP_SCAN_ON, OP_SCAN_OFF, OP_MARRY, OP_FIGHT,
           OP_DIVORCE, OP_BABY, OP_POWER };

    struct UiEvt {
        uint8_t  kind;
        uint32_t a;
        int32_t  b;
        int32_t  c;
        char     text[64];
    };

    struct MsgItem {
        tama_msg_t m;
        uint32_t   peer;
    };
    enum { UI_REFRESH = 0, UI_TOAST, UI_PEER, UI_BUSY, UI_OVERLAY, UI_OV_HIDE,
           UI_POWER, UI_POWER_FAR };

    /*
     * Surcouche animee : une seule carte pour toutes les actions (mariage,
     * combat, divorce). Chaque montre joue SA propre animation, compilee dans
     * le firmware ; 0, 1 ou 2 boutons selon l'etape.
     */
    enum {
        OV_MARRY_WAIT = 0,   /* ma demande part, j'attends la reponse  */
        OV_MARRY_REQ,        /* l'autre me demande en mariage          */
        OV_MARRY_OK,         /* c'est fait                             */
        OV_MARRY_NO,         /* refuse, ou personne n'a repondu        */
        OV_FIGHT_WAIT,       /* mon defi part                          */
        OV_FIGHT_REQ,        /* l'autre me defie                       */
        OV_FIGHT_RES,        /* resultat du combat                     */
        OV_FIGHT_NO,         /* defi refuse, ou personne n'a repondu   */
        OV_DIVORCE,          /* divorce, des deux cotes                */
        OV_BABY,             /* un bebe vient de naitre                */
        OV_BABY_CARD,        /* fiche d'un bebe : caractere, PV, pouvoir */
        OV_POWER_ASK,        /* confirmer une attaque (piranha, terro) */
        OV_POWER_RUN,        /* le pouvoir part : animation + bilan    */
        OV_POWER_MIRROR,     /* le pouvoir de l'autre montre, vu d'ici */
    };

    /* ---- construction --------------------------------------------- */
    void build(void);
    void build_home(void);
    void build_net(void);
    void build_baby(void);
    /* Jeu « cache-cache » : une page a part, facultative. */
    void build_hide(void);
    void hide_enter(void);
    void hide_leave(void);
    void hide_tick(void);
    void beep_ensure(void);
    static void beep_task(void *arg);
    void build_discovery(void);
    void build_overlay(void);
    /* Affiche la surcouche ; result sert au verdict du combat. */
    void show_overlay(int mode, const char *msg, int result);
    void hide_overlay(void);
    /* Differe l'affichage sur la tache d'interface (appelable du worker). */
    void post_overlay(int mode, const char *msg, int result);
    void post_overlay_hide(void);
    /* Affiche l'animation de divorce ; notify = prevenir l'autre montre. */
    void show_divorce(bool notify);
    void rebuild_peer_list(void);
    void show_page(int page);
    void refresh_home(void);
    void refresh_net(void);
    void refresh_baby(void);
    /* Ne touche qu'aux textes de la grossesse : appele une fois par seconde,
       sans reconstruire la page (une reconstruction par seconde faisait
       disparaitre les objets sous le doigt). */
    void update_pregnancy_ui(void);
    /* Verifie l'echeance. Retourne 1 si un bebe vient de naitre.
       Appelable hors de la tache d'interface (ecrit l'etat). */
    int  tick_pregnancy(void);
    /* Affiche l'arrivee du dernier ne (tache d'interface seulement). */
    void show_birth(void);
    /* Fiche d'un bebe et declenchement de son pouvoir. */
    void show_baby_card(uint32_t baby_id);
    void fire_power(uint32_t baby_id);
    void show_power_result(uint32_t baby_id, const tama_power_t *r);
    /* Le meme pouvoir, mais lance par l'autre montre : on le montre sans
       toucher a notre collection (elle n'a pas ces bebes-la). */
    void show_power_mirror(int kind, uint32_t at);
    /* Fait avancer l'effet en cours (piranha) ; retourne 1 si l'etat a bouge. */
    int  tick_power(void);
    /* Petites animations dessinees (un dessin par pouvoir). */
    void fx_play(int kind, uint32_t color);
    void fx_stop(void);
    /* Habille une vignette de la collection : respiration, halo d'aura,
       tremblement de la victime, onde d'un pouvoir qui part. */
    void decorate_cell(lv_obj_t *cell, lv_obj_t *face, int index);
    /* Nom qu'une montre voisine annonce en ce moment, ou nullptr si elle
       n'a pas encore ete entendue. */
    const char *peer_live_name(uint32_t id) const;
    /* Nom a afficher pour une montre : celui qu'elle annonce, sinon celui
       retenu en memoire, sinon une formule neutre. */
    const char *peer_label(uint32_t id) const;

    /* ---- pet et decor --------------------------------------------- */
    void place_pet(lv_obj_t *parent, int size, int x, int y, lv_obj_t **out);
    void tint_pet(lv_obj_t *gif, uint32_t color, lv_opa_t opa);

    /* ---- evenements d'interface ----------------------------------- */
    void on_icon(int glyph);
    void toast(const char *text);
    void post_toast(const char *text);
    /* Demande un rafraichissement complet depuis la tache de travail (l'etat
       a change : grossesse, collection, bebe vole). */
    void post_refresh(void);
    void refresh_all(void);

    /* ---- reseau ---------------------------------------------------- */
    void net_scan(void);
    void net_choose(int index);
    void net_connect(const char *ssid, const char *pass);
    void net_save_hash(void);

#ifdef XZ_TAMATAP
    /* Banc : envoie un CLICKED a une icone, exactement comme un doigt,
       pour verifier que le cablage des evenements repond. */
    void debug_tap(int glyph);
    static void debug_tap0_cb(lv_timer_t *t);
    static void debug_tap_back_cb(lv_timer_t *t);
#endif

#ifdef XZ_TAMABENCH
    /* Banc complet : les six icones et le compagnon, l'un apres l'autre. */
    void debug_tap(int glyph);
    static void bench_cb(lv_timer_t *t);
#endif

#ifdef XZ_HITPROBE
    /* Banc : pour un point donne, dit quel objet le doigt atteindrait
       reellement (enfants decoratifs compris). */
    void probe_at(int x, int y, const char *what);
    static void probe_cb(lv_timer_t *t);
#endif

#ifdef TAMA_SELFTEST
    /* Autotest : lance l'action « Marier » tout seul, sans doigt, pour
       reproduire un plantage avec le journal branche. */
    void selftest_tick(void);
#endif

    /* ---- travail de fond ------------------------------------------ */
    static void worker_entry(void *arg);
    void worker_loop(void);
    void post_cmd(uint8_t op, uint32_t peer);
    /* Commande avec deux arguments : le pouvoir parti, et son heure. */
    void post_power_cmd(uint32_t peer, uint32_t baby, uint32_t at);
    void do_power(uint32_t peer, uint32_t baby, uint32_t at, uint8_t kind,
                  const uint8_t *genome);
    void do_discover(bool on);
    void do_marry(uint32_t peer);
    void do_fight(uint32_t peer);
    void do_divorce(uint32_t peer);
    void do_baby(uint32_t peer);
    void do_steal(uint32_t peer, uint32_t baby_id);
    void handle_msg(const tama_msg_t *m, uint32_t peer);
    void handle_fight_result(uint32_t peer, const tama_msg_t *peer_msg,
                             uint32_t nonce_self, uint32_t nonce_peer,
                             uint32_t id_init, uint32_t id_resp);
    bool wait_reply(uint32_t peer, uint8_t type, tama_msg_t *out,
                    uint32_t timeout_ms);
    /* Envoie, et si le lien du moment ne laisse pas passer le message
       (notification refusee), renoue en client et reessaie : l'ecriture, elle,
       arrive toujours. */
    esp_err_t send_msg(uint32_t peer, const tama_msg_t *m);
    void fill_pet(tama_msg_t *m, uint8_t type);
    void peer_pet_from(const tama_msg_t *m, tama_pet_t *out) const;

    /* ---- callbacks statiques -------------------------------------- */
    static void on_peer_cb(const tama_peer_t *p, void *ctx);
    static void on_msg_cb(const tama_msg_t *m, uint32_t peer_id, void *ctx);
    static void on_tick(lv_timer_t *t);
    static void on_anim(lv_timer_t *t);
    static void on_ui_drain(AppTamagoshi *self);
    static void on_icon_cb(lv_event_t *e);
    static void on_pet_cb(lv_event_t *e);
    static void on_back_cb(lv_event_t *e);
    static void on_peer_row_cb(lv_event_t *e);
    static void on_overlay_yes(lv_event_t *e);
    static void on_overlay_no(lv_event_t *e);
    static void on_baby_cb(lv_event_t *e);
    static void on_net_row_cb(lv_event_t *e);
    static void on_net_scan_cb(lv_event_t *e);
    static void on_kb_ready(lv_event_t *e);
    static void on_kb_cancel(lv_event_t *e);

    /* ---- etat ------------------------------------------------------ */
    tama_state_t _st;
    bool  _inited = false;
    bool  _built = false;
    bool  _running = false;
    bool  _closing = false;
    bool  _ble_on = false;
    int   _page = PAGE_HOME;
    int   _scr_h = 502;          /* hauteur utile, mesuree a l'ouverture */
    uint32_t _selected = 0;
    bool  _busy = false;
    char  _busy_text[40] = {0};
    uint32_t _seq = 1;
    uint32_t _net_list_rev = 0;

    /* UI accueil */
    lv_obj_t *_root = nullptr;
    lv_obj_t *_home = nullptr;
    lv_obj_t *_net = nullptr;
    lv_obj_t *_baby = nullptr;
    lv_obj_t *_pet = nullptr;
    int       _frame = 0;
    lv_obj_t *_lbl_name = nullptr;
    lv_obj_t *_lbl_status = nullptr;
    lv_obj_t *_lbl_memory = nullptr;
    lv_obj_t *_toast = nullptr;
    int64_t _toast_until = 0;

    /* page reseau */
    lv_obj_t *_net_body = nullptr;
    lv_obj_t *_net_status = nullptr;
    lv_obj_t *_net_list = nullptr;
    lv_obj_t *_net_kb = nullptr;
    lv_obj_t *_net_ta = nullptr;
    char  _net_ssid[33] = {0};
    char  _net_pass[65] = {0};
    char  _net_ssids[12][33] = {};
    int   _net_count = 0;

    /* page bebe : la collection */
    lv_obj_t *_baby_body = nullptr;
    lv_obj_t *_baby_count = nullptr;
    lv_obj_t *_preg_lbl = nullptr;
    lv_obj_t *_preg_bar = nullptr;
    lv_obj_t *_preg_sub = nullptr;
    bool      _birth_pending = false;   /* ne hors session : a montrer */
    uint32_t  _preg_tick_ms = 0;        /* dernier rafraichissement 1 Hz */
    char      _preg_txt[48] = {0};      /* dernier compte a rebours affiche */

    /* cache-cache : le jeu de piste au signal */
    lv_obj_t *_hide = nullptr;
    lv_obj_t *_hide_dist = nullptr;
    lv_obj_t *_hide_state = nullptr;
    lv_obj_t *_hide_bar = nullptr;
    lv_obj_t *_hide_dbm = nullptr;
    lv_obj_t *_hide_hint = nullptr;
    bool      _hide_found = false;
    bool      _hide_have = false;
    float     _hide_rssi = 0.0f;
    uint32_t  _hide_near_ms = 0;
    uint32_t  _hide_ui_ms = 0;
    uint32_t  _hide_log_ms = 0;
    volatile bool _beep_run = false;
    volatile int  _beep_period = 0;
    TaskHandle_t  _beep_task = nullptr;

    /* decouverte */
    lv_obj_t *_disc = nullptr;
    lv_obj_t *_disc_list = nullptr;
    lv_obj_t *_disc_hint = nullptr;

    /* surcouche animee (mariage, combat, divorce) */
    lv_obj_t *_ov = nullptr;
    lv_obj_t *_ov_card = nullptr;
    lv_obj_t *_ov_title = nullptr;
    lv_obj_t *_ov_img = nullptr;
    /* Silhouette du nouveau-ne : la carte « Naissance ! » montre le bebe
       lui-meme (sa forme, sa teinte), pas l'animation du compagnon. */
    lv_obj_t *_ov_baby = nullptr;
    lv_obj_t *_ov_big = nullptr;
    lv_obj_t *_ov_msg = nullptr;
    /* Ligne du milieu : « piranha - 24 / 30 PV » sur la fiche d'un bebe. */
    lv_obj_t *_ov_sub = nullptr;
    /* Zone des petites animations de pouvoir (150x150, dessinee au trait). */
    lv_obj_t *_fx = nullptr;
    int       _fx_kind = 0;
    uint32_t  _sel_baby = 0;        /* bebe dont la fiche est ouverte */
    uint8_t   _power_kind = 0;      /* caractere en cours d'animation */
    bool      _wave = false;        /* une onde doit traverser la collection */
    /* Pouvoir venu de l'autre montre : son auteur et l'heure du tir, pour
       que le compte a rebours colle a celui de l'emetteur. */
    char      _far_name[13] = {0};
    uint32_t  _far_at = 0;
    /* Le bébé qui vient de tirer, figé avant le tir : le terroriste meurt en
       explosant, et sa fiche disparaît de la collection — on ne peut donc
       plus la relire au moment d'envoyer le message. */
    uint8_t   _power_genome[TAMA_GENOME_LEN] = {0};
    lv_obj_t *_ov_yes = nullptr;
    lv_obj_t *_ov_yes_lbl = nullptr;
    lv_obj_t *_ov_no = nullptr;
    lv_obj_t *_ov_no_lbl = nullptr;
    int       _ov_mode = 0;
    int       _ov_frame = 0;
    int       _ov_count = 0;
    const lv_image_dsc_t *_ov_frames = nullptr;

    /* files et tache */
    QueueHandle_t _cmd_q = nullptr;
    QueueHandle_t _msg_q = nullptr;
    QueueHandle_t _ui_q = nullptr;
    TaskHandle_t  _worker = nullptr;
    TaskHandle_t  _lvgl_task = nullptr;
    SemaphoreHandle_t _confirm_sem = nullptr;
    bool _confirm_ok = false;

    tama_peer_t _peers[8];
    int _peer_count = 0;
    uint32_t _last_scan_ms = 0;

    /*
     * La liste des partenaires se reconstruit a chaque nouveau pair. Pendant
     * qu'un doigt est pose sur une ligne, on ne detruit rien : la ligne visee
     * disparaitrait sous le doigt et LVGL rendrait la main a un objet efface.
     * On retient la demande et on la sert au relachement.
     */
    bool _row_down = false;
    bool _peer_dirty = false;

    /* Autotest : la fenetre d'ecoute des reponses ne s'arrete pas faute
       d'application ouverte. Faux en temps normal. */
    bool _no_ui = false;

    /*
     * L'attente d'une reponse peut durer : « Fermer » sur la carte d'attente,
     * un appui sur Chercher ou sur Divorcer l'interrompent tout de suite.
     * _abort_wait demande l'arret ; _aborted retient que c'est l'utilisateur
     * qui a coupe (pour ne pas afficher « Pas de reponse »).
     */
    volatile bool _abort_wait = false;
    bool _aborted = false;

    /*
     * Reponse memorisee pour chaque type de demande. Si le message revient
     * (une demande renvoyee faute de reponse), on renvoie la MEME reponse sans
     * redemander a l'utilisateur — et sans recompter un combat.
     * 0 = mariage, 1 = combat.
     */
    struct Cached {
        bool       valid;
        uint32_t   peer;
        uint32_t   seq;
        int64_t    until;
        tama_msg_t ack;
    };
    Cached _cache[2] = {};

    lv_timer_t *_tick = nullptr;
    lv_timer_t *_anim = nullptr;
};
