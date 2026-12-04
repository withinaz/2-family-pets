#include "tama_core.h"
#include "tama_variant.h"

#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* outils                                                              */
/* ------------------------------------------------------------------ */
uint32_t tama_fnv1a(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

uint32_t tama_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1)));
        }
    }
    return ~crc;
}

uint32_t tama_rng_next(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0) {
        x = 0x9E3779B9u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

void tama_make_device_name(char out[TAMA_NAME_LEN], uint32_t device_id)
{
    /* "TP-" + 4 hexadecimales : tient dans les 31 octets d'advertising. */
    snprintf(out, TAMA_NAME_LEN, "TP-%04X", (unsigned)(device_id & 0xFFFFu));
}

/* ------------------------------------------------------------------ */
/* pet                                                                 */
/* ------------------------------------------------------------------ */
static const char *const k_names[] = {
    "Mochi", "Pixel", "Nori",  "Bao",   "Kiwi",  "Sushi", "Taro",  "Momo",
    "Pico",  "Yuzu",  "Coco",  "Bibi",  "Plume", "Gribou","Riz",   "Nugget",
    "Vroum", "Chou",  "Pom",   "Maki",  "Tofu",  "Zigzag","Bulle", "Kaki",
};

void tama_pet_name(char out[TAMA_NAME_LEN], uint32_t seed)
{
    const uint32_t n = (uint32_t)(sizeof(k_names) / sizeof(k_names[0]));
    snprintf(out, TAMA_NAME_LEN, "%s", k_names[seed % n]);
}

uint32_t tama_pet_id_from_seed(uint32_t seed)
{
    uint32_t id = seed;
    if (id == 0) {
        id = 1;
    }
    return id;
}

uint8_t tama_trait(const uint8_t genome[TAMA_GENOME_LEN], int which)
{
    if (which < 0 || which >= 4) {
        return 50;
    }
    uint32_t v = ((uint32_t)genome[which * 2] << 8) | genome[which * 2 + 1];
    return (uint8_t)(v % 101u);
}

void tama_pet_new(tama_pet_t *p, uint32_t seed, uint8_t generation,
                  uint16_t birthday)
{
    memset(p, 0, sizeof(*p));
    uint32_t st = seed ? seed : 1u;
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        p->genome[i] = (uint8_t)(tama_rng_next(&st) & 0xFFu);
    }
    p->id = tama_pet_id_from_seed(tama_rng_next(&st));
    if (p->id == 0) {
        p->id = 1;
    }
    p->generation = generation;
    p->stage = (generation == 0) ? TAMA_STAGE_ADULT : TAMA_STAGE_BABY;
    p->birthday = birthday;
    p->hunger = 80;
    p->joy = 80;
    tama_pet_name(p->name, p->id);
}

void tama_pet_stats(const tama_pet_t *p, uint16_t *hp, uint16_t *atk,
                    uint16_t *def, uint16_t *spd)
{
    const int str = tama_trait(p->genome, 0);
    const int cha = tama_trait(p->genome, 1);
    const int eng = tama_trait(p->genome, 2);
    const int luk = tama_trait(p->genome, 3);

    /* La forme du moment compte : un pet affame se bat moins bien. */
    const int form = (p->hunger + p->joy) / 2;       /* 0..100 */
    const int bonus = (form - 50) / 10;              /* -5..+5  */

    int v_hp  = 58 + str * 55 / 100 + eng * 20 / 100 + bonus;
    int v_atk = 8 + str * 18 / 100 + cha * 4 / 100 + bonus / 2;
    int v_def = 4 + eng * 14 / 100 + str * 4 / 100;
    int v_spd = 5 + luk * 16 / 100 + cha * 4 / 100;

    if (v_hp < 30)  v_hp = 30;
    if (v_atk < 4)  v_atk = 4;
    if (v_def < 2)  v_def = 2;
    if (v_spd < 3)  v_spd = 3;

    *hp = (uint16_t)v_hp;
    *atk = (uint16_t)v_atk;
    *def = (uint16_t)v_def;
    *spd = (uint16_t)v_spd;
}

/* ------------------------------------------------------------------ */
/* etat                                                                */
/* ------------------------------------------------------------------ */
void tama_state_default(tama_state_t *s, uint32_t device_id,
                        const char *device_name)
{
    memset(s, 0, sizeof(*s));
    s->schema = TAMA_SAVE_VERSION;
    s->device_id = device_id;
    snprintf(s->device_name, sizeof(s->device_name), "%s",
             (device_name && device_name[0]) ? device_name : "Montre");
    s->active = -1;
    s->save_seq = 0;

    const uint32_t seed = (device_id ^ 0x5EED1234u) ? (device_id ^ 0x5EED1234u) : 7u;
    tama_pet_new(&s->pet, seed, 0, 1);
    /* Variante de la montre : nom impose a la fabrication, si demande.
       Sans cela le nom est tire au hasard a partir de l'identifiant. */
    if (TAMA_DEFAULT_PET_NAME[0] != '\0') {
        snprintf(s->pet.name, sizeof(s->pet.name), "%s", TAMA_DEFAULT_PET_NAME);
    }
    tama_log_add(s, TAMA_EV_BORN, 0, s->pet.id, 0);
}

int tama_bond_find(const tama_state_t *s, uint32_t partner_id)
{
    for (int i = 0; i < (int)s->bond_count; i++) {
        if (s->bonds[i].id == partner_id) {
            return i;
        }
    }
    return -1;
}

int tama_bond_upsert(tama_state_t *s, uint32_t partner_id, const char *name,
                     const uint8_t mac[6])
{
    if (partner_id == 0 || partner_id == s->device_id) {
        return -1;
    }
    int idx = tama_bond_find(s, partner_id);
    if (idx < 0) {
        if (s->bond_count >= TAMA_BOND_SLOTS) {
            /* On recycle le plus ancien divorce, jamais le partenaire actif. */
            idx = -1;
            for (int i = 0; i < (int)s->bond_count; i++) {
                if (s->bonds[i].state == TAMA_BOND_DIVORCED) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0) {
                return -1;
            }
            memset(&s->bonds[idx], 0, sizeof(s->bonds[idx]));
        } else {
            idx = s->bond_count++;
        }
        s->bonds[idx].id = partner_id;
        s->bonds[idx].state = TAMA_BOND_KNOWN;
    }
    if (name && name[0]) {
        snprintf(s->bonds[idx].name, sizeof(s->bonds[idx].name), "%s", name);
    }
    if (mac) {
        memcpy(s->bonds[idx].mac, mac, 6);
    }
    return idx;
}

bool tama_has_active_partner(const tama_state_t *s)
{
    const tama_bond_t *b = tama_active_bond(s);
    return b != NULL && b->state == TAMA_BOND_MARRIED;
}

const tama_bond_t *tama_active_bond(const tama_state_t *s)
{
    if (s->active < 0 || s->active >= (int)s->bond_count) {
        return NULL;
    }
    return &s->bonds[s->active];
}

tama_bond_t *tama_active_bond_mut(tama_state_t *s)
{
    if (s->active < 0 || s->active >= (int)s->bond_count) {
        return NULL;
    }
    return &s->bonds[s->active];
}

bool tama_is_married_to(const tama_state_t *s, uint32_t partner_id)
{
    const tama_bond_t *b = tama_active_bond(s);
    return b != NULL && b->state == TAMA_BOND_MARRIED && b->id == partner_id;
}

bool tama_can_marry(const tama_state_t *s)
{
    return !tama_has_active_partner(s);
}

void tama_remember_peer(tama_state_t *s, uint32_t partner_id, const char *name)
{
    if (s == NULL || partner_id == 0 || partner_id == s->device_id) {
        return;
    }
    s->last_peer = partner_id;
    if (name != NULL && name[0] != '\0') {
        snprintf(s->last_peer_name, sizeof(s->last_peer_name), "%s", name);
    }
}

void tama_log_add(tama_state_t *s, uint8_t kind, uint32_t partner,
                  uint32_t arg, uint32_t now)
{
    /* Le plus recent occupe log_head, les suivants reculent. */
    s->log_head = (uint8_t)((s->log_head + TAMA_LOG_SLOTS - 1) % TAMA_LOG_SLOTS);
    tama_event_t *e = &s->log[s->log_head];
    e->at = now;
    e->kind = kind;
    e->partner = partner;
    e->arg = arg;
    if (s->log_count < TAMA_LOG_SLOTS) {
        s->log_count++;
    }
}

