/*
 * Tests du coeur du Tamagoshi, compiles et executes sur l'ordinateur.
 * Aucun ESP-IDF ici : on verifie la logique avant de la mettre sur la montre.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "tama_codec.h"
#include "tama_core.h"
#include "tama_msg.h"

static int g_checks = 0;

#define CHECK(cond) do { \
    g_checks++; \
    if (!(cond)) { \
        printf("ECHEC ligne %d : %s\n", __LINE__, #cond); \
        return 1; \
    } \
} while (0)

static int test_default_and_pet(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x1234ABCDu, "Montre A");
    CHECK(s.schema == TAMA_SAVE_VERSION);
    CHECK(s.active == -1);
    CHECK(s.pet.id != 0);
    CHECK(s.pet.genome[0] != 0 || s.pet.genome[1] != 0);
    CHECK(s.pet.hunger == 80);

    uint16_t hp, atk, def, spd;
    tama_pet_stats(&s.pet, &hp, &atk, &def, &spd);
    CHECK(hp >= 30 && hp <= 140);
    CHECK(atk >= 4 && atk <= 40);
    CHECK(def >= 2 && def <= 30);
    CHECK(spd >= 3 && spd <= 30);

    char nm[TAMA_NAME_LEN];
    tama_make_device_name(nm, 0x1234ABCDu);
    CHECK(strcmp(nm, "TP-ABCD") == 0);
    return 0;
}

static int test_marriage_divorce_third(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x1001u, "A");
    CHECK(tama_can_marry(&s));
    CHECK(!tama_has_active_partner(&s));

    uint8_t mac[6] = {1, 2, 3, 4, 5, 6};
    tama_marry(&s, 0x2002u, "Mira", mac, 1000);
    CHECK(tama_has_active_partner(&s));
    CHECK(tama_is_married_to(&s, 0x2002u));
    CHECK(!tama_can_marry(&s));
    CHECK(tama_active_bond(&s)->state == TAMA_BOND_MARRIED);
    CHECK(s.marry_count == 1);

    tama_divorce(&s, 2000);
    CHECK(!tama_has_active_partner(&s));
    CHECK(tama_can_marry(&s));
    CHECK(s.active == -1);
    /* Le souvenir reste. */
    int idx = tama_bond_find(&s, 0x2002u);
    CHECK(idx >= 0);
    CHECK(s.bonds[idx].state == TAMA_BOND_DIVORCED);
    CHECK(s.divorce_count == 1);

    /* Une troisieme montre arrive : on peut l'epouser. */
    uint8_t mac3[6] = {9, 9, 9, 9, 9, 9};
    tama_marry(&s, 0x3003u, "Nori", mac3, 3000);
    CHECK(tama_is_married_to(&s, 0x3003u));
    CHECK(!tama_is_married_to(&s, 0x2002u));
    CHECK(s.bond_count == 2);
    return 0;
}

static int test_baby_shared_and_codec(void)
{
    tama_state_t a, b;
    tama_state_default(&a, 0xAAA1u, "A");
    tama_state_default(&b, 0xBBB2u, "B");

    tama_baby_t ba, bb;
    tama_baby_make(&ba, &a.pet, &b.pet, 0xDEADBEEFu, a.device_id);
    tama_baby_make(&bb, &a.pet, &b.pet, 0xDEADBEEFu, a.device_id);
    CHECK(ba.id == bb.id);
    CHECK(memcmp(ba.genome, bb.genome, TAMA_GENOME_LEN) == 0);
    CHECK(strcmp(ba.name, bb.name) == 0);
    CHECK(ba.owner == a.device_id);
    CHECK(ba.generation == (a.pet.generation > b.pet.generation ? a.pet.generation
                                                                : b.pet.generation) + 1);

    tama_baby_born(&a, &ba, 4000);
    CHECK(tama_has_baby(&a));
    CHECK(a.baby_count == 1);
    CHECK(tama_baby_last(&a) != NULL && tama_baby_last(&a)->id == ba.id);
    CHECK(a.born_count == 1);

    /* Le bebe voyage par la sauvegarde sans se deforme. */
    static uint8_t blob[TAMA_CODEC_MAX];
    int n = tama_codec_pack(&a, blob, sizeof(blob));
    CHECK(n > 0);
    tama_state_t r;
    CHECK(tama_codec_unpack(blob, (size_t)n, &r) == 0);
    CHECK(r.baby_count == 1);
    CHECK(tama_baby_last(&r) != NULL && tama_baby_last(&r)->id == ba.id);
    CHECK(memcmp(tama_baby_last(&r)->genome, ba.genome, TAMA_GENOME_LEN) == 0);
    CHECK(r.pet.id == a.pet.id);
    CHECK(r.device_id == a.device_id);
    CHECK(r.log_count == a.log_count);
    CHECK(r.save_seq == a.save_seq);

    /* Un octet corrompu est refuse. */
    blob[n / 2] ^= 0x5A;
    tama_state_t bad;
    CHECK(tama_codec_unpack(blob, (size_t)n, &bad) == -1);

    /* Une version future est refusee explicitement. */
    n = tama_codec_pack(&a, blob, sizeof(blob));
    blob[4] = (uint8_t)(TAMA_SAVE_VERSION + 1);
    CHECK(tama_codec_unpack(blob, (size_t)n, &bad) == -2);
    return 0;
}

