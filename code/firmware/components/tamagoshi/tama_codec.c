#include "tama_codec.h"

#include <string.h>

static const uint8_t k_magic[4] = {'T', 'M', 'S', 'V'};

typedef struct {
    uint8_t *buf;
    size_t   cap;
    size_t   at;
    int      err;
} wr_t;

typedef struct {
    const uint8_t *buf;
    size_t         len;
    size_t         at;
    int            err;
} rd_t;

static void w_u8(wr_t *w, uint8_t v)
{
    if (w->err || w->at + 1 > w->cap) { w->err = 1; return; }
    w->buf[w->at++] = v;
}

static void w_u16(wr_t *w, uint16_t v)
{
    w_u8(w, (uint8_t)(v & 0xFFu));
    w_u8(w, (uint8_t)(v >> 8));
}

static void w_u32(wr_t *w, uint32_t v)
{
    w_u8(w, (uint8_t)(v & 0xFFu));
    w_u8(w, (uint8_t)((v >> 8) & 0xFFu));
    w_u8(w, (uint8_t)((v >> 16) & 0xFFu));
    w_u8(w, (uint8_t)((v >> 24) & 0xFFu));
}

static void w_str(wr_t *w, const char *s, size_t max)
{
    size_t n = 0;
    while (n < max && s[n] != '\0') {
        n++;
    }
    w_u8(w, (uint8_t)n);
    for (size_t i = 0; i < n; i++) {
        w_u8(w, (uint8_t)s[i]);
    }
}

static uint8_t r_u8(rd_t *r)
{
    if (r->err || r->at + 1 > r->len) { r->err = 1; return 0; }
    return r->buf[r->at++];
}

static uint16_t r_u16(rd_t *r)
{
    uint16_t a = r_u8(r);
    uint16_t b = r_u8(r);
    return (uint16_t)(a | (b << 8));
}

static uint32_t r_u32(rd_t *r)
{
    uint32_t a = r_u8(r);
    uint32_t b = r_u8(r);
    uint32_t c = r_u8(r);
    uint32_t d = r_u8(r);
    return a | (b << 8) | (c << 16) | (d << 24);
}

/* Consomme exactement n octets quoi qu'il arrive, et tronque la copie. */
static void r_str_exact(rd_t *r, char *dst, size_t max)
{
    uint8_t n = r_u8(r);
    uint8_t keep = (n < max - 1) ? n : (uint8_t)(max - 1);
    for (uint8_t i = 0; i < n; i++) {
        uint8_t c = r_u8(r);
        if (i < keep) {
            dst[i] = (char)c;
        }
    }
    dst[keep] = '\0';
}

/* ------------------------------------------------------------------ */
static void w_pet(wr_t *w, const tama_pet_t *p)
{
    w_u32(w, p->id);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        w_u8(w, p->genome[i]);
    }
    w_u8(w, p->generation);
    w_u8(w, p->stage);
    w_u16(w, p->birthday);
    w_u8(w, p->hunger);
    w_u8(w, p->joy);
    w_str(w, p->name, sizeof(p->name));
}

static void r_pet(rd_t *r, tama_pet_t *p)
{
    memset(p, 0, sizeof(*p));
    p->id = r_u32(r);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        p->genome[i] = r_u8(r);
    }
    p->generation = r_u8(r);
    p->stage = r_u8(r);
    p->birthday = r_u16(r);
    p->hunger = r_u8(r);
    p->joy = r_u8(r);
    r_str_exact(r, p->name, sizeof(p->name));
}

static void w_baby(wr_t *w, const tama_baby_t *b)
{
    w_u32(w, b->id);
    w_u32(w, b->owner);
    w_u32(w, b->parent_a);
    w_u32(w, b->parent_b);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        w_u8(w, b->genome[i]);
    }
    w_u8(w, b->generation);
    w_u16(w, b->birthday);
    w_str(w, b->name, sizeof(b->name));
    w_u8(w, b->present);
    w_u8(w, b->color);
    w_u8(w, b->shape);
    w_u8(w, b->perso);
    w_u8(w, b->hp);
    w_u8(w, b->used);
}

/* look : 0 = ni teinte ni silhouette (v1/v2), 1 = teinte seule (v3),
   2 = teinte et silhouette (v4), 3 = avec caractere et points de vie (v5). */