const char *tama_event_text(const tama_event_t *ev, char *buf, size_t cap)
{
    if (ev == NULL || cap == 0) {
        return "";
    }
    switch (ev->kind) {
    case TAMA_EV_MET:
        snprintf(buf, cap, "Rencontre");
        break;
    case TAMA_EV_MARRIED:
        snprintf(buf, cap, "Mariage");
        break;
    case TAMA_EV_DIVORCED:
        snprintf(buf, cap, "Divorce");
        break;
    case TAMA_EV_BABY:
        snprintf(buf, cap, "Bebe ne");
        break;
    case TAMA_EV_FIGHT_WIN:
        snprintf(buf, cap, "Combat gagne");
        break;
    case TAMA_EV_FIGHT_LOSS:
        snprintf(buf, cap, "Combat perdu");
        break;
    case TAMA_EV_STOLEN:
        snprintf(buf, cap, "Bebe vole");
        break;
    case TAMA_EV_LOST_BABY:
        snprintf(buf, cap, "Bebe perdu");
        break;
    case TAMA_EV_BORN:
        snprintf(buf, cap, "Naissance");
        break;
    default:
        snprintf(buf, cap, "?");
        break;
    }
    return buf;
}

/* ------------------------------------------------------------------ */
/* actions                                                             */
/* ------------------------------------------------------------------ */
void tama_marry(tama_state_t *s, uint32_t partner_id, const char *partner_name,
                const uint8_t mac[6], uint32_t now)
{
    int idx = tama_bond_upsert(s, partner_id, partner_name, mac);
    if (idx < 0) {
        return;
    }
    s->bonds[idx].state = TAMA_BOND_MARRIED;
    s->bonds[idx].since = now;
    s->active = (int8_t)idx;
    s->marry_count++;
    tama_remember_peer(s, partner_id, partner_name);
    tama_log_add(s, TAMA_EV_MARRIED, partner_id, s->bonds[idx].pet_id, now);
}

void tama_divorce(tama_state_t *s, uint32_t now)
{
    tama_bond_t *b = tama_active_bond_mut(s);
    if (b == NULL) {
        return;
    }
    b->state = TAMA_BOND_DIVORCED;
    b->since = now;
    b->baby_id = 0;
    const uint32_t partner = b->id;
    s->active = -1;
    s->divorce_count++;
    /* Un divorce efface la vie de couple : les bebes s'en vont avec, et une
       grossesse en cours ne va pas plus loin. Un acharnement ou une aura en
       cours s'arrete aussi, faute de collection a proteger. */
    memset(s->babies, 0, sizeof(s->babies));
    s->baby_count = 0;
    memset(&s->preg, 0, sizeof(s->preg));
    tama_power_clear(s);
    tama_log_add(s, TAMA_EV_DIVORCED, partner, 0, now);
}

/* ------------------------------------------------------------------ */
/* bebes : collection et grossesse                                     */
/* ------------------------------------------------------------------ */
int tama_baby_find(const tama_state_t *s, uint32_t id)
{
    if (id == 0) {
        return -1;
    }
    for (int i = 0; i < (int)s->baby_count && i < TAMA_BABY_SLOTS; i++) {
        if (s->babies[i].id == id) {
            return i;
        }
    }
    return -1;
}

const tama_baby_t *tama_baby_last(const tama_state_t *s)
{
    if (s->baby_count == 0) {
        return NULL;
    }
    const int n = (s->baby_count > TAMA_BABY_SLOTS) ? TAMA_BABY_SLOTS
                                                    : (int)s->baby_count;
    return &s->babies[n - 1];
}

bool tama_has_baby(const tama_state_t *s)
{
    return s->baby_count > 0;
}

bool tama_baby_full(const tama_state_t *s)
{
    return s->baby_count >= TAMA_BABY_SLOTS;
}

int tama_baby_free(const tama_state_t *s)
{
    const int n = (int)s->baby_count;
    return (n >= TAMA_BABY_SLOTS) ? 0 : (TAMA_BABY_SLOTS - n);
}

/* Palette des bebes : dix teintes franches, toutes lisibles sur le fond
   violet de la montre. L'ordre est celui du tirage, pas un classement. Il y a
   une teinte par place dans la collection, donc chaque bebe de la maison a la
   sienne. */
static const uint32_t k_baby_rgb[TAMA_BABY_COLORS] = {
    0xFF6FA8,   /* rose       */
    0x4FA3FF,   /* bleu       */
    0x39E0C8,   /* turquoise  */
    0xFFC94A,   /* jaune      */
    0x9B7BFF,   /* violet     */
    0x4BE08A,   /* vert       */
    0xFF8A3D,   /* orange     */
    0xE45CFF,   /* magenta    */
    0x6FE3FF,   /* cyan       */
    0xFF5A6E,   /* corail     */
};

uint32_t tama_color_rgb(uint8_t index)
{
    return k_baby_rgb[index % TAMA_BABY_COLORS];
}