static int test_partner_memory(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x3003u, "A");
    CHECK(s.last_peer == 0);
    CHECK(s.last_peer_name[0] == '\0');

    /* Le choix d'un partenaire est retenu, meme sans mariage. */
    tama_remember_peer(&s, 0x4004u, "jasi2");
    CHECK(s.last_peer == 0x4004u);
    CHECK(strcmp(s.last_peer_name, "jasi2") == 0);

    /* Ni zero ni soi-meme ne deviennent un partenaire. */
    tama_remember_peer(&s, 0, "personne");
    CHECK(s.last_peer == 0x4004u);
    tama_remember_peer(&s, s.device_id, "moi");
    CHECK(strcmp(s.last_peer_name, "jasi2") == 0);

    /* Le mariage retient aussi le conjoint. */
    uint8_t mac[6] = {9, 8, 7, 6, 5, 4};
    tama_marry(&s, 0x5005u, "Sushi", mac, 2000);
    CHECK(s.last_peer == 0x5005u);
    CHECK(strcmp(s.last_peer_name, "Sushi") == 0);

    /* Et tout cela survit a la mise en conserve (v3). */
    static uint8_t blob[TAMA_CODEC_MAX];
    const int n = tama_codec_pack(&s, blob, sizeof(blob));
    CHECK(n > 0);
    tama_state_t r;
    CHECK(tama_codec_unpack(blob, (size_t)n, &r) == 0);
    CHECK(r.last_peer == 0x5005u);
    CHECK(strcmp(r.last_peer_name, "Sushi") == 0);
    CHECK(tama_is_married_to(&r, 0x5005u));
    CHECK(tama_active_bond(&r) != NULL);
    CHECK(strcmp(tama_active_bond(&r)->name, "Sushi") == 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* relecture d'une sauvegarde v2 (ancien format, bebe unique)          */
/* ------------------------------------------------------------------ */
/*
 * Une montre deja installee garde une sauvegarde v2 : elle doit se relire
 * sans rien perdre. Le format v2 ne differe de la v3 que par deux endroits
 * (un bebe unique au lieu de la collection, pas de grossesse a la fin), donc
 * on le fabrique ici, champ par champ, pour verifier la relecture sur des
 * octets surs.
 */
typedef struct {
    uint8_t *b;
    size_t   at;
} v2w;

static void v2_u8(v2w *w, uint8_t v) { w->b[w->at++] = v; }
static void v2_u16(v2w *w, uint16_t v) { v2_u8(w, (uint8_t)(v & 0xFF)); v2_u8(w, (uint8_t)(v >> 8)); }
static void v2_u32(v2w *w, uint32_t v)
{
    v2_u8(w, (uint8_t)(v & 0xFF));
    v2_u8(w, (uint8_t)((v >> 8) & 0xFF));
    v2_u8(w, (uint8_t)((v >> 16) & 0xFF));
    v2_u8(w, (uint8_t)((v >> 24) & 0xFF));
}
static void v2_str(v2w *w, const char *s)
{
    size_t n = 0;
    while (n < TAMA_NAME_LEN && s[n] != '\0') {
        n++;
    }
    v2_u8(w, (uint8_t)n);
    for (size_t i = 0; i < n; i++) {
        v2_u8(w, (uint8_t)s[i]);
    }
}

static void v2_pet(v2w *w, const tama_pet_t *p)
{
    v2_u32(w, p->id);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        v2_u8(w, p->genome[i]);
    }
    v2_u8(w, p->generation);
    v2_u8(w, p->stage);
    v2_u16(w, p->birthday);
    v2_u8(w, p->hunger);
    v2_u8(w, p->joy);
    v2_str(w, p->name);
}

/* Bebe v2 : tout sauf la teinte, qui n'existait pas. */
static void v2_baby(v2w *w, const tama_baby_t *b)
{
    v2_u32(w, b->id);
    v2_u32(w, b->owner);
    v2_u32(w, b->parent_a);
    v2_u32(w, b->parent_b);
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        v2_u8(w, b->genome[i]);
    }
    v2_u8(w, b->generation);
    v2_u16(w, b->birthday);
    v2_str(w, b->name);
    v2_u8(w, b->present);
}

static size_t v2_make(const tama_state_t *s, const tama_baby_t *baby,
                      uint8_t *buf, size_t cap)
{
    if (cap < 128) {
        return 0;
    }
    for (int i = 0; i < 4; i++) {
        buf[i] = (uint8_t)"TMSV"[i];
    }
    v2w w = {.b = buf, .at = 12};
    v2_u32(&w, s->device_id);
    v2_str(&w, s->device_name);
    v2_u32(&w, s->net_hash);
    v2_pet(&w, &s->pet);
    v2_baby(&w, baby);
    v2_u8(&w, s->bond_count);
    for (int i = 0; i < (int)s->bond_count; i++) {
        const tama_bond_t *b = &s->bonds[i];
        v2_u32(&w, b->id);
        for (int k = 0; k < 6; k++) {
            v2_u8(&w, b->mac[k]);
        }
        v2_str(&w, b->name);
        v2_u8(&w, b->state);
        v2_u32(&w, b->since);
        v2_u32(&w, b->baby_id);
        v2_u16(&w, b->fights);
        v2_u16(&w, b->wins);
    }
    v2_u8(&w, (uint8_t)s->active);
    v2_u32(&w, s->save_seq);
    v2_u32(&w, s->born_count);
    v2_u32(&w, s->fight_count);
    v2_u32(&w, s->marry_count);
    v2_u32(&w, s->divorce_count);
    v2_u32(&w, s->steal_count);
    v2_u8(&w, s->log_head);
    v2_u8(&w, s->log_count);
    for (int i = 0; i < TAMA_LOG_SLOTS; i++) {
        v2_u32(&w, s->log[i].at);
        v2_u8(&w, s->log[i].kind);
        v2_u32(&w, s->log[i].partner);
        v2_u32(&w, s->log[i].arg);
    }
    v2_u32(&w, s->last_peer);
    v2_str(&w, s->last_peer_name);

    const size_t payload = w.at - 12;
    const uint32_t crc = tama_crc32(&buf[12], payload);
    buf[4] = 2;
    buf[5] = 0;
    buf[6] = (uint8_t)(payload & 0xFFu);
    buf[7] = (uint8_t)((payload >> 8) & 0xFFu);
    buf[8] = (uint8_t)(crc & 0xFFu);
    buf[9] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[10] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[11] = (uint8_t)((crc >> 24) & 0xFFu);
    return w.at;
}