static void r_baby(rd_t *r, tama_baby_t *b, int look)
{
    memset(b, 0, sizeof(*b));
    b->id = r_u32(r);
    b->owner = r_u32(r);
    b->parent_a = r_u32(r);
    b->parent_b = r_u32(r);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        b->genome[i] = r_u8(r);
    }
    b->generation = r_u8(r);
    b->birthday = r_u16(r);
    r_str_exact(r, b->name, sizeof(b->name));
    b->present = r_u8(r);
    b->color = (look >= 1) ? r_u8(r) : 0;
    b->shape = (look >= 2) ? r_u8(r) : 0;
    if (look >= 3) {
        b->perso = r_u8(r);
        b->hp = r_u8(r);
        b->used = r_u8(r);
    }
}

static void w_bond(wr_t *w, const tama_bond_t *b)
{
    w_u32(w, b->id);
    for (int i = 0; i < 6; i++) {
        w_u8(w, b->mac[i]);
    }
    w_str(w, b->name, sizeof(b->name));
    w_u8(w, b->state);
    w_u32(w, b->since);
    w_u32(w, b->baby_id);
    w_u16(w, b->fights);
    w_u16(w, b->wins);
}

static void r_bond(rd_t *r, tama_bond_t *b)
{
    memset(b, 0, sizeof(*b));
    b->id = r_u32(r);
    for (int i = 0; i < 6; i++) {
        b->mac[i] = r_u8(r);
    }
    r_str_exact(r, b->name, sizeof(b->name));
    b->state = r_u8(r);
    b->since = r_u32(r);
    b->baby_id = r_u32(r);
    b->fights = r_u16(r);
    b->wins = r_u16(r);
}

/* ------------------------------------------------------------------ */
int tama_codec_pack(const tama_state_t *s, uint8_t *buf, size_t cap)
{
    if (s == NULL || buf == NULL || cap < 64) {
        return -1;
    }

    wr_t w = {.buf = buf, .cap = cap, .at = 0, .err = 0};
    for (int i = 0; i < 4; i++) {
        w_u8(&w, k_magic[i]);
    }
    w_u16(&w, TAMA_SAVE_VERSION);

    /* Longueur (2 o) et CRC (4 o) remplis a la fin : 12 octets d'en-tete. */
    w.at += 2;
    w.at += 4;

    const size_t payload_start = w.at;

    w_u32(&w, s->device_id);
    w_str(&w, s->device_name, sizeof(s->device_name));
    w_u32(&w, s->net_hash);
    w_pet(&w, &s->pet);

    /* v3 : la collection remplace le bebe unique. Une sauvegarde v1/v2 tient
       exactement un bebe a cet endroit (voir la lecture). */
    const uint8_t nbaby = (s->baby_count > TAMA_BABY_SLOTS)
                              ? (uint8_t)TAMA_BABY_SLOTS
                              : s->baby_count;
    w_u8(&w, nbaby);
    for (int i = 0; i < (int)nbaby; i++) {
        w_baby(&w, &s->babies[i]);
    }

    w_u8(&w, s->bond_count);
    for (int i = 0; i < (int)s->bond_count && i < TAMA_BOND_SLOTS; i++) {
        w_bond(&w, &s->bonds[i]);
    }
    w_u8(&w, (uint8_t)s->active);
    w_u32(&w, s->save_seq);
    w_u32(&w, s->born_count);
    w_u32(&w, s->fight_count);
    w_u32(&w, s->marry_count);
    w_u32(&w, s->divorce_count);
    w_u32(&w, s->steal_count);
    w_u8(&w, s->log_head);
    w_u8(&w, s->log_count);
    for (int i = 0; i < TAMA_LOG_SLOTS; i++) {
        w_u32(&w, s->log[i].at);
        w_u8(&w, s->log[i].kind);
        w_u32(&w, s->log[i].partner);
        w_u32(&w, s->log[i].arg);
    }

    /* v2 : dernier partenaire choisi, en fin de charge. Une sauvegarde v1
       s'arrete avant, et se relit donc sans le champ. */
    w_u32(&w, s->last_peer);
    w_str(&w, s->last_peer_name, sizeof(s->last_peer_name));

    /* v3 : grossesse en cours, apres tout le reste pour que les sauvegardes
       v1 et v2 se relisent en s'arretant avant. */
    w_u8(&w, s->preg.active);
    w_u32(&w, s->preg.started_at);
    w_u32(&w, s->preg.due_at);
    w_baby(&w, &s->preg.baby);

    /* v5 : l'effet en cours et la memoire des pouvoirs, en fin de charge pour
       que les sauvegardes v1 a v4 se relisent en s'arretant avant. */
    w_u8(&w, s->eff.kind);
    w_u32(&w, s->eff.author);
    w_u32(&w, s->eff.until);
    w_u32(&w, s->eff.next);
    w_u32(&w, s->power_seq);
    w_u32(&w, s->power_last);
    w_u32(&w, s->power_count);

    if (w.err) {
        return -1;
    }

    const size_t payload_len = w.at - payload_start;
    const uint32_t crc = tama_crc32(&buf[payload_start], payload_len);
    buf[4] = (uint8_t)(TAMA_SAVE_VERSION & 0xFFu);
    buf[5] = (uint8_t)(TAMA_SAVE_VERSION >> 8);
    buf[6] = (uint8_t)(payload_len & 0xFFu);
    buf[7] = (uint8_t)((payload_len >> 8) & 0xFFu);
    buf[8] = (uint8_t)(crc & 0xFFu);
    buf[9] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[10] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[11] = (uint8_t)((crc >> 24) & 0xFFu);
    return (int)w.at;
}

