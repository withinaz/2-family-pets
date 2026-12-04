/*
 * tama_core - modele metier du Tamagoshi, sans dependance ESP-IDF.
 *
 * Tout ce qui decide (mariage, divorce, combat, bebe, vol) vit ici, en C pur,
 * pour etre teste sur l'ordinateur avant de toucher une montre.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TAMA_NAME_LEN     12
#define TAMA_BOND_SLOTS    4
#define TAMA_LOG_SLOTS    16
#define TAMA_GENOME_LEN    8
/* Nombre de bebes que la montre peut garder. Une naissance prend une place,
   un divorce les efface toutes. */
#define TAMA_BABY_SLOTS   10
/* Couleurs de la portee : deux bebes d'un meme couple n'ont jamais la meme. */
#define TAMA_BABY_COLORS  10
/* Silhouettes de la portee : chaque bebe a la sienne, elle aussi unique. Il y
   a exactement autant de formes que de places, donc a dix bebes la collection
   couvre les dix silhouettes et les dix teintes, chacune une seule fois. */
#define TAMA_BABY_SHAPES  10
/* Points de vie d'un bebe. La piranha en retire trois par minute : trente
   points, c'est donc dix minutes par bebe, et trois bebes en une demi-heure —
   exactement la duree de son acharnement. */
#define TAMA_BABY_HP      30
/* Duree d'un pouvoir, en secondes : une demi-heure pour la piranha comme pour
   l'aura. */
#define TAMA_POWER_S      1800
/* La piranha frappe une fois par minute. */
#define TAMA_PIRANHA_PERIOD_S  60
/* Ce qu'elle retire a chaque coup. */
#define TAMA_PIRANHA_DMG  3
/* Part des points de vie qu'emporte le terroriste (8/10 = 80 %). */
#define TAMA_TERRO_NUM    8
#define TAMA_TERRO_DEN    10

/* Duree d'une grossesse, en secondes : une heure. */
#define TAMA_GESTATION_S  3600
/* Mise au point : une grossesse de 90 s pour ne pas attendre une heure. Ne
   sert qu'aux compilations de verification (-DTAMA_FAST_BABY=ON). */
#ifdef TAMA_FAST_BABY
#undef TAMA_GESTATION_S
#define TAMA_GESTATION_S  90
#endif
/* v3 : collection de bebes + grossesse (1 h) a la place du bebe unique.
   v4 : chaque bebe a une silhouette en plus de sa teinte.
   v5 : chaque bebe a une personnalite, des points de vie et un pouvoir
        (consomme une fois), et l'etat retient l'effet en cours.
   Une sauvegarde v1/v2/v3/v4 se relit sans les champs nouveaux (voir
   tama_codec.c). */
#define TAMA_SAVE_VERSION  5

/* Personnalite d'un bebe. Tiree a la conception, revelee a la naissance,
   activee en touchant sa vignette. Chaque pouvoir ne part qu'une fois. */
enum {
    TAMA_PERSO_NONE    = 0,
    TAMA_PERSO_PIRANHA = 1,   /* tue un bebe toutes les dix minutes      */
    TAMA_PERSO_NEUTRE  = 2,   /* ne fait rien                            */
    TAMA_PERSO_TERRO   = 3,   /* explose : -80 % a tous, et elle meurt    */
    TAMA_PERSO_SOLAIRE = 4,   /* rend tous les points de vie a tous      */
    TAMA_PERSO_AURA    = 5,   /* protege la collection pendant 30 min    */
};
#define TAMA_PERSO_COUNT  5

/* Etapes de vie. */
enum {
    TAMA_STAGE_EGG   = 0,
    TAMA_STAGE_BABY  = 1,
    TAMA_STAGE_ADULT = 2,
};

/* Etat d'une relation avec une autre montre. */
enum {
    TAMA_BOND_KNOWN    = 0,   /* croisee, pas encore mariee   */
    TAMA_BOND_MARRIED  = 1,   /* partenaire actif             */
    TAMA_BOND_DIVORCED = 2,   /* souvenir d'un divorce        */
};

/* Evenements memorises (journal circulaire). */
enum {
    TAMA_EV_MET       = 1,
    TAMA_EV_MARRIED   = 2,
    TAMA_EV_DIVORCED  = 3,
    TAMA_EV_BABY      = 4,
    TAMA_EV_FIGHT_WIN = 5,
    TAMA_EV_FIGHT_LOSS= 6,
    TAMA_EV_STOLEN    = 7,
    TAMA_EV_LOST_BABY = 8,
    TAMA_EV_BORN      = 9,
};