static int test_v2_migration(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x2020u, "Vieux");
    uint8_t mac[6] = {9, 8, 7, 6, 5, 4};
    tama_marry(&s, 0x3030u, "Mira", mac, 1234);

    tama_pet_t other;
    tama_pet_new(&other, 0x4444u, 0, 1);
    tama_baby_t b;
    tama_baby_make(&b, &s.pet, &other, 0x5555u, s.device_id);

    static uint8_t buf[TAMA_CODEC_MAX];
    const size_t n = v2_make(&s, &b, buf, sizeof(buf));
    CHECK(n > 12);

    tama_state_t r;
    CHECK(tama_codec_unpack(buf, n, &r) == 0);
    CHECK(r.schema == TAMA_SAVE_VERSION);
    CHECK(r.device_id == s.device_id);
    CHECK(r.pet.id == s.pet.id);
    CHECK(tama_is_married_to(&r, 0x3030u));
    CHECK(tama_active_bond(&r) != NULL);
    CHECK(strcmp(tama_active_bond(&r)->name, "Mira") == 0);
    CHECK(r.last_peer == 0x3030u);
    CHECK(strcmp(r.last_peer_name, "Mira") == 0);
    /* Le bebe unique se retrouve dans la collection, avec une teinte. */
    CHECK(r.baby_count == 1);
    CHECK(tama_baby_last(&r) != NULL);
    CHECK(tama_baby_last(&r)->id == b.id);
    CHECK(memcmp(tama_baby_last(&r)->genome, b.genome, TAMA_GENOME_LEN) == 0);
    CHECK(strcmp(tama_baby_last(&r)->name, b.name) == 0);
    CHECK(tama_baby_last(&r)->color < TAMA_BABY_COLORS);
    /* Et pas de grossesse fantome. */
    CHECK(!tama_is_pregnant(&r));

    /* Une sauvegarde v2 sans bebe ne fabrique pas de bebe. */
    tama_baby_t none;
    memset(&none, 0, sizeof(none));
    const size_t n2 = v2_make(&s, &none, buf, sizeof(buf));
    CHECK(n2 > 12);
    tama_state_t r2;
    CHECK(tama_codec_unpack(buf, n2, &r2) == 0);
    CHECK(!tama_has_baby(&r2));
    CHECK(tama_is_married_to(&r2, 0x3030u));
    return 0;
}


/* Blob v3 : collection de bebes avec leur teinte (pas encore de silhouette)
   et grossesse en cours. Sert a verifier qu'une montre qui a deja une portee
   ne la perd pas en passant au firmware qui ajoute les silhouettes. */
static size_t v3_make(const tama_state_t *s, uint8_t *buf, size_t cap)
{
    if (cap < 128) {
        return 0;
    }
    for (int i = 0; i < 4; i++) {
        buf[i] = (uint8_t)"TMSV"[i];
    }
    v2w w = {.b = buf, .at = 12};
    v2_u32(&w, s->device_id);
    v2_str(&w, s->device_name);
    v2_u32(&w, s->net_hash);
    v2_pet(&w, &s->pet);
    v2_u8(&w, s->baby_count);
    for (int i = 0; i < (int)s->baby_count; i++) {
        v2_baby(&w, &s->babies[i]);        /* v3 = v2, plus la teinte a la fin */
        v2_u8(&w, s->babies[i].color);
    }
    v2_u8(&w, s->bond_count);
    for (int i = 0; i < (int)s->bond_count; i++) {
        const tama_bond_t *b = &s->bonds[i];
        v2_u32(&w, b->id);
        for (int k = 0; k < 6; k++) {
            v2_u8(&w, b->mac[k]);
        }
        v2_str(&w, b->name);
        v2_u8(&w, b->state);
        v2_u32(&w, b->since);
        v2_u32(&w, b->baby_id);
        v2_u16(&w, b->fights);
        v2_u16(&w, b->wins);
    }
    v2_u8(&w, (uint8_t)s->active);
    v2_u32(&w, s->save_seq);
    v2_u32(&w, s->born_count);
    v2_u32(&w, s->fight_count);
    v2_u32(&w, s->marry_count);
    v2_u32(&w, s->divorce_count);
    v2_u32(&w, s->steal_count);
    v2_u8(&w, s->log_head);
    v2_u8(&w, s->log_count);
    for (int i = 0; i < TAMA_LOG_SLOTS; i++) {
        v2_u32(&w, s->log[i].at);
        v2_u8(&w, s->log[i].kind);
        v2_u32(&w, s->log[i].partner);
        v2_u32(&w, s->log[i].arg);
    }
    v2_u32(&w, s->last_peer);
    v2_str(&w, s->last_peer_name);
    v2_u8(&w, s->preg.active);
    v2_u32(&w, s->preg.started_at);
    v2_u32(&w, s->preg.due_at);
    v2_baby(&w, &s->preg.baby);
    v2_u8(&w, s->preg.baby.color);

    const size_t payload = w.at - 12;
    const uint32_t crc = tama_crc32(&buf[12], payload);
    buf[4] = 3;
    buf[5] = 0;
    buf[6] = (uint8_t)(payload & 0xFFu);
    buf[7] = (uint8_t)((payload >> 8) & 0xFFu);
    buf[8] = (uint8_t)(crc & 0xFFu);
    buf[9] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[10] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[11] = (uint8_t)((crc >> 24) & 0xFFu);
    return w.at;
}

