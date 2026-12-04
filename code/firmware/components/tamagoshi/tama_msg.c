#include "tama_msg.h"

#include <string.h>

static const uint8_t k_magic[2] = {'T', 'P'};

static uint16_t crc16(const uint8_t *p, size_t n)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)p[i] << 8;
        for (int k = 0; k < 8; k++) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

void tama_msg_clear(tama_msg_t *m, uint8_t type, uint32_t src)
{
    memset(m, 0, sizeof(*m));
    m->type = type;
    m->src = src;
    m->accept = 0;
}

static void put_u8(uint8_t *b, size_t *i, uint8_t v)
{
    b[(*i)++] = v;
}

static void put_u16(uint8_t *b, size_t *i, uint16_t v)
{
    b[(*i)++] = (uint8_t)(v & 0xFFu);
    b[(*i)++] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *b, size_t *i, uint32_t v)
{
    b[(*i)++] = (uint8_t)(v & 0xFFu);
    b[(*i)++] = (uint8_t)((v >> 8) & 0xFFu);
    b[(*i)++] = (uint8_t)((v >> 16) & 0xFFu);
    b[(*i)++] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t get_u8(const uint8_t *b, size_t *i, size_t len)
{
    return (*i < len) ? b[(*i)++] : 0;
}

static uint16_t get_u16(const uint8_t *b, size_t *i, size_t len)
{
    uint16_t v = 0;
    if (*i + 1 < len) {
        v = (uint16_t)(b[*i] | (b[*i + 1] << 8));
    }
    *i += 2;
    return v;
}

static uint32_t get_u32(const uint8_t *b, size_t *i, size_t len)
{
    uint32_t v = 0;
    if (*i + 3 < len) {
        v = (uint32_t)b[*i] | ((uint32_t)b[*i + 1] << 8) |
            ((uint32_t)b[*i + 2] << 16) | ((uint32_t)b[*i + 3] << 24);
    }
    *i += 4;
    return v;
}

int tama_msg_encode(const tama_msg_t *m, uint8_t *buf, size_t cap)
{
    if (m == NULL || buf == NULL || cap < TAMA_MSG_MAX) {
        return -1;
    }
    size_t i = 0;
    put_u8(buf, &i, k_magic[0]);
    put_u8(buf, &i, k_magic[1]);
    put_u8(buf, &i, TAMA_MSG_VERSION);
    put_u8(buf, &i, m->type);
    put_u8(buf, &i, m->accept);
    put_u8(buf, &i, (uint8_t)(m->flags & 0xFFu));
    put_u32(buf, &i, m->src);
    put_u32(buf, &i, m->seq);
    put_u32(buf, &i, m->net_hash);
    put_u32(buf, &i, m->pet_id);
    put_u32(buf, &i, m->partner_id);
    put_u32(buf, &i, m->baby_id);
    put_u32(buf, &i, m->baby_owner);
    put_u32(buf, &i, m->nonce);
    for (int k = 0; k < 8; k++) {
        put_u8(buf, &i, m->genome[k]);
    }
    put_u16(buf, &i, m->hp);
    put_u16(buf, &i, m->atk);
    put_u16(buf, &i, m->def);
    put_u16(buf, &i, m->spd);
    put_u8(buf, &i, m->generation);
    put_u8(buf, &i, m->stage);
    put_u8(buf, &i, m->hunger);
    put_u8(buf, &i, m->joy);
    for (int k = 0; k < 12; k++) {
        put_u8(buf, &i, (uint8_t)m->name[k]);
    }
    const uint16_t c = crc16(buf, i);
    put_u16(buf, &i, c);
    return (int)i;
}

int tama_msg_decode(const uint8_t *buf, size_t len, tama_msg_t *out)
{
    if (buf == NULL || out == NULL || len < TAMA_MSG_MAX) {
        return -1;
    }
    if (buf[0] != k_magic[0] || buf[1] != k_magic[1] || buf[2] != TAMA_MSG_VERSION) {
        return -1;
    }
    const size_t body = TAMA_MSG_MAX - 2;
    const uint16_t want = (uint16_t)(buf[body] | (buf[body + 1] << 8));
    if (crc16(buf, body) != want) {
        return -1;
    }

    memset(out, 0, sizeof(*out));
    size_t i = 3;
    out->type = get_u8(buf, &i, len);
    out->accept = get_u8(buf, &i, len);
    out->flags = get_u8(buf, &i, len);
    out->src = get_u32(buf, &i, len);
    out->seq = get_u32(buf, &i, len);
    out->net_hash = get_u32(buf, &i, len);
    out->pet_id = get_u32(buf, &i, len);
    out->partner_id = get_u32(buf, &i, len);
    out->baby_id = get_u32(buf, &i, len);
    out->baby_owner = get_u32(buf, &i, len);
    out->nonce = get_u32(buf, &i, len);
    for (int k = 0; k < 8; k++) {
        out->genome[k] = get_u8(buf, &i, len);
    }
    out->hp = get_u16(buf, &i, len);
    out->atk = get_u16(buf, &i, len);
    out->def = get_u16(buf, &i, len);
    out->spd = get_u16(buf, &i, len);
    out->generation = get_u8(buf, &i, len);
    out->stage = get_u8(buf, &i, len);
    out->hunger = get_u8(buf, &i, len);
    out->joy = get_u8(buf, &i, len);
    for (int k = 0; k < 12; k++) {
        out->name[k] = (char)get_u8(buf, &i, len);
    }
    out->name[11] = '\0';
    return 0;
}

const char *tama_msg_name(uint8_t type)
{
    switch (type) {
    case TAMA_MSG_HELLO:       return "HELLO";
    case TAMA_MSG_MARRY_REQ:   return "MARRY_REQ";
    case TAMA_MSG_MARRY_ACK:   return "MARRY_ACK";
    case TAMA_MSG_FIGHT_REQ:   return "FIGHT_REQ";
    case TAMA_MSG_FIGHT_ACK:   return "FIGHT_ACK";
    case TAMA_MSG_DIVORCE:     return "DIVORCE";
    case TAMA_MSG_DIVORCE_ACK: return "DIVORCE_ACK";
    case TAMA_MSG_BABY_REQ:    return "BABY_REQ";
    case TAMA_MSG_BABY_ACK:    return "BABY_ACK";
    case TAMA_MSG_STEAL:       return "STEAL";
    case TAMA_MSG_STEAL_ACK:   return "STEAL_ACK";
    case TAMA_MSG_STATE:       return "STATE";
    case TAMA_MSG_POWER:       return "POWER";
    case TAMA_MSG_POWER_ACK:   return "POWER_ACK";
    default:                   return "?";
    }
}