/* Premier index libre de l'axe demande (0 = teinte, 1 = silhouette), en
 * partant de `start` et en tournant. On ne regarde que les `n` premiers
 * bebes : l'appelant choisit combien d'entrees sont deja fixees, ce qui sert
 * aussi a la relecture d'une vieille sauvegarde (les bebes se voient attribuer
 * leur silhouette un par un). */
static uint8_t pick_axis(const tama_state_t *s, uint8_t start, int n, int axis)
{
    for (int step = 0; step < TAMA_BABY_COLORS; step++) {
        const uint8_t cand = (uint8_t)((start + step) % TAMA_BABY_COLORS);
        bool taken = false;
        for (int i = 0; i < n && i < TAMA_BABY_SLOTS; i++) {
            if ((axis ? s->babies[i].shape : s->babies[i].color) == cand) {
                taken = true;
                break;
            }
        }
        if (!taken) {
            return cand;
        }
    }
    return (uint8_t)(start % TAMA_BABY_COLORS);
}

uint8_t tama_baby_pick_color(const tama_state_t *s,
                             const uint8_t genome[TAMA_GENOME_LEN])
{
    const uint8_t start = (uint8_t)(tama_fnv1a(genome, TAMA_GENOME_LEN) %
                                    TAMA_BABY_COLORS);
    return pick_axis(s, start, (int)s->baby_count, 0);
}

uint8_t tama_baby_pick_shape(const tama_state_t *s,
                             const uint8_t genome[TAMA_GENOME_LEN])
{
    /* Autre moitie du hachage : la forme ne suit pas la couleur, sinon les dix
       bebes seraient ranges dans le meme ordre sur les deux axes et la
       collection ressemblerait a un nuancier. */
    const uint8_t start =
        (uint8_t)((tama_fnv1a(genome, TAMA_GENOME_LEN) >> 9) % TAMA_BABY_SHAPES);
    return pick_axis(s, start, (int)s->baby_count, 1);
}

/* Personnalite : troisieme tranche du meme hachage. Pas de contrainte
   d'unicite — deux freres peuvent etre deux piranhas — mais une graine
   differente de celle de la teinte et de la silhouette, sinon les caractères
   seraient ranges dans le meme ordre que les couleurs. Comme elle se deduit du
   genome, les deux montres trouvent la meme sans se la transmettre. */
uint8_t tama_baby_pick_perso(const uint8_t genome[TAMA_GENOME_LEN])
{
    const uint32_t h = tama_fnv1a(genome, TAMA_GENOME_LEN);
    return (uint8_t)((h >> 17) % TAMA_PERSO_COUNT + 1u);
}

static const char *const k_perso_names[TAMA_PERSO_COUNT + 1] = {
    "", "piranha", "neutre", "terroriste", "solaire", "aura",
};

const char *tama_perso_name(uint8_t perso)
{
    return k_perso_names[(perso <= TAMA_PERSO_COUNT) ? perso : 0];
}

static const uint32_t k_perso_rgb[TAMA_PERSO_COUNT + 1] = {
    0xFFFFFF,   /* aucun        */
    0xFF3B3B,   /* piranha      */
    0x9AA0B5,   /* neutre       */
    0xFF7A1A,   /* terroriste   */
    0xFFD24A,   /* solaire      */
    0x7CE7FF,   /* aura         */
};

uint32_t tama_perso_rgb(uint8_t perso)
{
    return k_perso_rgb[(perso <= TAMA_PERSO_COUNT) ? perso : 0];
}

bool tama_baby_keep(tama_state_t *s, const tama_baby_t *baby)
{
    if (baby == NULL || baby->id == 0) {
        return false;
    }
    int idx = tama_baby_find(s, baby->id);
    if (idx < 0) {
        if (s->baby_count >= TAMA_BABY_SLOTS) {
            return false;
        }
        idx = (int)s->baby_count;
        memset(&s->babies[idx], 0, sizeof(s->babies[idx]));
    }
    /* Teinte, silhouette et caractere sont fixes a l'entree et ne bougent
       plus : les mettre a jour ici les remettrait a zero a chaque vol de
       bebe. Le tirage se fait avant d'incrementer le compte, pour qu'il ne
       voie pas la place libre qu'il est en train de remplir. Les points de vie
       suivent la meme regle : un bebe qui change de garde garde ses blessures
       et son pouvoir intact. */
    const bool known = s->babies[idx].present != 0;
    const uint8_t color = known ? s->babies[idx].color
                                : tama_baby_pick_color(s, baby->genome);
    const uint8_t shape = known ? s->babies[idx].shape
                                : tama_baby_pick_shape(s, baby->genome);
    const uint8_t perso =
        known ? s->babies[idx].perso
              : (baby->perso != 0 ? baby->perso
                                  : tama_baby_pick_perso(baby->genome));
    const uint8_t hp = known ? s->babies[idx].hp
                             : (baby->hp != 0 ? baby->hp : TAMA_BABY_HP);
    const uint8_t used = known ? s->babies[idx].used : 0;
    s->babies[idx] = *baby;
    s->babies[idx].present = 1;
    s->babies[idx].color = color;
    s->babies[idx].shape = shape;
    s->babies[idx].perso = perso;
    s->babies[idx].hp = hp;
    s->babies[idx].used = used;
    if (!known) {
        s->baby_count = (uint8_t)(idx + 1);
    }
    return true;
}

