/*
 * tama_codec - mise en conserve de l'etat, versionnee.
 *
 * Le blob commence par un en-tete "TMSV" + version + longueur + CRC32, puis
 * une suite de champs ecrits explicitement (jamais un memcpy de la structure).
 * C'est ce qui permettra d'ajouter des champs en v2 sans relire de travers une
 * sauvegarde v1.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "tama_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Taille maximale d'un blob serialise. La collection de dix bebes, la
   grossesse et le journal tiennent dans moins de 1000 octets ; le double
   laisse de la marge pour les champs a venir. */
#define TAMA_CODEC_MAX 2048

/* Retourne la longueur, ou -1. */
int tama_codec_pack(const tama_state_t *s, uint8_t *buf, size_t cap);

/* Retourne 0 si valide, -1 si corrompu, -2 si version inconnue. */
int tama_codec_unpack(const uint8_t *buf, size_t len, tama_state_t *out);

/* Version contenue dans l'en-tete, ou -1. */
int tama_codec_version(const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif
