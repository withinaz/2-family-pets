/*
 * tama_msg - format des messages echanges en BLE.
 *
 * Trame fixe, petit-boutiste, protegee par un CRC16. 72 octets au total :
 * elle tient dans une seule ecriture GATT, sans fragmentation.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TAMA_MSG_VERSION 1
#define TAMA_MSG_MAX     72

enum {
    TAMA_MSG_HELLO      = 1,   /* je suis la, voici ma montre      */
    TAMA_MSG_MARRY_REQ  = 2,   /* veux-tu m'epouser ?              */
    TAMA_MSG_MARRY_ACK  = 3,   /* oui / non                        */
    TAMA_MSG_FIGHT_REQ  = 4,   /* bataille, avec mon nonce         */
    TAMA_MSG_FIGHT_ACK  = 5,   /* bataille, avec mon nonce         */
    TAMA_MSG_DIVORCE    = 6,   /* je demande le divorce            */
    TAMA_MSG_DIVORCE_ACK= 7,
    TAMA_MSG_BABY_REQ   = 8,   /* faisons un bebe                  */
    TAMA_MSG_BABY_ACK   = 9,   /* bebe cree (id + genome)          */
    TAMA_MSG_STEAL      = 10,  /* le bebe change de garde          */
    TAMA_MSG_STEAL_ACK  = 11,
    TAMA_MSG_STATE      = 12,  /* resume de mon couple             */
    TAMA_MSG_POWER      = 13,  /* un bebe declenche son pouvoir    */
    TAMA_MSG_POWER_ACK  = 14,  /* recu, et deja rejoue             */
};

typedef struct {
    uint8_t  type;
    uint8_t  accept;
    uint16_t flags;
    uint32_t src;            /* identifiant de la montre emettrice */
    uint32_t seq;            /* numero de la demande               */
    uint32_t net_hash;       /* reseau WiFi prive (0 = libre)      */
    uint32_t pet_id;
    uint32_t partner_id;     /* montre concernee                   */
    uint32_t baby_id;
    uint32_t baby_owner;
    uint32_t nonce;          /* graine de combat                   */
    uint8_t  genome[8];
    uint16_t hp, atk, def, spd;
    uint8_t  generation;
    uint8_t  stage;
    uint8_t  hunger;
    uint8_t  joy;
    char     name[12];
} tama_msg_t;

void tama_msg_clear(tama_msg_t *m, uint8_t type, uint32_t src);

/* Retourne la longueur encodee, ou -1 si le tampon est trop petit. */
int  tama_msg_encode(const tama_msg_t *m, uint8_t *buf, size_t cap);

/* Retourne 0 si la trame est valide, -1 sinon. */
int  tama_msg_decode(const uint8_t *buf, size_t len, tama_msg_t *out);

const char *tama_msg_name(uint8_t type);

#ifdef __cplusplus
}
#endif