static int test_v3_migration(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x3A3Au, "Trois");
    uint8_t mac[6] = {2, 3, 4, 5, 6, 7};
    tama_marry(&s, 0x4B4Bu, "Nori", mac, 1234);

    tama_pet_t other;
    tama_pet_new(&other, 0x8EEu, 0, 1);
    for (int i = 0; i < 2; i++) {
        tama_baby_t b;
        tama_baby_make_sym(&b, &s.pet, &other, 0x3000u + (uint32_t)i,
                           s.device_id);
        CHECK(tama_expect_baby(&s, &b, 1000 + (uint32_t)i));
        CHECK(tama_pregnancy_update(&s, 1000 + (uint32_t)i + TAMA_GESTATION_S) ==
              1);
        s.babies[i].color = (uint8_t)(i + 3);   /* teintes choisies a la main */
    }
    tama_baby_t pending;
    tama_baby_make_sym(&pending, &s.pet, &other, 0x3F00u, s.device_id);
    CHECK(tama_expect_baby(&s, &pending, 5000));

    static uint8_t buf[TAMA_CODEC_MAX];
    const size_t n = v3_make(&s, buf, sizeof(buf));
    CHECK(n > 12);
    CHECK(tama_codec_version(buf, n) == 3);

    tama_state_t r;
    CHECK(tama_codec_unpack(buf, n, &r) == 0);
    CHECK(r.schema == TAMA_SAVE_VERSION);
    CHECK(r.baby_count == 2);
    /* Les teintes sont celles d'avant. */
    CHECK(r.babies[0].color == 3);
    CHECK(r.babies[1].color == 4);
    /* Les silhouettes sont attribuees a la relecture, et differentes. */
    CHECK(r.babies[0].shape < TAMA_BABY_SHAPES);
    CHECK(r.babies[1].shape < TAMA_BABY_SHAPES);
    CHECK(r.babies[0].shape != r.babies[1].shape);
    /* La grossesse survit, avec la silhouette du bebe a naitre. */
    CHECK(tama_is_pregnant(&r));
    CHECK(r.preg.baby.id == pending.id);
    CHECK(r.preg.baby.shape < TAMA_BABY_SHAPES);
    CHECK(r.preg.due_at == 5000 + TAMA_GESTATION_S);
    return 0;
}

/* Blob v4 : collection avec teinte et silhouette, mais sans caractere ni
   points de vie. Sert a verifier qu'une montre deja remplie de bebes ne perd
   rien en passant au firmware des personnalites. */
static size_t v4_make(const tama_state_t *s, uint8_t *buf, size_t cap)
{
    if (cap < 128) {
        return 0;
    }
    for (int i = 0; i < 4; i++) {
        buf[i] = (uint8_t)"TMSV"[i];
    }
    v2w w = {.b = buf, .at = 12};
    v2_u32(&w, s->device_id);
    v2_str(&w, s->device_name);
    v2_u32(&w, s->net_hash);
    v2_pet(&w, &s->pet);
    v2_u8(&w, s->baby_count);
    for (int i = 0; i < (int)s->baby_count; i++) {
        v2_baby(&w, &s->babies[i]);
        v2_u8(&w, s->babies[i].color);
        v2_u8(&w, s->babies[i].shape);
    }
    v2_u8(&w, s->bond_count);
    for (int i = 0; i < (int)s->bond_count; i++) {
        const tama_bond_t *b = &s->bonds[i];
        v2_u32(&w, b->id);
        for (int k = 0; k < 6; k++) {
            v2_u8(&w, b->mac[k]);
        }
        v2_str(&w, b->name);
        v2_u8(&w, b->state);
        v2_u32(&w, b->since);
        v2_u32(&w, b->baby_id);
        v2_u16(&w, b->fights);
        v2_u16(&w, b->wins);
    }
    v2_u8(&w, (uint8_t)s->active);
    v2_u32(&w, s->save_seq);
    v2_u32(&w, s->born_count);
    v2_u32(&w, s->fight_count);
    v2_u32(&w, s->marry_count);
    v2_u32(&w, s->divorce_count);
    v2_u32(&w, s->steal_count);
    v2_u8(&w, s->log_head);
    v2_u8(&w, s->log_count);
    for (int i = 0; i < TAMA_LOG_SLOTS; i++) {
        v2_u32(&w, s->log[i].at);
        v2_u8(&w, s->log[i].kind);
        v2_u32(&w, s->log[i].partner);
        v2_u32(&w, s->log[i].arg);
    }
    v2_u32(&w, s->last_peer);
    v2_str(&w, s->last_peer_name);
    v2_u8(&w, s->preg.active);
    v2_u32(&w, s->preg.started_at);
    v2_u32(&w, s->preg.due_at);
    v2_baby(&w, &s->preg.baby);
    v2_u8(&w, s->preg.baby.color);
    v2_u8(&w, s->preg.baby.shape);

    const size_t payload = w.at - 12;
    const uint32_t crc = tama_crc32(&buf[12], payload);
    buf[4] = 4;
    buf[5] = 0;
    buf[6] = (uint8_t)(payload & 0xFFu);
    buf[7] = (uint8_t)((payload >> 8) & 0xFFu);
    buf[8] = (uint8_t)(crc & 0xFFu);
    buf[9] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[10] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[11] = (uint8_t)((crc >> 24) & 0xFFu);
    return w.at;
}