typedef struct {
    uint32_t id;
    uint8_t  genome[TAMA_GENOME_LEN];
    uint8_t  generation;
    uint8_t  stage;
    uint16_t birthday;          /* jour (compte au demarrage) */
    uint8_t  hunger;            /* 0..100, 100 = repu         */
    uint8_t  joy;               /* 0..100                     */
    char     name[TAMA_NAME_LEN];
} tama_pet_t;

typedef struct {
    uint32_t id;                /* identifiant stable de la montre */
    uint32_t pet_id;
    uint8_t  mac[6];
    char     name[TAMA_NAME_LEN];
    uint8_t  state;             /* TAMA_BOND_* */
    uint32_t since;             /* date du dernier changement (unix) */
    uint32_t baby_id;           /* 0 si aucun bebe avec ce partenaire */
    uint16_t fights;
    uint16_t wins;
} tama_bond_t;

typedef struct {
    uint32_t id;
    uint32_t owner;             /* montre qui garde le bebe */
    uint32_t parent_a;
    uint32_t parent_b;
    uint8_t  genome[TAMA_GENOME_LEN];
    uint8_t  generation;
    uint16_t birthday;
    char     name[TAMA_NAME_LEN];
    uint8_t  present;           /* 1 si on connait ce bebe */
    uint8_t  color;             /* TAMA_BABY_COLORS : sa teinte, a vie */
    uint8_t  shape;             /* TAMA_BABY_SHAPES : sa silhouette, a vie */
    uint8_t  perso;             /* TAMA_PERSO_* : son caractere, a vie */
    uint8_t  hp;                /* 0..TAMA_BABY_HP */
    uint8_t  used;              /* 1 quand son pouvoir est parti */
} tama_baby_t;

/*
 * Effet en cours sur la collection. Un seul a la fois : c'est une mecanique
 * de jeu simple, et cela evite de cumuler deux acharnements.
 *   kind 0  : rien
 *   piranha : frappe toutes les minutes jusqu'a `until`
 *   aura    : annule les attaques jusqu'a `until`
 */
typedef struct {
    uint8_t  kind;
    uint32_t author;            /* id du bebe qui a declenche   */
    uint32_t until;             /* unix : fin de l'effet        */
    uint32_t next;              /* unix : prochain coup (piranha) */
} tama_effect_t;

/*
 * Grossesse : le bebe est tire au moment de la demande (les deux montres
 * trouvent le meme), puis garde une heure au chaud avant de naitre. Comme
 * l'echeance est une date absolue, elle survit a l'extinction : la montre
 * accouche au rallumage si l'heure est passee.
 */
typedef struct {
    uint8_t     active;
    uint32_t    started_at;     /* unix : debut de la grossesse */
    uint32_t    due_at;         /* unix : naissance prevue       */
    tama_baby_t baby;           /* deja tire, il naitra a l'echeance */
} tama_pregnancy_t;

typedef struct {
    uint32_t at;
    uint8_t  kind;              /* TAMA_EV_* */
    uint32_t partner;
    uint32_t arg;
} tama_event_t;

typedef struct {
    uint8_t      schema;        /* TAMA_SAVE_VERSION */
    uint32_t     device_id;
    char         device_name[TAMA_NAME_LEN];
    uint32_t     net_hash;      /* FNV-1a du SSID, 0 = aucun reseau */
    tama_pet_t   pet;
    tama_pregnancy_t preg;
    tama_baby_t  babies[TAMA_BABY_SLOTS];
    uint8_t      baby_count;
    tama_bond_t  bonds[TAMA_BOND_SLOTS];
    uint8_t      bond_count;
    int8_t       active;        /* index du partenaire actif, -1 sinon */
    uint32_t     save_seq;
    uint32_t     born_count;
    uint32_t     fight_count;
    uint32_t     marry_count;
    uint32_t     divorce_count;
    uint32_t     steal_count;
    tama_event_t log[TAMA_LOG_SLOTS];
    uint8_t      log_head;
    uint8_t      log_count;
    /* Dernier partenaire choisi : conserve pour le retrouver au rallumage,
       meme sans mariage (l'identifiant suffit, le nom est un libelle). */
    uint32_t     last_peer;
    char         last_peer_name[TAMA_NAME_LEN];
    /* v5 : l'effet en cours (piranha ou aura) et de quoi ignorer un pouvoir
       recu deux fois par le BLE. */
    tama_effect_t eff;
    uint32_t     power_seq;     /* heure du dernier pouvoir applique   */
    uint32_t     power_last;    /* bebe auteur de ce pouvoir           */
    uint32_t     power_count;   /* pouvoirs declenches, a vie         */
} tama_state_t;