bool tama_baby_born(tama_state_t *s, const tama_baby_t *baby, uint32_t now)
{
    if (!tama_baby_keep(s, baby)) {
        return false;
    }
    const int idx = tama_baby_find(s, baby->id);
    const tama_baby_t *kept = (idx >= 0) ? &s->babies[idx] : baby;
    s->born_count++;
    const int bi = tama_bond_find(s, kept->parent_a == s->device_id
                                         ? kept->parent_b
                                         : kept->parent_a);
    if (bi >= 0) {
        s->bonds[bi].baby_id = kept->id;
    }
    tama_log_add(s, TAMA_EV_BABY, kept->owner, kept->id, now);
    return true;
}

bool tama_is_pregnant(const tama_state_t *s)
{
    return s->preg.active != 0;
}

int tama_pregnancy_left(const tama_state_t *s, uint32_t now)
{
    if (!s->preg.active) {
        return 0;
    }
    if (now >= s->preg.due_at) {
        return 0;
    }
    return (int)(s->preg.due_at - now);
}

bool tama_can_get_pregnant(const tama_state_t *s)
{
    return tama_has_active_partner(s) && !s->preg.active && !tama_baby_full(s);
}

bool tama_expect_baby(tama_state_t *s, const tama_baby_t *baby, uint32_t now)
{
    if (baby == NULL || !tama_can_get_pregnant(s)) {
        return false;
    }
    memset(&s->preg, 0, sizeof(s->preg));
    s->preg.baby = *baby;
    s->preg.baby.present = 1;
    s->preg.active = 1;
    s->preg.started_at = now;
    s->preg.due_at = now + TAMA_GESTATION_S;
    return true;
}

int tama_pregnancy_update(tama_state_t *s, uint32_t now)
{
    if (!s->preg.active) {
        return 0;
    }
    /* Horloge revenue en arriere (RTC perdue, reglage a la main) : on repart
       de maintenant plutot que de faire une grossesse de longueur absurde. */
    if (s->preg.started_at != 0 && now + 120u < s->preg.started_at) {
        s->preg.started_at = now;
        s->preg.due_at = now + TAMA_GESTATION_S;
        return 0;
    }
    if (now < s->preg.due_at) {
        return 0;
    }
    tama_baby_t b = s->preg.baby;
    memset(&s->preg, 0, sizeof(s->preg));
    if (!tama_baby_born(s, &b, now)) {
        return 0;
    }
    return 1;
}

bool tama_baby_set_custody(tama_state_t *s, uint32_t owner, uint32_t now)
{
    const tama_baby_t *b = tama_baby_last(s);
    if (b == NULL || b->owner == owner) {
        return false;
    }
    const int idx = tama_baby_find(s, b->id);
    if (idx < 0) {
        return false;
    }
    const uint32_t old = s->babies[idx].owner;
    const uint32_t id = s->babies[idx].id;
    s->babies[idx].owner = owner;
    if (owner == s->device_id) {
        s->steal_count++;
        tama_log_add(s, TAMA_EV_STOLEN, old, id, now);
    } else if (old == s->device_id) {
        tama_log_add(s, TAMA_EV_LOST_BABY, owner, id, now);
    }
    return true;
}

bool tama_steal_baby(tama_state_t *s, uint32_t thief, uint32_t now)
{
    if (!tama_has_baby(s)) {
        return false;
    }
    return tama_baby_set_custody(s, thief, now);
}

/* ------------------------------------------------------------------ */
/* combat                                                              */
/* ------------------------------------------------------------------ */
uint32_t tama_fight_seed(uint32_t nonce_a, uint32_t nonce_b,
                         uint32_t id_a, uint32_t id_b)
{
    uint32_t buf[4] = {nonce_a, nonce_b, id_a, id_b};
    return tama_fnv1a(buf, sizeof(buf));
}