static int test_v4_migration(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x4A4Au, "Quatre");
    uint8_t mac[6] = {1, 1, 2, 3, 5, 8};
    tama_marry(&s, 0x5B5Bu, "Yuki", mac, 1234);

    tama_pet_t other;
    tama_pet_new(&other, 0x9EEu, 0, 1);
    for (int i = 0; i < 2; i++) {
        tama_baby_t b;
        tama_baby_make_sym(&b, &s.pet, &other, 0x4100u + (uint32_t)i,
                           s.device_id);
        CHECK(tama_expect_baby(&s, &b, 2000));
        CHECK(tama_pregnancy_update(&s, 2000 + TAMA_GESTATION_S) == 1);
        s.babies[i].color = (uint8_t)(i + 2);
        s.babies[i].shape = (uint8_t)(i + 5);
        /* Le caractere et les PV existent deja dans la structure, mais une
           sauvegarde v4 ne les ecrit pas : la relecture doit les retrouver. */
        s.babies[i].perso = TAMA_PERSO_NONE;
        s.babies[i].hp = 1;
    }
    tama_baby_t pending;
    tama_baby_make_sym(&pending, &s.pet, &other, 0x4F00u, s.device_id);
    CHECK(tama_expect_baby(&s, &pending, 6000));
    s.preg.baby.shape = 7;      /* silhouette choisie a la main */

    static uint8_t buf[TAMA_CODEC_MAX];
    const size_t n = v4_make(&s, buf, sizeof(buf));
    CHECK(n > 12);
    CHECK(tama_codec_version(buf, n) == 4);

    tama_state_t r;
    CHECK(tama_codec_unpack(buf, n, &r) == 0);
    CHECK(r.baby_count == 2);
    CHECK(r.babies[0].color == 2 && r.babies[0].shape == 5);
    CHECK(r.babies[1].color == 3 && r.babies[1].shape == 6);
    /* Le caractere est tire du genome, comme a la naissance. */
    CHECK(r.babies[0].perso >= 1 && r.babies[0].perso <= TAMA_PERSO_COUNT);
    CHECK(r.babies[1].perso >= 1 && r.babies[1].perso <= TAMA_PERSO_COUNT);
    CHECK(r.babies[0].perso == tama_baby_pick_perso(r.babies[0].genome));
    /* Et tous les points de vie. */
    CHECK(r.babies[0].hp == TAMA_BABY_HP);
    CHECK(r.babies[1].hp == TAMA_BABY_HP);
    CHECK(r.babies[0].used == 0 && r.babies[1].used == 0);
    /* La grossesse garde sa silhouette et recoit son caractere. */
    CHECK(tama_is_pregnant(&r));
    CHECK(r.preg.baby.shape == 7);
    CHECK(r.preg.baby.perso >= 1 && r.preg.baby.perso <= TAMA_PERSO_COUNT);
    CHECK(r.babies[0].hp == TAMA_BABY_HP);
    CHECK(r.eff.kind == 0);
    return 0;
}

/* Ajoute un bebe de test, avec un genome qui change a chaque appel. */
static void add_baby(tama_state_t *s, uint32_t id, uint8_t seed)
{
    tama_baby_t b;
    memset(&b, 0, sizeof(b));
    b.id = id;
    b.owner = s->device_id;
    b.present = 1;
    b.generation = 1;
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        b.genome[i] = (uint8_t)(seed * 37u + (uint32_t)i * 11u);
    }
    snprintf(b.name, sizeof(b.name), "B%u", (unsigned)(id & 0xFFu));
    tama_baby_keep(s, &b);
}