/* ---- outils ---------------------------------------------------------- */
uint32_t tama_fnv1a(const void *data, size_t len);
uint32_t tama_crc32(const void *data, size_t len);
uint32_t tama_rng_next(uint32_t *state);
void     tama_make_device_name(char out[TAMA_NAME_LEN], uint32_t device_id);

/* ---- pet ------------------------------------------------------------- */
void     tama_pet_new(tama_pet_t *p, uint32_t seed, uint8_t generation,
                      uint16_t birthday);
uint32_t tama_pet_id_from_seed(uint32_t seed);
void     tama_pet_name(char out[TAMA_NAME_LEN], uint32_t seed);
uint8_t  tama_trait(const uint8_t genome[TAMA_GENOME_LEN], int which);
void     tama_pet_stats(const tama_pet_t *p, uint16_t *hp, uint16_t *atk,
                        uint16_t *def, uint16_t *spd);

/* ---- etat ------------------------------------------------------------ */
void tama_state_default(tama_state_t *s, uint32_t device_id,
                        const char *device_name);
int  tama_bond_find(const tama_state_t *s, uint32_t partner_id);
int  tama_bond_upsert(tama_state_t *s, uint32_t partner_id,
                      const char *name, const uint8_t mac[6]);
bool tama_has_active_partner(const tama_state_t *s);
bool tama_is_married_to(const tama_state_t *s, uint32_t partner_id);
const tama_bond_t *tama_active_bond(const tama_state_t *s);
tama_bond_t *tama_active_bond_mut(tama_state_t *s);
/* Retient qui on vient de choisir, pour le retrouver au prochain demarrage. */
void tama_remember_peer(tama_state_t *s, uint32_t partner_id,
                        const char *name);

/* ---- actions --------------------------------------------------------- */
bool tama_can_marry(const tama_state_t *s);
void tama_marry(tama_state_t *s, uint32_t partner_id, const char *partner_name,
                const uint8_t mac[6], uint32_t now);
/* Efface la vie de couple : partenaires, bebes et grossesse. */
void tama_divorce(tama_state_t *s, uint32_t now);
/* Range un bebe dans la collection (le met a jour s'il est deja connu). */
bool tama_baby_keep(tama_state_t *s, const tama_baby_t *baby);
/* Naissance immediate : ajoute, marque le lien et le journal. */
bool tama_baby_born(tama_state_t *s, const tama_baby_t *baby, uint32_t now);
bool tama_baby_set_custody(tama_state_t *s, uint32_t owner, uint32_t now);
bool tama_steal_baby(tama_state_t *s, uint32_t thief, uint32_t now);
void tama_log_add(tama_state_t *s, uint8_t kind, uint32_t partner,
                  uint32_t arg, uint32_t now);
const char *tama_event_text(const tama_event_t *ev, char *buf, size_t cap);

/* ---- combat ---------------------------------------------------------- */
uint32_t tama_fight_seed(uint32_t nonce_a, uint32_t nonce_b,
                         uint32_t id_a, uint32_t id_b);
/* Retourne 0 = A gagne, 1 = B gagne, 2 = match nul. */
int tama_fight_sim(const tama_pet_t *a, const tama_pet_t *b, uint32_t seed,
                   uint8_t *dmg_a, uint8_t *dmg_b, uint16_t *hp_a,
                   uint16_t *hp_b);

/*
 * Duel vu depuis une montre : les deux cotes doivent trouver le meme
 * vainqueur. On ordonne donc les deux pets par identifiant avant de simuler,
 * puis on remet le resultat dans le sens "moi / l'autre".
 *
 * self_won : 1 si je gagne, 0 si je perds, -1 si nul.
 */
int tama_fight_duel(const tama_pet_t *self, const tama_pet_t *peer,
                    uint32_t seed, int *self_won, uint8_t *dmg_self,
                    uint8_t *dmg_peer, uint16_t *hp_self, uint16_t *hp_peer);

/* ---- bebe ------------------------------------------------------------ */
void tama_baby_make(tama_baby_t *out, const tama_pet_t *a, const tama_pet_t *b,
                    uint32_t seed, uint32_t owner);

/* Meme bebe des deux cotes : on ordonne les parents par identifiant avant le
 * tirage, sinon chaque montre obtiendrait un genome different. */
void tama_baby_make_sym(tama_baby_t *out, const tama_pet_t *a,
                        const tama_pet_t *b, uint32_t seed, uint32_t owner);