int tama_fight_sim(const tama_pet_t *a, const tama_pet_t *b, uint32_t seed,
                   uint8_t *dmg_a, uint8_t *dmg_b, uint16_t *hp_a,
                   uint16_t *hp_b)
{
    uint16_t ahp, aatk, adef, aspd;
    uint16_t bhp, batk, bdef, bspd;
    tama_pet_stats(a, &ahp, &aatk, &adef, &aspd);
    tama_pet_stats(b, &bhp, &batk, &bdef, &bspd);

    uint32_t st = seed ? seed : 0xC0FFEEu;
    int dealt_a = 0;
    int dealt_b = 0;

    for (int round = 0; round < 8 && ahp > 0 && bhp > 0; round++) {
        /* A frappe. */
        int chance = 58 + ((int)aspd - (int)bspd) * 2;
        if (chance < 25) chance = 25;
        if (chance > 88) chance = 88;
        if ((int)(tama_rng_next(&st) % 100u) < chance) {
            int dmg = (int)aatk - (int)bdef / 3 + (int)(tama_rng_next(&st) % 5u) - 2;
            if ((tama_rng_next(&st) % 100u) < 9u) {
                dmg = dmg * 3 / 2;
            }
            if (dmg < 1) dmg = 1;
            bhp = (bhp > dmg) ? (uint16_t)(bhp - dmg) : 0;
            dealt_a += dmg;
        }
        if (bhp == 0) {
            break;
        }
        /* B frappe. */
        chance = 58 + ((int)bspd - (int)aspd) * 2;
        if (chance < 25) chance = 25;
        if (chance > 88) chance = 88;
        if ((int)(tama_rng_next(&st) % 100u) < chance) {
            int dmg = (int)batk - (int)adef / 3 + (int)(tama_rng_next(&st) % 5u) - 2;
            if ((tama_rng_next(&st) % 100u) < 9u) {
                dmg = dmg * 3 / 2;
            }
            if (dmg < 1) dmg = 1;
            ahp = (ahp > dmg) ? (uint16_t)(ahp - dmg) : 0;
            dealt_b += dmg;
        }
    }

    if (dmg_a) *dmg_a = (uint8_t)(dealt_a > 255 ? 255 : dealt_a);
    if (dmg_b) *dmg_b = (uint8_t)(dealt_b > 255 ? 255 : dealt_b);
    if (hp_a) *hp_a = ahp;
    if (hp_b) *hp_b = bhp;

    if (ahp == bhp) {
        return 2;
    }
    return (ahp > bhp) ? 0 : 1;
}

int tama_fight_duel(const tama_pet_t *self, const tama_pet_t *peer,
                    uint32_t seed, int *self_won, uint8_t *dmg_self,
                    uint8_t *dmg_peer, uint16_t *hp_self, uint16_t *hp_peer)
{
    const bool self_first = (self->id <= peer->id);
    const tama_pet_t *a = self_first ? self : peer;
    const tama_pet_t *b = self_first ? peer : self;

    uint8_t da = 0, db = 0;
    uint16_t ha = 0, hb = 0;
    const int winner = tama_fight_sim(a, b, seed, &da, &db, &ha, &hb);

    if (dmg_self) *dmg_self = self_first ? da : db;
    if (dmg_peer) *dmg_peer = self_first ? db : da;
    if (hp_self) *hp_self = self_first ? ha : hb;
    if (hp_peer) *hp_peer = self_first ? hb : ha;

    if (self_won) {
        if (winner == 2) {
            *self_won = -1;
        } else if (winner == 0) {
            *self_won = self_first ? 1 : 0;
        } else {
            *self_won = self_first ? 0 : 1;
        }
    }
    return winner;
}

/* ------------------------------------------------------------------ */
/* bebe                                                                */
/* ------------------------------------------------------------------ */
static const char *const k_baby_names[] = {
    "Minus", "Biscuit", "Puce", "Chibi", "Nougat", "Plume", "Radis",
    "Miette", "Grain", "Kiki", "Bulle", "Pepin",
};