static int test_personalities(void)
{
    /* Tirage : stable, borne, et les cinq caracteres sortent vraiment. */
    uint8_t g[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t p = tama_baby_pick_perso(g);
    CHECK(p >= 1 && p <= TAMA_PERSO_COUNT);
    CHECK(tama_baby_pick_perso(g) == p);
    int seen = 0;
    for (int k = 1; k <= 300; k++) {
        uint8_t gg[8];
        for (int i = 0; i < TAMA_GENOME_LEN; i++) {
            gg[i] = (uint8_t)(k * 13 + i * 7);
        }
        seen |= 1 << tama_baby_pick_perso(gg);
    }
    CHECK((seen & 0x3E) == 0x3E);
    CHECK(strcmp(tama_perso_name(TAMA_PERSO_PIRANHA), "piranha") == 0);

    /* Naissance : points de vie pleins, caractere tire, pouvoir disponible. */
    tama_state_t s;
    tama_state_default(&s, 0x5A5Au, "Cinq");
    add_baby(&s, 0x101, 1);
    add_baby(&s, 0x102, 2);
    add_baby(&s, 0x103, 3);
    CHECK(s.baby_count == 3);
    for (int i = 0; i < 3; i++) {
        CHECK(s.babies[i].hp == TAMA_BABY_HP);
        CHECK(s.babies[i].perso >= 1 && s.babies[i].perso <= TAMA_PERSO_COUNT);
        CHECK(s.babies[i].used == 0);
        CHECK(tama_baby_can_act(&s, s.babies[i].id));
    }

    /* Piranha : 3 PV par minute, un bebe tous les dix minutes, et elle
       s'arrete au bout d'une demi-heure. */
    s.babies[0].perso = TAMA_PERSO_PIRANHA;
    const uint32_t t0 = 10000;
    const uint8_t hp1 = s.babies[1].hp;
    tama_power_t r;
    CHECK(tama_power_fire(&s, s.babies[0].id, t0, &r) == 1);
    CHECK(r.fired == 1 && r.kind == TAMA_PERSO_PIRANHA);
    CHECK(!tama_baby_can_act(&s, s.babies[0].id));
    CHECK(tama_power_left(&s, t0) == TAMA_POWER_S);
    CHECK(tama_power_tick(&s, t0 + 59, &r) == 0);
    CHECK(tama_power_tick(&s, t0 + 60, &r) == 1);
    CHECK(s.babies[1].hp == (uint8_t)(hp1 - TAMA_PIRANHA_DMG));
    /* Le premier bebe tombe a la dixieme minute. */
    CHECK(tama_power_tick(&s, t0 + 600, &r) == 1);
    CHECK(r.deaths == 1);
    CHECK(s.baby_count == 2);
    /* Le second tient dix minutes de plus. */
    CHECK(tama_power_tick(&s, t0 + 1200, &r) == 1);
    CHECK(r.deaths == 1);
    CHECK(s.baby_count == 1);
    /* Plus personne a manger : plus rien ne bouge, puis l'effet s'efface. */
    CHECK(tama_power_tick(&s, t0 + 1500, &r) == 0);
    CHECK(tama_power_tick(&s, t0 + TAMA_POWER_S, &r) == 1);
    CHECK(s.eff.kind == 0);

    /* Aura : elle annule la piranha, qui ne part pas et ne se consomme pas. */
    tama_state_t a;
    tama_state_default(&a, 0x6B6Bu, "Six");
    add_baby(&a, 0x201, 4);
    add_baby(&a, 0x202, 5);
    a.babies[0].perso = TAMA_PERSO_AURA;
    a.babies[1].perso = TAMA_PERSO_PIRANHA;
    CHECK(tama_power_fire(&a, a.babies[0].id, t0, &r) == 1);
    CHECK(a.eff.kind == TAMA_PERSO_AURA);
    CHECK(tama_power_fire(&a, a.babies[1].id, t0 + 10, &r) == -1);
    CHECK(r.blocked == 1);
    CHECK(!a.babies[1].used);
    CHECK(tama_power_tick(&a, t0 + 900, &r) == 0);
    CHECK(a.babies[1].hp == TAMA_BABY_HP);
    /* L'aura passee, la piranha repart. */
    CHECK(tama_power_tick(&a, t0 + TAMA_POWER_S, &r) == 1);
    CHECK(a.eff.kind == 0);
    CHECK(tama_power_fire(&a, a.babies[1].id, t0 + TAMA_POWER_S + 1, &r) == 1);

    /* Terroriste : -80 % a tous les autres, et elle explose. */
    tama_state_t t;
    tama_state_default(&t, 0x7C7Cu, "Sept");
    add_baby(&t, 0x301, 6);
    add_baby(&t, 0x302, 7);
    add_baby(&t, 0x303, 8);
    t.babies[0].perso = TAMA_PERSO_TERRO;
    CHECK(tama_power_fire(&t, t.babies[0].id, t0, &r) == 1);
    CHECK(r.deaths == 1);
    CHECK(t.baby_count == 2);
    for (int i = 0; i < 2; i++) {
        CHECK(t.babies[i].hp == (uint8_t)(TAMA_BABY_HP -
                                          (TAMA_BABY_HP * TAMA_TERRO_NUM) /
                                              TAMA_TERRO_DEN));
    }
    /* Sous aura, l'explosion ne touche personne, mais elle meurt quand meme. */
    tama_state_t t2;
    tama_state_default(&t2, 0x7D7Du, "Huit");
    add_baby(&t2, 0x311, 9);
    add_baby(&t2, 0x312, 10);
    t2.babies[0].perso = TAMA_PERSO_AURA;
    t2.babies[1].perso = TAMA_PERSO_TERRO;
    CHECK(tama_power_fire(&t2, t2.babies[0].id, t0, &r) == 1);
    CHECK(tama_power_fire(&t2, t2.babies[1].id, t0 + 5, &r) == -1);
    CHECK(r.blocked == 1);
    CHECK(r.deaths == 1);
    CHECK(t2.baby_count == 1);
    CHECK(t2.babies[0].hp == TAMA_BABY_HP);

    /* Solaire : tout le monde revient a plein. */
    tama_state_t h;
    tama_state_default(&h, 0x8D8Du, "Neuf");
    add_baby(&h, 0x401, 11);
    add_baby(&h, 0x402, 12);
    h.babies[0].perso = TAMA_PERSO_SOLAIRE;
    h.babies[1].hp = 4;
    CHECK(tama_power_fire(&h, h.babies[0].id, t0, &r) == 1);
    CHECK(h.babies[1].hp == TAMA_BABY_HP);

    /* Neutre : rien, mais le pouvoir est consomme. */
    tama_state_t n;
    tama_state_default(&n, 0x9E9Eu, "Dix");
    add_baby(&n, 0x501, 13);
    add_baby(&n, 0x502, 14);
    n.babies[0].perso = TAMA_PERSO_NEUTRE;
    CHECK(tama_power_fire(&n, n.babies[0].id, t0, &r) == 1);
    CHECK(n.babies[0].used == 1);
    CHECK(n.babies[1].hp == TAMA_BABY_HP);
    CHECK(n.eff.kind == 0);

    /* Le divorce efface l'effet en cours. */
    tama_state_default(&a, 0x6B6Bu, "Six");
    uint8_t mac2[6] = {0};
    tama_marry(&a, 0x6C6Cu, "Lila", mac2, 1);
    add_baby(&a, 0x210, 15);
    a.babies[0].perso = TAMA_PERSO_PIRANHA;
    CHECK(tama_power_fire(&a, a.babies[0].id, t0, &r) == 1);
    tama_divorce(&a, t0 + 10);
    CHECK(a.eff.kind == 0);
    CHECK(!tama_has_baby(&a));

    /* Codec : le caractere, les PV et l'effet font l'aller-retour. */
    static uint8_t buf[TAMA_CODEC_MAX];
    const size_t len = tama_codec_pack(&s, buf, sizeof(buf));
    CHECK(len > 12);
    tama_state_t q;
    CHECK(tama_codec_unpack(buf, len, &q) == 0);
    CHECK(q.schema == TAMA_SAVE_VERSION);
    CHECK(q.baby_count == s.baby_count);
    for (int i = 0; i < (int)s.baby_count; i++) {
        CHECK(q.babies[i].perso == s.babies[i].perso);
        CHECK(q.babies[i].hp == s.babies[i].hp);
        CHECK(q.babies[i].used == s.babies[i].used);
    }
    CHECK(q.power_count == s.power_count);
    return 0;
}

static int test_custody_and_steal(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x1111u, "A");
    tama_baby_t baby;
    tama_pet_t other;
    tama_pet_new(&other, 0x777u, 1, 2);
    tama_baby_make(&baby, &s.pet, &other, 0x1234u, 0x2222u);
    tama_baby_born(&s, &baby, 10);
    CHECK(tama_baby_last(&s)->owner == 0x2222u);

    CHECK(tama_steal_baby(&s, 0x1111u, 20));
    CHECK(tama_baby_last(&s)->owner == 0x1111u);
    CHECK(s.steal_count == 1);
    CHECK(s.log[s.log_head].kind == TAMA_EV_STOLEN);

    /* Voler son propre bebe ne change rien. */
    CHECK(!tama_steal_baby(&s, 0x1111u, 30));
    return 0;
}