int tama_codec_version(const uint8_t *buf, size_t len)
{
    if (buf == NULL || len < 12 || memcmp(buf, k_magic, 4) != 0) {
        return -1;
    }
    return (int)(buf[4] | (buf[5] << 8));
}

int tama_codec_unpack(const uint8_t *buf, size_t len, tama_state_t *out)
{
    if (buf == NULL || out == NULL || len < 12 || memcmp(buf, k_magic, 4) != 0) {
        return -1;
    }
    const int version = buf[4] | (buf[5] << 8);
    if (version <= 0) {
        return -1;
    }
    if (version > TAMA_SAVE_VERSION) {
        return -2;   /* ecrit par un firmware plus recent : on ne devine pas */
    }
    const size_t payload_len = (size_t)(buf[6] | (buf[7] << 8));
    if (12 + payload_len > len) {
        return -1;
    }
    const uint32_t crc = (uint32_t)buf[8] | ((uint32_t)buf[9] << 8) |
                         ((uint32_t)buf[10] << 16) | ((uint32_t)buf[11] << 24);
    if (tama_crc32(&buf[12], payload_len) != crc) {
        return -1;
    }

    rd_t r = {.buf = buf + 12, .len = payload_len, .at = 0, .err = 0};
    memset(out, 0, sizeof(*out));
    out->schema = (uint8_t)version;
    out->device_id = r_u32(&r);
    r_str_exact(&r, out->device_name, sizeof(out->device_name));
    out->net_hash = r_u32(&r);
    r_pet(&r, &out->pet);
    if (version >= 3) {
        out->baby_count = r_u8(&r);
        if (out->baby_count > TAMA_BABY_SLOTS) {
            return -1;
        }
        for (int i = 0; i < (int)out->baby_count; i++) {
            r_baby(&r, &out->babies[i],
                   (version >= 5) ? 3 : ((version >= 4) ? 2 : 1));
            out->babies[i].present = 1;
        }
        if (version < 4) {
            /* v3 : les bebes ont une teinte mais pas de silhouette. On leur en
               donne une, dans l'ordre, en ne regardant que les bebes deja
               servis : c'est la meme regle qu'a la naissance. */
            const uint8_t total = out->baby_count;
            for (int i = 0; i < (int)total; i++) {
                out->baby_count = (uint8_t)i;
                out->babies[i].shape =
                    tama_baby_pick_shape(out, out->babies[i].genome);
            }
            out->baby_count = total;
        }
        if (version < 5) {
            /* v4 et avant : pas de caractere ni de points de vie. On tire le
               caractere du genome (comme a la naissance) et on rend tous les
               points de vie : un bebe d'avant n'a pas a arriver blesse. */
            for (int i = 0; i < (int)out->baby_count; i++) {
                out->babies[i].perso =
                    tama_baby_pick_perso(out->babies[i].genome);
                out->babies[i].hp = TAMA_BABY_HP;
                out->babies[i].used = 0;
            }
        }
    } else {
        /* v1/v2 : un bebe unique, sans teinte. On le verse dans la
           collection et on lui donne une teinte et une silhouette, comme s'il
           venait de naitre avec ce firmware. */
        tama_baby_t one;
        r_baby(&r, &one, 0);
        if (one.present && one.id != 0) {
            out->babies[0] = one;
            out->babies[0].present = 1;
            out->baby_count = 0;
            out->babies[0].color =
                tama_baby_pick_color(out, out->babies[0].genome);
            out->babies[0].shape =
                tama_baby_pick_shape(out, out->babies[0].genome);
            out->babies[0].perso =
                tama_baby_pick_perso(out->babies[0].genome);
            out->babies[0].hp = TAMA_BABY_HP;
            out->babies[0].used = 0;
            out->baby_count = 1;
        }
    }
    out->bond_count = r_u8(&r);
    if (out->bond_count > TAMA_BOND_SLOTS) {
        return -1;
    }
    for (int i = 0; i < (int)out->bond_count; i++) {
        r_bond(&r, &out->bonds[i]);
    }
    out->active = (int8_t)r_u8(&r);
    out->save_seq = r_u32(&r);
    out->born_count = r_u32(&r);
    out->fight_count = r_u32(&r);
    out->marry_count = r_u32(&r);
    out->divorce_count = r_u32(&r);
    out->steal_count = r_u32(&r);
    out->log_head = r_u8(&r);
    out->log_count = r_u8(&r);
    if (out->log_count > TAMA_LOG_SLOTS || out->log_head >= TAMA_LOG_SLOTS) {
        return -1;
    }
    for (int i = 0; i < TAMA_LOG_SLOTS; i++) {
        out->log[i].at = r_u32(&r);
        out->log[i].kind = r_u8(&r);
        out->log[i].partner = r_u32(&r);
        out->log[i].arg = r_u32(&r);
    }

    /* v2 : le dernier partenaire choisi n'existe pas dans une sauvegarde v1
       (elle s'arrete juste avant). */
    out->last_peer = 0;
    out->last_peer_name[0] = '\0';
    if (version >= 2) {
        out->last_peer = r_u32(&r);
        r_str_exact(&r, out->last_peer_name, sizeof(out->last_peer_name));
    }

    /* v3 : la grossesse en cours, apres tout le reste. */
    memset(&out->preg, 0, sizeof(out->preg));
    if (version >= 3) {
        out->preg.active = r_u8(&r);
        out->preg.started_at = r_u32(&r);
        out->preg.due_at = r_u32(&r);
        r_baby(&r, &out->preg.baby,
               (version >= 5) ? 3 : ((version >= 4) ? 2 : 1));
        if (version < 4 && out->preg.active) {
            /* Le bebe a naitre a droit a sa silhouette des maintenant : c'est
               elle qu'on voit dans l'oeuf, et elle ne changera plus. */
            out->preg.baby.shape =
                tama_baby_pick_shape(out, out->preg.baby.genome);
        }
        if (version < 5 && out->preg.active) {
            /* Son caractere aussi est deja tire : il attend dans l'oeuf. */
            out->preg.baby.perso =
                tama_baby_pick_perso(out->preg.baby.genome);
            out->preg.baby.hp = TAMA_BABY_HP;
            out->preg.baby.used = 0;
        }
        if (!out->preg.active) {
            memset(&out->preg, 0, sizeof(out->preg));
        }
    }

    /* v5 : l'effet en cours, tout a la fin. */
    if (version >= 5) {
        out->eff.kind = r_u8(&r);
        out->eff.author = r_u32(&r);
        out->eff.until = r_u32(&r);
        out->eff.next = r_u32(&r);
        out->power_seq = r_u32(&r);
        out->power_last = r_u32(&r);
        out->power_count = r_u32(&r);
    }

    if (r.err) {
        return -1;
    }

    /* Migration : la v1 est la premiere version, rien a convertir. */
    out->schema = TAMA_SAVE_VERSION;

    /* Coherence minimale : un index actif hors bornes retombe a -1. */
    if (out->active < -1 || out->active >= (int)out->bond_count) {
        out->active = -1;
    }
    if (out->bond_count > TAMA_BOND_SLOTS) {
        out->bond_count = TAMA_BOND_SLOTS;
    }
    /* Un effet sans bebe auteur vivant ne veut rien dire : on l'oublie. */
    if (out->eff.kind != 0 && tama_baby_find(out, out->eff.author) < 0) {
        memset(&out->eff, 0, sizeof(out->eff));
    }
    return 0;
}