/* ---- portee et collection -------------------------------------------- */
/* Teinte du bebe : tiree de son genome, mais jamais celle d'un bebe deja
 * present. Stable une fois ecrite dans tama_baby_t.color. */
uint8_t  tama_baby_pick_color(const tama_state_t *s,
                              const uint8_t genome[TAMA_GENOME_LEN]);
/* Silhouette du bebe, meme regle : tiree du genome, jamais celle d'un bebe
 * deja present. Stable une fois ecrite dans tama_baby_t.shape. */
uint8_t  tama_baby_pick_shape(const tama_state_t *s,
                              const uint8_t genome[TAMA_GENOME_LEN]);
/* Personnalite du bebe : elle aussi tiree de son genome, donc la meme sur les
 * deux montres sans avoir a la transmettre. Stable une fois ecrite dans
 * tama_baby_t.perso. */
uint8_t  tama_baby_pick_perso(const uint8_t genome[TAMA_GENOME_LEN]);
/* Libelle affichable ("piranha", "neutre", ...) et teinte de la personnalite. */
const char *tama_perso_name(uint8_t perso);
uint32_t    tama_perso_rgb(uint8_t perso);
/* Couleur affichable (0xRRGGBB) d'une teinte de bebe. */
uint32_t tama_color_rgb(uint8_t index);

int      tama_baby_find(const tama_state_t *s, uint32_t id);
/* Le dernier ne, ou NULL si la collection est vide. */
const tama_baby_t *tama_baby_last(const tama_state_t *s);
bool     tama_has_baby(const tama_state_t *s);
bool     tama_baby_full(const tama_state_t *s);
/* Nombre de places libres dans la collection. */
int      tama_baby_free(const tama_state_t *s);

bool     tama_is_pregnant(const tama_state_t *s);
/* Secondes restantes avant la naissance (0 si deja due ou pas de grossesse). */
int      tama_pregnancy_left(const tama_state_t *s, uint32_t now);
/* Marie, pas deja enceinte, et une place libre. */
bool     tama_can_get_pregnant(const tama_state_t *s);
/* Ouvre la grossesse : le bebe est deja tire, il naitra dans 1 h. */
bool     tama_expect_baby(tama_state_t *s, const tama_baby_t *baby,
                          uint32_t now);
/* A appeler au demarrage et a chaque seconde. Retourne 1 si un bebe vient de
 * naitre (l'appelant sauvegarde et previent l'utilisateur). */
int      tama_pregnancy_update(tama_state_t *s, uint32_t now);

/* ---- pouvoirs des bebes ---------------------------------------------- */
/*
 * Un bébé a un caractère, tiré de son génome. Son pouvoir ne part qu'une
 * fois, en touchant sa vignette. Les dégâts sont calculés à partir de l'heure
 * de déclenchement (`at`), jamais de l'heure courante : la montre qui reçoit
 * le pouvoir par le BLE rejoue exactement la même chose, même si son horloge
 * retarde de quelques secondes.
 */
typedef struct {
    uint8_t  fired;      /* 1 : le pouvoir est parti                */
    uint8_t  kind;       /* TAMA_PERSO_* qui a agi                  */
    uint8_t  blocked;    /* 1 : une aura a tout annule               */
    uint8_t  deaths;     /* bébés morts pendant l'action             */
    uint8_t  changed;    /* des points de vie ont bougé              */
    uint32_t author;     /* bébé auteur                              */
    uint32_t victim;     /* premier bébé frappé (0 si aucun)         */
} tama_power_t;

/* Declenche le pouvoir d'un bebe. Retourne 1 si c'est parti, 0 si le bebe ne
 * peut pas (absent, mort, pouvoir deja utilise), -1 si une aura a bloque. */
int  tama_power_fire(tama_state_t *s, uint32_t baby_id, uint32_t at,
                     tama_power_t *out);
/* Fait avancer l'effet en cours jusqu'a `now` (piranha). Retourne 1 si l'etat
 * a change : l'appelant sauvegarde et rafraichit. */
int  tama_power_tick(tama_state_t *s, uint32_t now, tama_power_t *out);
/* Efface l'effet en cours (divorce, memoire remise a zero). */
void tama_power_clear(tama_state_t *s);
/* Secondes restantes de l'effet en cours, 0 s'il n'y en a pas. */
int  tama_power_left(const tama_state_t *s, uint32_t now);
/* Vrai si ce bebe peut encore declencher son pouvoir. */
bool tama_baby_can_act(const tama_state_t *s, uint32_t baby_id);

#ifdef __cplusplus
}
#endif