/* Grossesse d'une heure, accouchement, couleurs distinctes, divorce. */
static int test_pregnancy_and_collection(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x5151u, "A");
    uint8_t mac[6] = {1, 1, 1, 1, 1, 1};
    tama_marry(&s, 0x6161u, "Mira", mac, 1000);

    CHECK(tama_can_get_pregnant(&s));
    CHECK(!tama_is_pregnant(&s));

    tama_pet_t other;
    tama_pet_new(&other, 0x717u, 0, 1);

    /* Sept bebes : sept teintes ET sept silhouettes differentes, et une seule
       grossesse a la fois. */
    uint32_t seen = 0;
    uint32_t seen_shape = 0;
    for (int i = 0; i < 7; i++) {
        tama_baby_t b;
        tama_baby_make_sym(&b, &s.pet, &other, 0x900u + (uint32_t)i,
                           s.device_id);
        CHECK(tama_expect_baby(&s, &b, 10000 + (uint32_t)i));
        CHECK(tama_is_pregnant(&s));
        /* Une deuxieme demande pendant la grossesse est refusee. */
        CHECK(!tama_can_get_pregnant(&s));
        CHECK(!tama_expect_baby(&s, &b, 10001));

        /* Juste avant l'echeance, rien. */
        CHECK(tama_pregnancy_update(&s, 10000 + (uint32_t)i + 3599) == 0);
        CHECK(tama_pregnancy_left(&s, 10000 + (uint32_t)i) == TAMA_GESTATION_S);
        CHECK(tama_is_pregnant(&s));
        /* A l'echeance, la naissance. */
        CHECK(tama_pregnancy_update(&s, 10000 + (uint32_t)i + 3600) == 1);
        CHECK(!tama_is_pregnant(&s));
        CHECK(s.baby_count == (uint8_t)(i + 1));

        const tama_baby_t *last = tama_baby_last(&s);
        CHECK(last != NULL);
        CHECK(last->id == b.id);
        CHECK(last->present == 1);
        const uint8_t col = last->color;
        CHECK(col < TAMA_BABY_COLORS);
        CHECK((seen & (1u << col)) == 0);      /* jamais deux fois la meme */
        seen |= (1u << col);
        const uint8_t shp = last->shape;
        CHECK(shp < TAMA_BABY_SHAPES);
        CHECK((seen_shape & (1u << shp)) == 0);
        seen_shape |= (1u << shp);
    }
    /* A sept bebes, sept des dix formes et sept des dix teintes sont prises. */
    CHECK(__builtin_popcount(seen) == 7);
    CHECK(__builtin_popcount(seen_shape) == 7);
    CHECK(s.born_count == 7);
    CHECK(tama_baby_free(&s) == TAMA_BABY_SLOTS - 7);

    /* Un bebe deja connu garde sa forme et sa teinte, meme si on le
       re-presente (vol, demande renvoyee). */
    {
        const uint8_t shp0 = s.babies[0].shape;
        const uint8_t col0 = s.babies[0].color;
        tama_baby_t again = s.babies[0];
        again.name[0] = 'Z';
        CHECK(tama_baby_keep(&s, &again));
        CHECK(s.babies[0].shape == shp0);
        CHECK(s.babies[0].color == col0);
        CHECK(strcmp(s.babies[0].name, again.name) == 0);
    }

    /* Aucune naissance ne se declenche deux fois. */
    CHECK(tama_pregnancy_update(&s, 999999) == 0);

    /* La collection survit a la mise en conserve, teintes et silhouettes
       comprises. */
    static uint8_t blob[TAMA_CODEC_MAX];
    const int n = tama_codec_pack(&s, blob, sizeof(blob));
    CHECK(n > 0);
    tama_state_t r;
    CHECK(tama_codec_unpack(blob, (size_t)n, &r) == 0);
    CHECK(r.baby_count == 7);
    for (int i = 0; i < 7; i++) {
        CHECK(r.babies[i].id == s.babies[i].id);
        CHECK(r.babies[i].color == s.babies[i].color);
        CHECK(r.babies[i].shape == s.babies[i].shape);
    }

    /* Une grossesse en cours survit aussi, echeance comprise. */
    tama_baby_t b8;
    tama_baby_make_sym(&b8, &s.pet, &other, 0xBEEFu, s.device_id);
    CHECK(tama_expect_baby(&s, &b8, 500000));
    const int n2 = tama_codec_pack(&s, blob, sizeof(blob));
    CHECK(n2 > n);       /* la grossesse ajoute des octets */
    CHECK(tama_codec_unpack(blob, (size_t)n2, &r) == 0);
    CHECK(tama_is_pregnant(&r));
    CHECK(r.preg.due_at == 500000 + TAMA_GESTATION_S);
    CHECK(r.preg.baby.id == b8.id);
    /* Rallumage apres l'echeance : la montre accouche toute seule. */
    CHECK(tama_pregnancy_update(&r, 500000 + TAMA_GESTATION_S + 5) == 1);
    CHECK(r.baby_count == 8);

    /* Horloge revenue en arriere : on repart de maintenant, sans accoucher. */
    tama_state_t t;
    tama_state_default(&t, 0x8181u, "T");
    tama_marry(&t, 0x9191u, "Nori", mac, 1000);
    CHECK(tama_expect_baby(&t, &b8, 1000000));
    CHECK(tama_pregnancy_update(&t, 2000) == 0);
    CHECK(tama_is_pregnant(&t));
    CHECK(t.preg.due_at == 2000 + TAMA_GESTATION_S);
    CHECK(tama_pregnancy_left(&t, 2000) == TAMA_GESTATION_S);

    /* Divorce : tout part, bebes et grossesse. */
    tama_divorce(&s, 600000);
    CHECK(!tama_has_baby(&s));
    CHECK(s.baby_count == 0);
    CHECK(!tama_is_pregnant(&s));
    return 0;
}