void tama_baby_make(tama_baby_t *out, const tama_pet_t *a, const tama_pet_t *b,
                    uint32_t seed, uint32_t owner)
{
    memset(out, 0, sizeof(*out));
    uint32_t st = seed ? seed : 0xBAB1E5u;
    for (int i = 0; i < TAMA_GENOME_LEN; i++) {
        const uint8_t pick = (uint8_t)(tama_rng_next(&st) & 1u);
        out->genome[i] = pick ? a->genome[i] : b->genome[i];
        /* Petite mutation : 1 bit sur 16. */
        if ((tama_rng_next(&st) & 0x0Fu) == 0) {
            out->genome[i] ^= (uint8_t)(1u << (tama_rng_next(&st) & 7u));
        }
    }
    out->id = tama_rng_next(&st);
    if (out->id == 0) {
        out->id = 1;
    }
    out->owner = owner;
    out->parent_a = a->id;
    out->parent_b = b->id;
    out->generation = (uint8_t)((a->generation > b->generation ? a->generation
                                                               : b->generation) + 1);
    out->birthday = a->birthday;
    out->present = 1;
    /* Le caractere est deja tire : il est ecrit dans le genome depuis sa
       conception, et ne changera plus. Les points de vie sont pleins. */
    out->perso = tama_baby_pick_perso(out->genome);
    out->hp = TAMA_BABY_HP;
    out->used = 0;
    snprintf(out->name, sizeof(out->name), "%s",
             k_baby_names[out->id % (uint32_t)(sizeof(k_baby_names) / sizeof(k_baby_names[0]))]);
}

void tama_baby_make_sym(tama_baby_t *out, const tama_pet_t *a,
                        const tama_pet_t *b, uint32_t seed, uint32_t owner)
{
    if (a->id <= b->id) {
        tama_baby_make(out, a, b, seed, owner);
    } else {
        tama_baby_make(out, b, a, seed, owner);
    }
}

/* ------------------------------------------------------------------ */
/* pouvoirs des bebes                                                  */
/* ------------------------------------------------------------------ */

/* Retire un bebe et tasse les suivants : la collection reste un tableau plein
   de 0 a baby_count-1, comme partout ailleurs. */
static void baby_remove(tama_state_t *s, int idx)
{
    if (idx < 0 || idx >= (int)s->baby_count) {
        return;
    }
    for (int i = idx; i + 1 < (int)s->baby_count; i++) {
        s->babies[i] = s->babies[i + 1];
    }
    s->baby_count = (uint8_t)(s->baby_count - 1);
    memset(&s->babies[s->baby_count], 0, sizeof(s->babies[0]));
}

void tama_power_clear(tama_state_t *s)
{
    if (s == NULL) {
        return;
    }
    memset(&s->eff, 0, sizeof(s->eff));
}

int tama_power_left(const tama_state_t *s, uint32_t now)
{
    if (s == NULL || s->eff.kind == 0 || now >= s->eff.until) {
        return 0;
    }
    return (int)(s->eff.until - now);
}

bool tama_baby_can_act(const tama_state_t *s, uint32_t baby_id)
{
    const int idx = tama_baby_find(s, baby_id);
    if (idx < 0) {
        return false;
    }
    return s->babies[idx].hp > 0 && !s->babies[idx].used;
}

/* Premier bebe vivant autre que l'auteur : la piranha s'acharne sur lui
   jusqu'a ce qu'il tombe, puis passe au suivant. */
static int next_victim(const tama_state_t *s, uint32_t author)
{
    for (int i = 0; i < (int)s->baby_count; i++) {
        if (s->babies[i].id == author || s->babies[i].hp == 0) {
            continue;
        }
        return i;
    }
    return -1;
}

