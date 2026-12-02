/*
 * fight_asset - l'animation de combat, en images RGB565.
 * Genere par tools/pet_gif.py --as fight : ne pas modifier a la main.
 */
#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const lv_image_dsc_t fight_frames[];
extern const int fight_frame_count;

#ifdef __cplusplus
}
#endif