static int test_fight_determinism(void)
{
    tama_pet_t a, b;
    tama_pet_new(&a, 0x111u, 0, 1);
    tama_pet_new(&b, 0x999u, 0, 1);

    for (uint32_t seed = 1; seed < 300; seed++) {
        uint8_t da1, db1, da2, db2;
        uint16_t ha1, hb1, ha2, hb2;
        const int w1 = tama_fight_sim(&a, &b, seed, &da1, &db1, &ha1, &hb1);
        const int w2 = tama_fight_sim(&a, &b, seed, &da2, &db2, &ha2, &hb2);
        CHECK(w1 == w2);
        CHECK(da1 == da2 && db1 == db2 && ha1 == ha2 && hb1 == hb2);

        /* Vu de l'autre cote, le meme duel doit donner le meme vainqueur. */
        int self_won_a = 0, self_won_b = 0;
        tama_fight_duel(&a, &b, seed, &self_won_a, NULL, NULL, NULL, NULL);
        tama_fight_duel(&b, &a, seed, &self_won_b, NULL, NULL, NULL, NULL);
        if (w1 == 2) {
            CHECK(self_won_a == -1 && self_won_b == -1);
        } else {
            CHECK(self_won_a == (w1 == 0 ? 1 : 0));
            CHECK(self_won_b == (w1 == 0 ? 0 : 1));
        }
    }
    return 0;
}

static int test_msg_roundtrip(void)
{
    tama_msg_t m;
    tama_msg_clear(&m, TAMA_MSG_MARRY_REQ, 0xCAFEBABEu);
    m.seq = 42;
    m.net_hash = 0x1234;
    m.pet_id = 7;
    m.hp = 88;
    m.atk = 12;
    m.def = 5;
    m.spd = 9;
    memcpy(m.genome, "\x01\x02\x03\x04\x05\x06\x07\x08", 8);
    strcpy(m.name, "Mira");

    uint8_t buf[TAMA_MSG_MAX];
    const int n = tama_msg_encode(&m, buf, sizeof(buf));
    CHECK(n == TAMA_MSG_MAX);

    tama_msg_t r;
    CHECK(tama_msg_decode(buf, (size_t)n, &r) == 0);
    CHECK(r.type == m.type);
    CHECK(r.src == m.src);
    CHECK(r.seq == m.seq);
    CHECK(r.net_hash == m.net_hash);
    CHECK(r.pet_id == m.pet_id);
    CHECK(r.hp == m.hp && r.atk == m.atk && r.def == m.def && r.spd == m.spd);
    CHECK(memcmp(r.genome, m.genome, 8) == 0);
    CHECK(strcmp(r.name, "Mira") == 0);

    buf[n - 1] ^= 0xFF;
    CHECK(tama_msg_decode(buf, (size_t)n, &r) == -1);
    return 0;
}

static int test_log_ring(void)
{
    tama_state_t s;
    tama_state_default(&s, 0x1u, "A");
    for (int i = 0; i < TAMA_LOG_SLOTS + 5; i++) {
        tama_log_add(&s, TAMA_EV_MET, (uint32_t)i, 0, (uint32_t)i);
    }
    CHECK(s.log_count == TAMA_LOG_SLOTS);
    CHECK(s.log[s.log_head].partner == (uint32_t)(TAMA_LOG_SLOTS + 4));
    return 0;
}

int main(void)
{
    struct {
        const char *name;
        int (*fn)(void);
    } tests[] = {
        {"defaut et pet", test_default_and_pet},
        {"mariage, divorce, troisieme", test_marriage_divorce_third},
        {"bebe partage et codec", test_baby_shared_and_codec},
        {"relecture d'une sauvegarde v2", test_v2_migration},
        {"relecture d'une sauvegarde v3", test_v3_migration},
        {"relecture d'une sauvegarde v4", test_v4_migration},
        {"personnalites et pouvoirs", test_personalities},
        {"grossesse, portee et divorce", test_pregnancy_and_collection},
        {"memoire du partenaire", test_partner_memory},
        {"garde et vol", test_custody_and_steal},
        {"determinisme du combat", test_fight_determinism},
        {"messages", test_msg_roundtrip},
        {"journal circulaire", test_log_ring},
    };

    int fails = 0;
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        const int rc = tests[i].fn();
        printf("[%s] %s\n", rc == 0 ? " ok " : "FAIL", tests[i].name);
        fails += (rc != 0);
    }
    printf("%d verifications, %d test(s) en echec\n", g_checks, fails);
    return fails ? 1 : 0;
}