int tama_power_fire(tama_state_t *s, uint32_t baby_id, uint32_t at,
                    tama_power_t *out)
{
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
    if (s == NULL) {
        return 0;
    }
    int idx = tama_baby_find(s, baby_id);
    if (idx < 0) {
        return 0;
    }
    tama_baby_t *b = &s->babies[idx];
    if (b->hp == 0 || b->used) {
        return 0;
    }
    if (b->perso == TAMA_PERSO_NONE) {
        b->perso = tama_baby_pick_perso(b->genome);
    }
    if (out != NULL) {
        out->fired = 1;
        out->kind = b->perso;
        out->author = b->id;
    }

    /* Une aura en cours annule toute attaque : la piranha ne part pas, le
       terroriste explose dans le vide (et meurt quand meme). */
    const bool shielded = (s->eff.kind == TAMA_PERSO_AURA && at < s->eff.until);

    switch (b->perso) {
    case TAMA_PERSO_PIRANHA:
        if (shielded) {
            if (out != NULL) {
                out->blocked = 1;
            }
            return -1;
        }
        b->used = 1;
        s->power_count++;
        s->eff.kind = TAMA_PERSO_PIRANHA;
        s->eff.author = b->id;
        s->eff.until = at + TAMA_POWER_S;
        s->eff.next = at + TAMA_PIRANHA_PERIOD_S;
        break;

    case TAMA_PERSO_AURA:
        b->used = 1;
        s->power_count++;
        s->eff.kind = TAMA_PERSO_AURA;
        s->eff.author = b->id;
        s->eff.until = at + TAMA_POWER_S;
        s->eff.next = 0;
        break;

    case TAMA_PERSO_SOLAIRE:
        b->used = 1;
        s->power_count++;
        for (int i = 0; i < (int)s->baby_count; i++) {
            if (s->babies[i].hp < TAMA_BABY_HP) {
                s->babies[i].hp = TAMA_BABY_HP;
                if (out != NULL) {
                    out->changed = 1;
                }
            }
        }
        break;

    case TAMA_PERSO_TERRO:
        b->used = 1;
        s->power_count++;
        if (shielded) {
            if (out != NULL) {
                out->blocked = 1;
            }
        } else {
            for (int i = 0; i < (int)s->baby_count; i++) {
                if (s->babies[i].id == b->id || s->babies[i].hp == 0) {
                    continue;
                }
                uint8_t dmg = (uint8_t)(((uint32_t)s->babies[i].hp *
                                         TAMA_TERRO_NUM) / TAMA_TERRO_DEN);
                if (dmg == 0) {
                    dmg = 1;
                }
                if (dmg > s->babies[i].hp) {
                    dmg = s->babies[i].hp;
                }
                s->babies[i].hp = (uint8_t)(s->babies[i].hp - dmg);
                if (out != NULL) {
                    out->changed = 1;
                    if (out->victim == 0) {
                        out->victim = s->babies[i].id;
                    }
                }
            }
        }
        /* Elle explose : elle n'y survit pas, que les autres soient proteges
           ou non. */
        idx = tama_baby_find(s, b->id);
        if (idx >= 0) {
            baby_remove(s, idx);
            if (out != NULL) {
                out->deaths = (uint8_t)(out->deaths + 1);
                out->changed = 1;
            }
        }
        break;

    case TAMA_PERSO_NEUTRE:
    default:
        /* Rien du tout : le pouvoir est parti, c'est tout. */
        b->used = 1;
        s->power_count++;
        break;
    }

    if (out != NULL && out->blocked) {
        return -1;
    }
    return 1;
}

int tama_power_tick(tama_state_t *s, uint32_t now, tama_power_t *out)
{
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
    if (s == NULL || s->eff.kind == 0) {
        return 0;
    }

    /* Horloge revenue loin en arriere (pile perdue, heure reglee a la main) :
       on efface plutot que de laisser un effet qui durerait des heures. */
    if (s->eff.until > now && s->eff.until - now > 2u * TAMA_POWER_S) {
        tama_power_clear(s);
        if (out != NULL) {
            out->changed = 1;
        }
        return 1;
    }
    if (now >= s->eff.until) {
        tama_power_clear(s);
        if (out != NULL) {
            out->changed = 1;
        }
        return 1;
    }
    if (s->eff.kind != TAMA_PERSO_PIRANHA) {
        return 0;
    }

    if (out != NULL) {
        out->kind = TAMA_PERSO_PIRANHA;
        out->author = s->eff.author;
    }
    /* On rattrape tous les coups dus : la montre peut avoir dormi. Le garde
       borne la boucle si l'horloge a saute. */
    int guard = 0;
    while (now >= s->eff.next && s->eff.next <= s->eff.until && guard++ < 64) {
        const int v = next_victim(s, s->eff.author);
        if (v < 0) {
            s->eff.next = s->eff.until;
            break;
        }
        tama_baby_t *b = &s->babies[v];
        const uint8_t dmg = (b->hp > TAMA_PIRANHA_DMG) ? TAMA_PIRANHA_DMG
                                                       : b->hp;
        b->hp = (uint8_t)(b->hp - dmg);
        if (out != NULL) {
            out->changed = 1;
            if (out->victim == 0) {
                out->victim = b->id;
            }
        }
        if (b->hp == 0) {
            baby_remove(s, v);
            if (out != NULL) {
                out->deaths = (uint8_t)(out->deaths + 1);
            }
        }
        s->eff.next += TAMA_PIRANHA_PERIOD_S;
    }
    return (out != NULL && out->changed) ? 1 : 0;
}
