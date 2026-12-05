#include "tamagoshi_app.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "draw/lv_draw_triangle.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"

#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "bsp/esp-bsp.h"

#include "divorce_asset.h"
#include "fight_asset.h"
#include "marry_asset.h"
#include "pet_asset.h"
#include "private/esp_brookesia_utils.h"
#include "tama_icons.h"
#include "tama_store.h"
#include "tama_variant.h"

#ifdef TAMA_CORETEST
extern "C" void tama_coretest_run(void);
#endif

static const char *TAG = "TAMA";

/* ------------------------------------------------------------------ */
/* charte                                                              */
/* ------------------------------------------------------------------ */
#define COL_BG      0x120A1E
#define COL_CARD    0x1E1230
#define COL_CARD2   0x2A1A40
#define COL_TEXT    0xF4E9FF
#define COL_DIM     0x9A8FB0
#define COL_PINK    0xFF6FA8
#define COL_BLUE    0x4FA3FF
#define COL_CYAN    0x39E0C8
#define COL_RED     0xFF5A4A
#define COL_YELLOW  0xFFC94A
#define COL_GREEN   0x4BE08A

#define SCR_W       410

static const int16_t k_icon_x[3] = {46, 183, 320};

/* ------------------------------------------------------------------ */
/* petits utilitaires LVGL                                             */
/* ------------------------------------------------------------------ */
static lv_obj_t *mk_box(lv_obj_t *parent, int x, int y, int w, int h,
                        uint32_t bg, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const char *text,
                          const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static lv_obj_t *mk_ring(lv_obj_t *parent, int x, int y, int d, uint32_t color,
                         int width)
{
    lv_obj_t *o = mk_box(parent, x, y, d, d, color, d / 2);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, width, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(color), 0);
    return o;
}

static lv_obj_t *mk_line(lv_obj_t *parent, const lv_point_precise_t *pts,
                         int n, uint32_t color, int width)
{
    lv_obj_t *l = lv_line_create(parent);
    lv_line_set_points(l, pts, (uint32_t)n);
    lv_obj_set_style_line_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_line_width(l, width, 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static void glyph_arc(lv_obj_t *parent, int d, int dy, uint32_t color, int width)
{
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_set_size(a, d, d);
    lv_obj_align(a, LV_ALIGN_CENTER, 0, dy);
    lv_arc_set_bg_angles(a, 225, 315);
    lv_arc_set_angles(a, 225, 315);
    lv_obj_remove_style(a, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
}

/* ------------------------------------------------------------------ */
/* pictogrammes                                                        */
/* ------------------------------------------------------------------ */
static const lv_point_precise_t k_find_pts[] = {{27, 27}, {36, 36}};
static const lv_point_precise_t k_fight_a[] = {{9, 35}, {33, 9}};
static const lv_point_precise_t k_fight_b[] = {{11, 9}, {35, 35}};
static const lv_point_precise_t k_div_pts[] = {{13, 31}, {31, 13}};
static const lv_point_precise_t k_back_a[] = {{27, 12}, {16, 22}};
static const lv_point_precise_t k_back_b[] = {{16, 22}, {27, 32}};

static void draw_glyph(lv_obj_t *parent, int kind, uint32_t color)
{
    switch (kind) {
    case 0: /* reseau : trois arcs + point */
        glyph_arc(parent, 38, 5, color, 3);
        glyph_arc(parent, 26, 5, color, 3);
        glyph_arc(parent, 14, 5, color, 3);
        {
            lv_obj_t *dot = mk_box(parent, 19, 31, 6, 6, color, 3);
            (void)dot;
        }
        break;
    case 1: /* chercher : loupe */
        mk_ring(parent, 8, 8, 24, color, 3);
        mk_line(parent, k_find_pts, 2, color, 4);
        break;
    case 2: /* marier : deux anneaux */
        mk_ring(parent, 4, 12, 22, color, 3);
        mk_ring(parent, 18, 12, 22, color, 3);
        break;
    case 3: /* battre : deux lames croisees */
        mk_line(parent, k_fight_a, 2, color, 4);
        mk_line(parent, k_fight_b, 2, color, 4);
        break;
    case 4: /* divorcer : deux anneaux separes + trait */
        mk_ring(parent, 2, 14, 18, color, 3);
        mk_ring(parent, 24, 14, 18, color, 3);
        mk_line(parent, k_div_pts, 2, color, 3);
        break;
    case 5: /* bebe : tete + deux yeux */
        mk_ring(parent, 8, 6, 28, color, 3);
        mk_box(parent, 15, 17, 4, 4, color, 2);
        mk_box(parent, 25, 17, 4, 4, color, 2);
        mk_box(parent, 18, 25, 8, 3, color, 2);
        break;
    case 6: /* retour */
        mk_line(parent, k_back_a, 2, color, 4);
        mk_line(parent, k_back_b, 2, color, 4);
        break;
    case 8: /* cache-cache : deux yeux qui depassent d'un mur */
        mk_ring(parent, 6, 4, 14, color, 3);
        mk_ring(parent, 20, 4, 14, color, 3);
        mk_box(parent, 10, 9, 4, 4, color, 2);
        mk_box(parent, 24, 9, 4, 4, color, 2);
        mk_box(parent, 4, 24, 32, 15, color, 7);
        break;
    default:
        break;
    }
}

/* Tout ce qui est DESSINE dans un bouton est decoratif : on lui retire le
   droit au clic pour que le doigt atteigne toujours le bouton, et on ajoute
   le rebond d'evenement au cas ou un widget refuserait de se laisser faire.
   Sans cela, un simple anneau dessine au centre avalait l'appui : c'est ce
   qui rendait la moitie des icones muettes. */
static void make_passive(lv_obj_t *o)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_EVENT_BUBBLE);
        make_passive(c);
    }
}

/* Bouton « retour » des pages : une cible tactile de 62 x 62 avec le rond de
   44 px dessine au centre. Deux raisons de ne pas se contenter du rond seul :
   les quelques pixels du bord de la dalle ne repondent pas toujours au doigt,
   et une cible de 44 px est juste a la limite du confortable. Place a 14,8, le
   rond commence a 22 px du bord : on le touche sans viser. */
static lv_obj_t *back_button(lv_obj_t *parent, int x, int y, lv_event_cb_t cb,
                             void *ud)
{
    lv_obj_t *t = lv_obj_create(parent);
    lv_obj_remove_style_all(t);
    lv_obj_set_pos(t, x, y);
    lv_obj_set_size(t, 62, 62);
    lv_obj_set_style_bg_opa(t, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(t, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(t, (void *)(intptr_t)6);
    lv_obj_add_event_cb(t, cb, LV_EVENT_CLICKED, ud);

    lv_obj_t *b = mk_box(t, 9, 9, 44, 44, COL_CARD2, 22);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(COL_DIM), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_50, 0);
    draw_glyph(b, 6, COL_DIM);
    make_passive(t);
    return t;
}

/* Tuile de l'accueil : 78 x 66, le pictogramme ET sa legende dans une seule
   cible tactile. Un doigt maladroit sur le texte declenche la meme action
   que sur le dessin. */
static lv_obj_t *icon_tile(lv_obj_t *parent, int cx, int y, int glyph,
                           uint32_t tint, lv_event_cb_t cb, void *ud,
                           const char *text)
{
    lv_obj_t *t = lv_obj_create(parent);
    lv_obj_remove_style_all(t);
    lv_obj_set_pos(t, cx - 39, y);
    lv_obj_set_size(t, 78, 66);
    lv_obj_set_style_bg_opa(t, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(t, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(t, (void *)(intptr_t)glyph);
    lv_obj_add_event_cb(t, cb, LV_EVENT_CLICKED, ud);

    lv_obj_t *b = mk_box(t, 17, 4, 44, 44, COL_CARD2, 22);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(tint), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_50, 0);
    draw_glyph(b, glyph, tint);

    lv_obj_t *l = mk_label(t, text, &lv_font_montserrat_10, COL_DIM);
    lv_obj_set_width(l, 78);
    lv_obj_set_pos(l, 0, 50);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);

    make_passive(t);
    return t;
}

/* ------------------------------------------------------------------ */
/* bebes : dessins                                                     */
/* ------------------------------------------------------------------ */
/*
 * Un bebe se dessine, il ne s'image pas : dix silhouettes et dix teintes
 * coutent quelques centaines d'octets de code, la ou une image animee par bebe
 * couterait 72 Ko de flash chacune. Chaque bebe recoit une forme (rond, oeuf,
 * carre, triangle, etoile, coeur, hexagone, goutte, fleur, losange) et une
 * teinte, toutes deux tirees de son genome et jamais repetees dans la maison :
 * a dix bebes, la collection montre les dix formes et les dix couleurs,
 * chacune une fois.
 */
#define BABY_EYE   0x2A1A40
#define BABY_CHEEK 0xF4E9FF

/* Boite du visage dans la silhouette (pour mille de la taille du bebe) :
   x, y, largeur, hauteur. Chaque forme a la sienne, sinon les yeux du triangle
   ou de la goutte deborderaient de la silhouette. */
static const uint16_t k_baby_face[TAMA_BABY_SHAPES][4] = {
    {220, 240, 560, 580},   /* rond      */
    {270, 300, 460, 580},   /* oeuf      */
    {230, 260, 540, 560},   /* carre     */
    {300, 540, 400, 330},   /* triangle  */
    {330, 440, 340, 330},   /* etoile    */
    {280, 280, 440, 380},   /* coeur     */
    {250, 290, 500, 520},   /* hexagone  */
    {290, 500, 420, 340},   /* goutte    */
    {270, 320, 460, 460},   /* fleur     */
    {300, 330, 400, 440},   /* losange   */
};

static int poly_pt(lv_point_precise_t *p, int n, int cap, float x, float y)
{
    if (n < cap) {
        p[n].x = (int32_t)lroundf(x);
        p[n].y = (int32_t)lroundf(y);
        return n + 1;
    }
    return n;
}

static int poly_ellipse(lv_point_precise_t *p, int cap, float cx, float cy,
                        float rx, float ry, int segs)
{
    int n = 0;
    for (int i = 0; i < segs; i++) {
        const float a = 6.2831853f * (float)i / (float)segs;
        n = poly_pt(p, n, cap, cx + rx * cosf(a), cy + ry * sinf(a));
    }
    return n;
}

/* Rectangle a coins arrondis, dans le sens des aiguilles d'une montre. */
static int poly_roundrect(lv_point_precise_t *p, int cap, float x0, float y0,
                          float x1, float y1, float r)
{
    const float cx[4] = {x0 + r, x1 - r, x1 - r, x0 + r};
    const float cy[4] = {y0 + r, y0 + r, y1 - r, y1 - r};
    const float a0[4] = {3.1415926f, 4.7123890f, 0.0f, 1.5707963f};
    int n = 0;
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i < 4; i++) {
            const float a = a0[c] + 1.5707963f * (float)i / 4.0f;
            n = poly_pt(p, n, cap, cx[c] + r * cosf(a), cy[c] + r * sinf(a));
        }
    }
    return n;
}

/* Contour d'une silhouette, dans la boite w x h. Retourne le nombre de
   sommets (l'arete du dernier au premier ferme le contour). */
static int baby_shape_pts(int shape, int w, int h, lv_point_precise_t *p,
                          int cap)
{
    const float fw = (float)w;
    const float fh = (float)h;
    int n = 0;
    switch (shape) {
    case 1:   /* oeuf : ellipse un peu plus large en bas            */
        for (int i = 0; i < 22; i++) {
            const float a = 6.2831853f * (float)i / 22.0f;
            const float k = 0.80f + 0.20f * sinf(a);
            n = poly_pt(p, n, cap, fw * 0.5f + fw * 0.48f * k * cosf(a),
                        fh * 0.5f + fh * 0.48f * sinf(a));
        }
        break;
    case 2:   /* carre a coins arrondis                             */
        n = poly_roundrect(p, cap, fw * 0.04f, fh * 0.04f, fw * 0.96f,
                           fh * 0.96f, fw * 0.22f);
        break;
    case 3:   /* triangle                                           */
        n = poly_pt(p, n, cap, fw * 0.5f, fh * 0.03f);
        n = poly_pt(p, n, cap, fw * 0.97f, fh * 0.92f);
        n = poly_pt(p, n, cap, fw * 0.03f, fh * 0.92f);
        break;
    case 4:   /* etoile a cinq branches                              */
        for (int i = 0; i < 10; i++) {
            const float a = -1.5707963f + 6.2831853f * (float)i / 10.0f;
            const float r = (i & 1) ? 0.22f : 0.50f;
            n = poly_pt(p, n, cap, fw * 0.5f + fw * r * cosf(a),
                        fh * 0.5f + fh * r * sinf(a));
        }
        break;
    case 5:   /* coeur                                              */
        for (int i = 0; i < 26; i++) {
            const float t = 6.2831853f * (float)i / 26.0f;
            const float st = sinf(t);
            const float x = 16.0f * st * st * st;
            const float y = 13.0f * cosf(t) - 5.0f * cosf(2.0f * t) -
                            2.0f * cosf(3.0f * t) - cosf(4.0f * t);
            /* La courbe va de -16 a 16 en largeur et de -12 a 17 en hauteur
               (ecran, y vers le bas) : on la recale dans la boite. */
            n = poly_pt(p, n, cap, fw * 0.5f + x * (fw * 0.48f / 16.0f),
                        fh * 0.5f + (-y - 2.5f) * (fh * 0.48f / 14.5f));
        }
        break;
    case 6:   /* hexagone, pointe en haut                           */
        for (int i = 0; i < 6; i++) {
            const float a = -1.5707963f + 6.2831853f * (float)i / 6.0f;
            n = poly_pt(p, n, cap, fw * 0.5f + fw * 0.48f * cosf(a),
                        fh * 0.5f + fh * 0.48f * sinf(a));
        }
        break;
    case 7:   /* goutte : pointe en haut, ventre en bas             */
        /* Tour complet : sur un demi-tour, x reste positif et la goutte
           n'aurait qu'un flanc (elle ressemblait a un drapeau). */
        for (int i = 0; i < 24; i++) {
            const float t = 6.2831853f * (float)i / 24.0f;
            const float x = sinf(t) * powf(sinf(t * 0.5f), 1.6f);
            n = poly_pt(p, n, cap, fw * 0.5f + x * (fw * 0.48f / 0.62f),
                        fh * 0.5f + (-cosf(t)) * (fh * 0.46f));
        }
        break;
    case 8:   /* fleur a cinq petales                                */
        for (int i = 0; i < 40; i++) {
            const float a = 6.2831853f * (float)i / 40.0f;
            const float r = 0.50f - 0.22f * powf(fabsf(sinf(2.5f * a)), 0.7f);
            n = poly_pt(p, n, cap, fw * 0.5f + fw * r * cosf(a),
                        fh * 0.5f + fh * r * sinf(a));
        }
        break;
    case 9:   /* losange                                            */
        n = poly_pt(p, n, cap, fw * 0.5f, fh * 0.02f);
        n = poly_pt(p, n, cap, fw * 0.98f, fh * 0.5f);
        n = poly_pt(p, n, cap, fw * 0.5f, fh * 0.98f);
        n = poly_pt(p, n, cap, fw * 0.02f, fh * 0.5f);
        break;
    default:  /* 0 : rond                                          */
        n = poly_ellipse(p, cap, fw * 0.5f, fh * 0.5f, fw * 0.5f - 0.5f,
                         fh * 0.5f - 0.5f, 28);
        break;
    }
    return n;
}

/* Ecarte un point du centre de gravite de son triangle, d'un pixel : c'est ce
   qui fait se recouvrir deux triangles voisins. */
static void grow_pt(float px, float py, float gx, float gy, float by,
                    float *ox, float *oy)
{
    const float dx = px - gx;
    const float dy = py - gy;
    const float r = sqrtf(dx * dx + dy * dy);
    const float k = (r > 0.5f) ? (r + by) / r : 1.0f;
    *ox = gx + dx * k;
    *oy = gy + dy * k;
}

/* Remplit la silhouette en eventail depuis son centre. LVGL n'a pas de
   primitive polygone : on la compose de triangles, tous de la meme couleur.
   Chaque triangle est gonfle d'un pixel autour de SON centre de gravite, sinon
   le lissage des aretes mitoyennes laisse une couture claire en rayons (bien
   visible sur un disque de 48 px). */
static void baby_shape_draw(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    const uint32_t ud = (uint32_t)(intptr_t)lv_obj_get_user_data(o);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int w = a.x2 - a.x1 + 1;
    const int h = a.y2 - a.y1 + 1;
    if (w <= 1 || h <= 1) {
        return;
    }

    lv_point_precise_t p[44];
    const int n = baby_shape_pts((int)(ud & 0xFFu), w, h, p, 44);
    if (n < 3) {
        return;
    }

    float cx = 0.0f;
    float cy = 0.0f;
    for (int i = 0; i < n; i++) {
        cx += (float)p[i].x;
        cy += (float)p[i].y;
    }
    cx /= (float)n;
    cy /= (float)n;

    const lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.color = lv_color_hex(ud >> 8);
    dsc.opa = LV_OPA_COVER;

    for (int i = 0; i < n; i++) {
        const lv_point_precise_t *q0 = &p[i];
        const lv_point_precise_t *q1 = &p[(i + 1) % n];
        const float gx = (cx + (float)q0->x + (float)q1->x) / 3.0f;
        const float gy = (cy + (float)q0->y + (float)q1->y) / 3.0f;
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
        /* 2,5 px : il en faut plus d'un pour couvrir la rampe de lissage de
           l'arete voisine (une arete a 1 px laisse encore un pixel a 75 % de
           couleur, donc une couture visible). */
        grow_pt(cx, cy, gx, gy, 2.5f, &x0, &y0);
        grow_pt((float)q0->x, (float)q0->y, gx, gy, 2.5f, &x1, &y1);
        grow_pt((float)q1->x, (float)q1->y, gx, gy, 2.5f, &x2, &y2);
        dsc.p[0].x = a.x1 + (int32_t)x0;
        dsc.p[0].y = a.y1 + (int32_t)y0;
        dsc.p[1].x = a.x1 + (int32_t)x1;
        dsc.p[1].y = a.y1 + (int32_t)y1;
        dsc.p[2].x = a.x1 + (int32_t)x2;
        dsc.p[2].y = a.y1 + (int32_t)y2;
        lv_draw_triangle((lv_layer_t *)layer, &dsc);
    }
}

static void draw_baby_face(lv_obj_t *parent, int x, int y, int d, uint32_t col,
                           int shape)
{
    if (shape < 0 || shape >= TAMA_BABY_SHAPES) {
        shape = 0;
    }
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, d, d);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_CLICKABLE);
    /* La silhouette et la teinte voyagent ensemble dans les donnees d'objet :
       le callback de dessin n'a rien d'autre a consulter. */
    lv_obj_set_user_data(s, (void *)(intptr_t)(((uint32_t)col << 8) |
                                              (uint32_t)shape));
    lv_obj_add_event_cb(s, baby_shape_draw, LV_EVENT_DRAW_MAIN, nullptr);

    const uint16_t *f = k_baby_face[shape];
    const int fx = d * f[0] / 1000;
    const int fy = d * f[1] / 1000;
    const int fw = d * f[2] / 1000;
    const int fh = d * f[3] / 1000;

    int eye = fh * 26 / 100;
    if (eye < 3) {
        eye = 3;
    }
    const int ey = fy + fh * 26 / 100;
    mk_box(s, fx + fw * 34 / 100 - eye / 2, ey, eye, eye, BABY_EYE, eye / 2);
    mk_box(s, fx + fw * 66 / 100 - eye / 2, ey, eye, eye, BABY_EYE, eye / 2);

    int ch = fh * 20 / 100;
    if (ch < 2) {
        ch = 2;
    }
    const int cy2 = fy + fh * 58 / 100;
    /* Joues en blanc translucide : la teinte du bebe passe au travers, donc
       elles restent visibles meme sur un bebe rose ou magenta (la teinte
       rose fixe d'avant disparaissait sur ces couleurs-la). */
    for (int side = 0; side < 2; side++) {
        const int cxp = (side == 0) ? fx + fw * 10 / 100
                                    : fx + fw * 90 / 100 - ch;
        lv_obj_t *cheek = mk_box(s, cxp, cy2, ch, ch, BABY_CHEEK, ch / 2);
        lv_obj_set_style_bg_opa(cheek, LV_OPA_40, 0);
    }

    int mh = fh * 13 / 100;
    if (mh < 2) {
        mh = 2;
    }
    const int mw = fw * 30 / 100;
    mk_box(s, fx + (fw - mw) / 2, fy + fh * 70 / 100, mw, mh, BABY_EYE,
           mh / 2);
}

/* Coquille de la grossesse : ovale, craquelure, reflet. */
static void draw_egg(lv_obj_t *parent, int x, int y, int w, int h, uint32_t col)
{
    mk_box(parent, x - 3, y - 3, w + 6, h + 6, 0x2A1A40, (w + 6) / 2);
    mk_box(parent, x, y, w, h, col, w / 2);

    static const lv_point_precise_t k_crack[] = {
        {26, 30}, {34, 38}, {28, 46}, {36, 54},
    };
    lv_obj_t *l = mk_line(parent, k_crack, 4, 0x2A1A40, 2);
    lv_obj_set_pos(l, x, y);

    /* reflet */
    lv_obj_t *sh = mk_box(parent, x + w * 22 / 100, y + h * 16 / 100,
                          w / 5, h / 7, 0xF4E9FF, w / 10);
    lv_obj_set_style_bg_opa(sh, LV_OPA_50, 0);
}

/* ------------------------------------------------------------------ */
/* caracteres : cinq signes dessines au trait                          */
/* ------------------------------------------------------------------ */
/* Un signe par caractere, dans un carre de `d` pixels. Assez simple pour
   tenir dans une vignette de 18 px, assez distinct pour se lire d'un coup
   d'oeil : la machoire du piranha, les trois points du neutre, l'explosion du
   terroriste, le soleil, et les anneaux de l'aura. Tout est fait de ronds et
   de carres : rien a charger, et chaque signe a ses propres objets (pas de
   tableau de points partage entre deux vignettes). */
static void draw_perso_glyph(lv_obj_t *parent, int x, int y, int d,
                             uint8_t perso)
{
    const uint32_t col = tama_perso_rgb(perso);
    const int c = d / 2;

    switch (perso) {
    case TAMA_PERSO_PIRANHA: {
        /* Une machoire ouverte : un arc qui mange les trois quarts du cercle,
           et un oeil au milieu. */
        lv_obj_t *a = lv_arc_create(parent);
        lv_obj_set_pos(a, x, y);
        lv_obj_set_size(a, d, d);
        lv_obj_remove_style(a, NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(a, (d >= 14) ? 3 : 2, LV_PART_MAIN);
        lv_obj_set_style_arc_color(a, lv_color_hex(col), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
        lv_arc_set_bg_angles(a, 40, 320);
        mk_box(parent, x + c + c / 3, y + c / 2, 2, 2, col, 1);
        break;
    }
    case TAMA_PERSO_NEUTRE:
        /* Trois points : « il ne fait rien », et il le dit. */
        mk_box(parent, x + 1, y + c - 1, 2, 2, col, 1);
        mk_box(parent, x + c - 1, y + c - 1, 2, 2, col, 1);
        mk_box(parent, x + d - 3, y + c - 1, 2, 2, col, 1);
        break;
    case TAMA_PERSO_TERRO:
        /* Le coeur de l'explosion, et quatre eclats autour. */
        mk_box(parent, x + c - 3, y + c - 3, 7, 7, col, 3);
        mk_box(parent, x + c - 1, y + 1, 2, 3, col, 1);
        mk_box(parent, x + c - 1, y + d - 4, 2, 3, col, 1);
        mk_box(parent, x + 1, y + c - 1, 3, 2, col, 1);
        mk_box(parent, x + d - 4, y + c - 1, 3, 2, col, 1);
        break;
    case TAMA_PERSO_SOLAIRE:
        /* Un petit soleil : disque et quatre rayons. */
        mk_ring(parent, x + c - 4, y + c - 4, 9, col, 2);
        mk_box(parent, x + c - 1, y, 2, 3, col, 1);
        mk_box(parent, x + c - 1, y + d - 3, 2, 3, col, 1);
        mk_box(parent, x, y + c - 1, 3, 2, col, 1);
        mk_box(parent, x + d - 3, y + c - 1, 3, 2, col, 1);
        break;
    case TAMA_PERSO_AURA:
        /* Deux anneaux : la protection. */
        mk_ring(parent, x, y, d, col, 2);
        mk_ring(parent, x + c / 2, y + c / 2, d - c, col, 1);
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* petites animations de pouvoir                                       */
/* ------------------------------------------------------------------ */
static void fx_anim_y(void *var, int32_t v)
{
    lv_obj_set_y((lv_obj_t *)var, v);
}

static void fx_anim_opa(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void fx_anim_size(void *var, int32_t v)
{
    lv_obj_set_size((lv_obj_t *)var, v, v);
}

static void fx_anim_x(void *var, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)var, v);
}

static void fx_anim_border(void *var, int32_t v)
{
    lv_obj_set_style_border_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

/* Une pulsation sans fin : la valeur va de `from` a `to` et revient, en
   boucle. Sert a faire respirer une vignette. */
static void pulse_forever(lv_obj_t *o, lv_anim_exec_xcb_t cb, int from, int to,
                          uint32_t ms, uint32_t delay)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_playback_duration(&a, ms);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

/* Ouverture de la machoire haute : 180..360 se resserre quand v grandit. */
static void fx_jaw_up(void *var, int32_t v)
{
    lv_arc_set_bg_angles((lv_obj_t *)var, (uint32_t)(180 + v),
                         (uint32_t)(360 - v));
}

static void fx_jaw_dn(void *var, int32_t v)
{
    lv_arc_set_bg_angles((lv_obj_t *)var, (uint32_t)v, (uint32_t)(180 - v));
}

/* "Bebe dans 42 min", ou "dans moins d'une minute". */
static void preg_text(char *buf, size_t cap, const tama_state_t *s,
                      uint32_t now)
{
    const int left = tama_pregnancy_left(s, now);
    if (left <= 0) {
        snprintf(buf, cap, "Bebe imminent");
    } else if (left < 60) {
        snprintf(buf, cap, "Bebe dans moins d'une minute");
    } else if (left < 3600) {
        snprintf(buf, cap, "Bebe dans %d min", (left + 59) / 60);
    } else {
        snprintf(buf, cap, "Bebe dans %d h %02d", left / 3600,
                 (left % 3600) / 60);
    }
}

/* ------------------------------------------------------------------ */
/* cycle de vie                                                        */
/* ------------------------------------------------------------------ */
/* Pas de barre d'etat : l'ecran entier appartient au compagnon, et la
   bande orange de 50 px qui coiffait la page a disparu.
   La barre de navigation reste en mode « flex » : invisible en temps
   normal, elle se revele en glissant le doigt depuis le bas de l'ecran
   et donne les trois boutons retour / accueil / applications recentes.
   Sans elle, on ne pourrait plus sortir du compagnon. */
AppTamagoshi::AppTamagoshi() :
    ESP_Brookesia_PhoneApp("Tamagoshi", &app_icon_tamagoshi, true, false, true)
{
}

AppTamagoshi::~AppTamagoshi()
{
    if (_tick) {
        lv_timer_del(_tick);
        _tick = nullptr;
    }
    if (_anim) {
        lv_timer_del(_anim);
        _anim = nullptr;
    }
    if (_worker) {
        vTaskDelete(_worker);
        _worker = nullptr;
    }
}

bool AppTamagoshi::init(void)
{
    if (_inited) {
        return true;
    }

#ifdef TAMA_CORETEST
    /* Les tests du coeur tournent sur la montre elle-meme (voir test/coretest.c). */
    tama_coretest_run();
#endif

    tama_store_init();
    const esp_err_t err = tama_store_load(&_st);
    if (err != ESP_OK) {
        const uint32_t id = tama_store_device_id();
        char nm[TAMA_NAME_LEN];
        tama_make_device_name(nm, id);
        tama_state_default(&_st, id, nm);
        tama_store_save(&_st);
    } else {
        const uint32_t id = tama_store_device_id();
        if (_st.device_id == 0) {
            _st.device_id = id;
        }
        if (_st.device_name[0] == '\0') {
            tama_make_device_name(_st.device_name, id);
        }
    }

#ifdef TAMA_DEMO_BABY
    /* Mise au point : neuf bebes deja nes (une silhouette par bebe, teinte
       assortie) et une naissance dans trente secondes. Compile uniquement avec
       -DTAMA_DEMO_BABY=ON ; ecrase la memoire, jamais dans un binaire livre. */
    {
        uint8_t mac[6] = {1, 2, 3, 4, 5, 6};
        if (!tama_has_active_partner(&_st)) {
            tama_marry(&_st, 0x191F4E80u, "Sushi", mac, (uint32_t)time(nullptr));
        }
        tama_pet_t other;
        tama_pet_new(&other, 0x7A5Eu, 0, 1);
        memset(_st.babies, 0, sizeof(_st.babies));
        _st.baby_count = 0;
        for (int i = 0; i < 9; i++) {
            tama_baby_t b;
            tama_baby_make_sym(&b, &_st.pet, &other, 0xD0DEu + (uint32_t)i,
                               _st.device_id);
            if (tama_baby_born(&_st, &b, (uint32_t)time(nullptr))) {
                /* Une silhouette et une teinte par bebe, dans l'ordre, pour
                   que la planche montre les dix formes d'un coup. */
                _st.babies[i].color = (uint8_t)i;
                _st.babies[i].shape = (uint8_t)i;
            }
        }
        tama_baby_t b;
        tama_baby_make_sym(&b, &_st.pet, &other, 0xF00Du, _st.device_id);
        memset(&_st.preg, 0, sizeof(_st.preg));   /* rearme a chaque demarrage */
        if (tama_expect_baby(&_st, &b, (uint32_t)time(nullptr))) {
            _st.preg.due_at = (uint32_t)time(nullptr) + 30;
        }
        tama_store_save(&_st);
        ESP_LOGW(TAG, "MODE DEMO : %u bebes, naissance dans 30 s",
                 (unsigned)_st.baby_count);
    }
#endif

    /* On reprend le dernier partenaire choisi, sinon le conjoint : ce qui a
       ete choisi une fois ne se perd pas a l'extinction. */
    _selected = _st.last_peer;
    if (_selected == 0) {
        const tama_bond_t *b = tama_active_bond(&_st);
        if (b != nullptr) {
            _selected = b->id;
        }
    }

    _cmd_q = xQueueCreate(6, sizeof(Cmd));
    _msg_q = xQueueCreate(8, sizeof(MsgItem));
    _ui_q = xQueueCreate(24, sizeof(UiEvt));
    _confirm_sem = xSemaphoreCreateBinary();

    if (_cmd_q == nullptr || _msg_q == nullptr || _ui_q == nullptr ||
        _confirm_sem == nullptr) {
        ESP_LOGE(TAG, "files FreeRTOS indisponibles");
        return false;
    }

    if (xTaskCreate(worker_entry, "tama", 10240, this, 3, &_worker) != pdPASS) {
        ESP_LOGE(TAG, "tache de travail indisponible");
        return false;
    }

    /* Pourquoi la montre a redemarre la fois precedente : c'est la premiere
       chose a lire quand une action « reboote » au lieu d'agir. */
    const esp_reset_reason_t why = esp_reset_reason();
    static const char *const k_why[] = {
        "inconnu", "allumage", "reset externe", "logiciel", "panic",
        "watchdog d'interruption", "watchdog de tache", "autre watchdog",
        "veille profonde", "tension trop basse", "SDIO", "USB", "JTAG",
        "eFuse", "pic de tension", "coeur bloque",
    };
    const int wi = (int)why;
    ESP_LOGW(TAG, "demarrage precedent : %s (%d)",
             (wi >= 0 && wi < (int)(sizeof(k_why) / sizeof(k_why[0]))) ? k_why[wi] : "?",
             wi);

    _tick = lv_timer_create(on_tick, 100, this);
    _anim = lv_timer_create(on_anim, 60, this);
    _inited = true;

    /* Une grossesse arrive a son terme meme application fermee : c'est ici
       qu'on accouche d'un bebe concu avant l'extinction. L'ecran, lui, ne
       peut rien afficher : on retient qu'il y a une naissance a montrer. */
    if (tick_pregnancy()) {
        _birth_pending = true;
        ESP_LOGI(TAG, "naissance pendant l'extinction : %s",
                 tama_baby_last(&_st) ? tama_baby_last(&_st)->name : "?");
    }

    ESP_LOGI(TAG, "pret : %s, pet %s (%08X), seq %u", _st.device_name,
             _st.pet.name, (unsigned)_st.pet.id, (unsigned)_st.save_seq);
    ESP_LOGI(TAG, "memoire : %u couple(s), partenaire retenu %08X «%s»",
             (unsigned)_st.bond_count, (unsigned)_st.last_peer,
             _st.last_peer_name);
    if (tama_is_pregnant(&_st)) {
        const int left = tama_pregnancy_left(&_st, (uint32_t)time(nullptr));
        ESP_LOGI(TAG, "grossesse : %s (garde %08X) naitra dans %d s (%d min)",
                 _st.preg.baby.name, (unsigned)_st.preg.baby.owner, left,
                 left / 60);
    }
    ESP_LOGI(TAG, "collection : %u / %u bebe(s)", (unsigned)_st.baby_count,
             (unsigned)TAMA_BABY_SLOTS);
    for (int i = 0; i < (int)_st.baby_count; i++) {
        ESP_LOGI(TAG, "  %s : %s, %u / %u PV%s", _st.babies[i].name,
                 tama_perso_name(_st.babies[i].perso),
                 (unsigned)_st.babies[i].hp, (unsigned)TAMA_BABY_HP,
                 _st.babies[i].used ? ", pouvoir utilise" : "");
    }
    /* Un acharnement continue meme montre eteinte : on rattrape au demarrage,
       avant que l'interface ne montre les degats. */
    tama_power_t pw = {};
    if (tama_power_tick(&_st, (uint32_t)time(nullptr), &pw)) {
        tama_store_save(&_st);
        ESP_LOGW(TAG, "acharnement pendant l'extinction : %u bebe(s) en moins",
                 (unsigned)pw.deaths);
    }
    if (_st.eff.kind != 0) {
        ESP_LOGI(TAG, "effet en cours : %s, %d s restantes",
                 tama_perso_name(_st.eff.kind),
                 tama_power_left(&_st, (uint32_t)time(nullptr)));
    }
    ESP_LOGI(TAG, "variante %s, %d images de compagnon", TAMA_VARIANT_NAME,
             pet_frame_count);
    ESP_LOGI(TAG, "animations : divorce %d, mariage %d, combat %d images",
             divorce_frame_count, marry_frame_count, fight_frame_count);
    return true;
}

bool AppTamagoshi::run(void)
{
    _closing = false;
    _running = true;
    _lvgl_task = xTaskGetCurrentTaskHandle();
    _frame = 0;
    if (_pet != nullptr) {
        lv_image_set_src(_pet, &pet_frames[0]);
    }
    if (!_built) {
        build();
    }
    show_page(PAGE_HOME);
    refresh_all();

    /* Une naissance a eu lieu pendant que l'application etait fermee : la
       carte s'affiche a l'ouverture, une fois l'interface construite. */
    if (_birth_pending) {
        _birth_pending = false;
        show_birth();
    }

    if (!_ble_on) {
        post_cmd(OP_BLE_ON, 0);
    }
    /* La recherche part toute seule : plus besoin de la relancer a la main
       apres chaque rallumage. Le scan s'arrete seul au bout de 15 s. */
    post_cmd(OP_SCAN_ON, 0);

    ESP_LOGI(TAG, "run OK : ecran %dx%d", (int)lv_obj_get_width(lv_scr_act()),
             (int)lv_obj_get_height(lv_scr_act()));
#ifdef XZ_TAMATAP
    lv_timer_create(debug_tap0_cb, 2000, this);
    lv_timer_create(debug_tap_back_cb, 3500, this);
#endif
#ifdef XZ_HITPROBE
    lv_timer_create(probe_cb, 2500, this);
#endif
#ifdef XZ_TAMABENCH
    lv_timer_create(bench_cb, 1200, this);
#endif
#ifdef TAMA_SELFTEST
    ESP_LOGW(TAG, "AUTOTEST : actif pour cette compilation");
#endif
    return true;
}

#ifdef TAMA_SELFTEST
/*
 * Autotest du mariage, sans doigt et sans ouvrir l'application : il demarre la
 * radio, attend un pair, puis lance exactement le meme chemin qu'un appui sur
 * « Marier ». Sert a reproduire un plantage avec le journal branche.
 */
void AppTamagoshi::selftest_tick(void)
{
    static int64_t t0 = 0;
    static int phase = 0;
    const int64_t now = esp_timer_get_time();
    if (t0 == 0) {
        t0 = now;
        ESP_LOGW(TAG, "AUTOTEST arme (l'application n'a pas besoin d'etre ouverte)");
    }
    const int64_t dt = now - t0;

    if (phase == 0 && dt > 2000000) {
        phase = 1;
        if (!_ble_on) {
            const char *adv = (_st.pet.name[0] != '\0') ? _st.pet.name : _st.device_name;
            _ble_on = (tama_ble_start(_st.device_id, adv, _st.net_hash, on_peer_cb,
                                      on_msg_cb, this) == ESP_OK);
            ESP_LOGW(TAG, "AUTOTEST : BLE %s", _ble_on ? "demarre" : "indisponible");
        }
        tama_ble_scan(true);
        _last_scan_ms = (uint32_t)(esp_timer_get_time() / 1000) + 20000;
    }

    /* Les pairs arrivent par la file d'interface ; personne ne la vide ici. */
    UiEvt ev;
    while (xQueueReceive(_ui_q, &ev, 0) == pdTRUE) {
        if (ev.kind == UI_PEER) {
            bool known = false;
            for (int i = 0; i < _peer_count; i++) {
                if (_peers[i].id == ev.a) {
                    known = true;
                }
            }
            if (!known && _peer_count < 8) {
                _peers[_peer_count].id = ev.a;
                _peers[_peer_count].rssi = (int8_t)ev.b;
                snprintf(_peers[_peer_count].name, sizeof(_peers[_peer_count].name),
                         "%.11s", ev.text);
                _peer_count++;
                ESP_LOGW(TAG, "AUTOTEST : pair vu %s (%08X)", ev.text, (unsigned)ev.a);
            }
        }
    }

    if (phase == 1 && dt > 5000000) {
        phase = 2;
        _no_ui = true;
        /* On se met exactement dans la peau de la montre qui RECOIT une
           demande et dont personne ne touche l'ecran : la carte s'affiche,
           la reponse attend 25 s, puis la montre renvoie son refus. */
        tama_msg_t m;
        fill_pet(&m, TAMA_MSG_MARRY_REQ);
        m.seq = 0x1234;
        snprintf(m.name, sizeof(m.name), "Test");
        /* L'autre montre : le partenaire retenu, sinon l'identifiant de la
           montre d'en face. Jamais le sien. */
        uint32_t peer = _st.last_peer;
        if (peer == 0 || peer == _st.device_id) {
            peer = (_st.device_id == 0x9AAC9B5Au) ? 0x191F4E80u : 0x9AAC9B5Au;
        }
        m.src = peer;
        ESP_LOGW(TAG, "AUTOTEST : demande recue de %08X, personne ne repond",
                 (unsigned)peer);
        handle_msg(&m, peer);
        ESP_LOGW(TAG, "AUTOTEST : retour de handle_msg, aucun plantage");
    }
    if (phase == 1 && dt > 90000000) {
        phase = 3;
        ESP_LOGE(TAG, "AUTOTEST : abandon, aucun pair (%d)", _peer_count);
    }
}
#endif

bool AppTamagoshi::back(void)
{
    if (_closing) {
        return true;
    }
    _closing = true;
    _running = false;
    _busy = false;

    if (_ble_on) {
        tama_ble_stop();
        _ble_on = false;
    }

    tama_store_save(&_st);

    if (_root) {
        lv_obj_del(_root);
        _root = nullptr;
    }
    _home = _net = _baby = nullptr;
    _pet = nullptr;
    _lbl_name = _lbl_status = _lbl_memory = nullptr;
    _toast = nullptr;
    _net_body = _net_status = _net_list = nullptr;
    _net_kb = _net_ta = nullptr;
    _baby_body = nullptr;
    _baby_count = nullptr;
    _preg_lbl = _preg_bar = _preg_sub = nullptr;
    _disc = _disc_list = _disc_hint = nullptr;
    _ov = nullptr;
    _ov_card = _ov_title = _ov_img = nullptr;
    _ov_baby = _ov_big = _ov_msg = nullptr;
    _ov_yes = _ov_yes_lbl = _ov_no = _ov_no_lbl = nullptr;
    _ov_frames = nullptr;
    _ov_count = 0;
    _hide = nullptr;
    _hide_dist = _hide_state = _hide_bar = _hide_dbm = _hide_hint = nullptr;
    _beep_period = 0;
    _beep_run = false;
    /* Laisse la tache de bip rendre le codec avant que l'objet disparaisse. */
    for (int i = 0; i < 40 && _beep_task != nullptr; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    _built = false;

    ESP_LOGI(TAG, "back OK : seq %u", (unsigned)_st.save_seq);
    ESP_BROOKESIA_CHECK_FALSE_RETURN(notifyCoreClosed(), false,
                                     "notifyCoreClosed a echoue");
    return true;
}

bool AppTamagoshi::pause(void)
{
    _beep_period = 0;
    if (_ble_on) {
        tama_ble_stop();
        _ble_on = false;
    }
    /* Quitter l'application (autre appli, mise en veille) est aussi un moment
       ou l'on peut perdre le courant : on ecrit l'etat. */
    tama_store_save(&_st);
    return true;
}

bool AppTamagoshi::resume(void)
{
    if (_running && !_ble_on) {
        post_cmd(OP_BLE_ON, 0);
    }
    post_cmd(OP_SCAN_ON, 0);
    if (_page == PAGE_HIDE) {
        hide_enter();
    }
    /* Un acharnement continue pendant qu'on etait ailleurs : on rattrape. */
    tick_power();
    refresh_all();
    return true;
}

/* ------------------------------------------------------------------ */
/* construction de l'interface                                         */
/* ------------------------------------------------------------------ */
void AppTamagoshi::build(void)
{
    _scr_h = (int)lv_obj_get_height(lv_scr_act());
    ESP_LOGI(TAG, "construction : zone utile %dx%d", SCR_W, _scr_h);

    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(lv_scr_act(), LV_OPA_COVER, 0);
    lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_SCROLLABLE);

    _root = mk_box(lv_scr_act(), 0, 0, SCR_W, _scr_h, COL_BG, 0);
    lv_obj_add_flag(_root, LV_OBJ_FLAG_CLICKABLE);

    build_home();

    /* Les pages reseau/bebe et les surcouches (decouverte, animation
       d'action) sont construites a la demande : au premier affichage
       seulement. C'est ce qui evite d'invalider une centaine de zones d'un
       coup a l'ouverture, qui saturait la file du pilote QSPI (bandes
       striees). */
    _net = nullptr;
    _baby = nullptr;
    _disc = nullptr;
    _ov = nullptr;
    _ov_card = nullptr;
    _ov_title = nullptr;
    _ov_img = nullptr;
    _ov_baby = nullptr;
    _ov_big = nullptr;
    _ov_msg = nullptr;
    _ov_yes = nullptr;
    _ov_yes_lbl = nullptr;
    _ov_no = nullptr;
    _ov_no_lbl = nullptr;
    _ov_frames = nullptr;
    _ov_count = 0;

    _built = true;
}

/*
 * Surcouche animee des actions. Une seule carte sert au mariage, au combat et
 * au divorce : titre, animation propre a la montre (compilee dans le
 * firmware), message, et zero, un ou deux boutons.
 *
 *   demande  -> « J'accepte » / « Refuser »   (c'est l'autre montre qui choisit)
 *   attente  -> aucun bouton                  (ma demande est partie)
 *   resultat -> « Fermer »                    (c'est fait)
 */
/* Caractere d'un bebe par son identifiant, 0 s'il a disparu. */
static uint8_t perso_of(const tama_state_t *s, uint32_t id)
{
    const int i = tama_baby_find(s, id);
    return (i >= 0) ? s->babies[i].perso : 0;
}

void AppTamagoshi::build_overlay(void)
{
    _ov = mk_box(_root, 0, 0, SCR_W, _scr_h, 0x000000, 0);
    lv_obj_set_style_bg_opa(_ov, LV_OPA_70, 0);
    lv_obj_add_flag(_ov, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(_ov, LV_OBJ_FLAG_HIDDEN);

    _ov_card = mk_box(_ov, 35, (_scr_h - 392) / 2, 340, 392, COL_CARD, 18);
    lv_obj_set_style_border_width(_ov_card, 1, 0);
    lv_obj_set_style_border_color(_ov_card, lv_color_hex(COL_PINK), 0);
    lv_obj_set_style_border_opa(_ov_card, LV_OPA_50, 0);

    _ov_title = mk_label(_ov_card, "", &lv_font_montserrat_20, COL_TEXT);
    lv_obj_align(_ov_title, LV_ALIGN_TOP_MID, 0, 8);

    _ov_img = lv_image_create(_ov_card);
    lv_obj_align(_ov_img, LV_ALIGN_TOP_MID, 0, 40);

    /* Le nouveau-ne, dessine en grand : sa silhouette et sa teinte disent
       tout de suite de qui il s'agit, la ou l'animation du compagnon ne
       montrait qu'une teinte. */
    _ov_baby = mk_box(_ov_card, 0, 0, 150, 150, COL_BG, 0);
    lv_obj_set_style_bg_opa(_ov_baby, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(_ov_baby, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(_ov_baby, LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_add_flag(_ov_baby, LV_OBJ_FLAG_HIDDEN);

    _ov_big = mk_label(_ov_card, "", &lv_font_montserrat_26, COL_TEXT);
    lv_obj_set_width(_ov_big, 300);
    lv_obj_set_style_text_align(_ov_big, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(_ov_big, 20, 236);
    lv_obj_add_flag(_ov_big, LV_OBJ_FLAG_HIDDEN);

    /* Ligne du milieu : le caractere et les points de vie, sur la fiche d'un
       bebe. Cachee ailleurs. */
    _ov_sub = mk_label(_ov_card, "", &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(_ov_sub, 300);
    lv_obj_set_style_text_align(_ov_sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(_ov_sub, 20, 266);
    lv_obj_add_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);

    /* La zone des animations de pouvoir : meme place que le bebe en grand,
       l'un remplace l'autre selon la carte. */
    _fx = mk_box(_ov_card, 0, 0, 150, 150, COL_BG, 0);
    lv_obj_set_style_bg_opa(_fx, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(_fx, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(_fx, LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_add_flag(_fx, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_add_flag(_fx, LV_OBJ_FLAG_HIDDEN);

    _ov_msg = mk_label(_ov_card, "", &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(_ov_msg, 300);
    lv_obj_set_style_text_align(_ov_msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(_ov_msg, 20, 238);

    _ov_yes = mk_box(_ov_card, 90, 326, 160, 44, 0x2E7D5B, 12);
    lv_obj_add_flag(_ov_yes, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(_ov_yes, on_overlay_yes, LV_EVENT_CLICKED, this);
    _ov_yes_lbl = mk_label(_ov_yes, "Fermer", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_center(_ov_yes_lbl);

    _ov_no = mk_box(_ov_card, 176, 326, 148, 44, 0x5A2740, 12);
    lv_obj_add_flag(_ov_no, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(_ov_no, on_overlay_no, LV_EVENT_CLICKED, this);
    _ov_no_lbl = mk_label(_ov_no, "Refuser", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_center(_ov_no_lbl);
}

void AppTamagoshi::show_overlay(int mode, const char *msg, int result)
{
    if (_ov == nullptr) {
        build_overlay();
    }
    if (_ov == nullptr) {
        return;
    }

    _ov_mode = mode;
    _ov_frame = 0;

    const char *titre = "";
    uint32_t accent = COL_PINK;
    const lv_image_dsc_t *frames = marry_frames;
    int count = marry_frame_count;
    const char *yes = nullptr;          /* nullptr : aucun bouton vert */
    const char *no = nullptr;           /* nullptr : un seul bouton     */
    const char *big = nullptr;
    uint32_t big_col = COL_TEXT;

    switch (mode) {
    case OV_MARRY_WAIT:
        /* On peut toujours fermer : la carte ne doit jamais emprisonner
           l'ecran pendant l'attente. */
        titre = "Mariage";
        yes = "Fermer";
        break;
    case OV_MARRY_REQ:
        titre = "Mariage";
        yes = "J'accepte";
        no = "Refuser";
        break;
    case OV_MARRY_OK:
        titre = "Maries !";
        yes = "Fermer";
        break;
    case OV_MARRY_NO:
        /* Refus, ou pas de reponse : la carte reste, avec « Fermer », pour que
           celui qui a demande sache ou il en est. */
        titre = "Mariage";
        yes = "Fermer";
        break;
    case OV_FIGHT_WAIT:
        titre = "Combat";
        accent = COL_RED;
        frames = fight_frames;
        count = fight_frame_count;
        yes = "Fermer";
        break;
    case OV_FIGHT_REQ:
        titre = "Combat";
        accent = COL_RED;
        frames = fight_frames;
        count = fight_frame_count;
        yes = "Accepter";
        no = "Refuser";
        break;
    case OV_FIGHT_RES:
        titre = "Combat";
        accent = COL_RED;
        frames = fight_frames;
        count = fight_frame_count;
        yes = "Fermer";
        big = (result > 0) ? "GAGNE" : (result < 0 ? "EGALITE" : "PERDU");
        big_col = (result > 0) ? COL_GREEN : (result < 0 ? COL_YELLOW : COL_RED);
        break;
    case OV_FIGHT_NO:
        titre = "Combat";
        accent = COL_RED;
        frames = fight_frames;
        count = fight_frame_count;
        yes = "Fermer";
        break;
    case OV_DIVORCE:
    default:
        titre = "Divorce";
        accent = COL_RED;
        frames = divorce_frames;
        count = divorce_frame_count;
        yes = "Fermer";
        break;
    case OV_BABY: {
        /* Le nouveau-ne se montre lui-meme : sa silhouette, sa teinte, son
           nom. C'est le seul moment ou on le voit en grand. */
        const tama_baby_t *b = tama_baby_last(&_st);
        titre = "Naissance !";
        accent = (b != nullptr) ? tama_color_rgb(b->color) : COL_YELLOW;
        frames = nullptr;
        count = 0;
        yes = "Fermer";
        big = (b != nullptr) ? b->name : nullptr;
        big_col = accent;
        break;
    }
    case OV_BABY_CARD: {
        /* La fiche du bebe : qui il est, comment il va, et ce qu'il peut
           faire. « Activer » n'apparait que s'il lui reste son pouvoir. */
        const int i = tama_baby_find(&_st, _sel_baby);
        const tama_baby_t *b = (i >= 0) ? &_st.babies[i] : nullptr;
        titre = "Bebe";
        accent = (b != nullptr) ? tama_color_rgb(b->color) : COL_PINK;
        frames = nullptr;
        count = 0;
        big = (b != nullptr) ? b->name : nullptr;
        big_col = accent;
        yes = (b != nullptr && tama_baby_can_act(&_st, b->id)) ? "Activer"
                                                              : nullptr;
        no = "Fermer";
        break;
    }
    case OV_POWER_ASK:
        /* Une attaque ne part pas sur un doigt maladroit : on redemande. */
        titre = "Pouvoir";
        accent = tama_perso_rgb(perso_of(&_st, _sel_baby));
        frames = nullptr;
        count = 0;
        no = "Annuler";
        yes = "Confirmer";
        break;
    case OV_POWER_RUN:
        /* L'animation du pouvoir, et son bilan. */
        titre = "Pouvoir";
        accent = tama_perso_rgb(perso_of(&_st, _sel_baby));
        frames = nullptr;
        count = 0;
        yes = "Fermer";
        break;
    case OV_POWER_MIRROR:
        /* Le pouvoir de l'autre montre : meme animation, meme carte, et le
           nom de son compagnon en grand. Rien n'est applique ici. */
        titre = "Pouvoir";
        accent = tama_perso_rgb(_power_kind);
        frames = nullptr;
        count = 0;
        yes = "Fermer";
        big = (_far_name[0] != '\0') ? _far_name : nullptr;
        big_col = accent;
        break;
    }

    _ov_frames = frames;
    _ov_count = (frames != nullptr) ? count : 0;
    _fx_kind = (mode == OV_POWER_RUN) ? (int)perso_of(&_st, _sel_baby)
               : (mode == OV_POWER_MIRROR) ? (int)_power_kind
                                           : 0;

    if (_ov_title != nullptr) {
        lv_label_set_text(_ov_title, titre);
        lv_obj_set_style_text_color(_ov_title, lv_color_hex(accent), 0);
    }
    if (_ov_card != nullptr) {
        lv_obj_set_style_border_color(_ov_card, lv_color_hex(accent), 0);
    }
    if (_ov_img != nullptr) {
        if (_ov_count > 0) {
            lv_image_set_src(_ov_img, &_ov_frames[0]);
            lv_obj_set_style_image_recolor_opa(_ov_img, LV_OPA_TRANSP, 0);
            lv_obj_remove_flag(_ov_img, LV_OBJ_FLAG_HIDDEN);
        } else {
            /* Carte sans animation (naissance) : l'image laisse la place. */
            lv_obj_add_flag(_ov_img, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (_fx != nullptr) {
        if (mode == OV_POWER_RUN || mode == OV_POWER_MIRROR) {
            fx_play(_fx_kind, accent);
        } else {
            fx_stop();
        }
    }
    if (_ov_baby != nullptr) {
        /* Sur la carte de naissance, c'est le dernier ne ; sur une fiche, le
           bebe choisi. Pendant l'animation d'un pouvoir, l'animation prend sa
           place. */
        const tama_baby_t *shown = nullptr;
        if (mode == OV_BABY) {
            shown = tama_baby_last(&_st);
        } else if (mode == OV_BABY_CARD || mode == OV_POWER_ASK) {
            const int i = tama_baby_find(&_st, _sel_baby);
            if (i >= 0) {
                shown = &_st.babies[i];
            }
        }
        if (shown != nullptr) {
            lv_obj_clean(_ov_baby);
            draw_baby_face(_ov_baby, 0, 0, 150, tama_color_rgb(shown->color),
                           shown->shape);
            lv_obj_remove_flag(_ov_baby, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(_ov_baby, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (_ov_sub != nullptr) {
        if (mode == OV_BABY) {
            /* Le caractere se decouvre a la naissance : c'est la surprise du
               jour, et il ne changera plus. */
            const tama_baby_t *nb = tama_baby_last(&_st);
            if (nb != nullptr) {
                char sb[48];
                snprintf(sb, sizeof(sb), "%s - %u / %u PV",
                         tama_perso_name(nb->perso), (unsigned)nb->hp,
                         (unsigned)TAMA_BABY_HP);
                lv_label_set_text(_ov_sub, sb);
                lv_obj_set_style_text_color(
                    _ov_sub, lv_color_hex(tama_perso_rgb(nb->perso)), 0);
                lv_obj_remove_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (mode == OV_BABY_CARD || mode == OV_POWER_ASK) {
            const int i = tama_baby_find(&_st, _sel_baby);
            if (i >= 0) {
                char sb[48];
                snprintf(sb, sizeof(sb), "%s - %u / %u PV",
                         tama_perso_name(_st.babies[i].perso),
                         (unsigned)_st.babies[i].hp,
                         (unsigned)TAMA_BABY_HP);
                lv_label_set_text(_ov_sub, sb);
                lv_obj_set_style_text_color(
                    _ov_sub, lv_color_hex(tama_perso_rgb(_st.babies[i].perso)),
                    0);
                lv_obj_remove_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);
            }
        } else {
            lv_obj_add_flag(_ov_sub, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (_ov_big != nullptr) {
        if (big != nullptr) {
            lv_label_set_text(_ov_big, big);
            lv_obj_set_style_text_color(_ov_big, lv_color_hex(big_col), 0);
            lv_obj_remove_flag(_ov_big, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(_ov_big, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (_ov_msg != nullptr) {
        lv_label_set_text(_ov_msg, (msg != nullptr) ? msg : "");
        /* Sans verdict, le texte remonte sous l'image. */
        lv_obj_set_pos(_ov_msg, 20, (big != nullptr) ? 292 : 238);
    }

    /* Boutons : deux pour une demande, un pour un resultat, aucun pendant
       l'attente. */
    if (_ov_yes != nullptr) {
        if (yes == nullptr) {
            lv_obj_add_flag(_ov_yes, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_pos(_ov_yes, (no != nullptr) ? 16 : 90, 326);
            lv_obj_set_size(_ov_yes, (no != nullptr) ? 148 : 160, 44);
            if (_ov_yes_lbl != nullptr) {
                lv_label_set_text(_ov_yes_lbl, yes);
                lv_obj_center(_ov_yes_lbl);
            }
            lv_obj_remove_flag(_ov_yes, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (_ov_no != nullptr) {
        if (no == nullptr) {
            lv_obj_add_flag(_ov_no, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (_ov_no_lbl != nullptr) {
                lv_label_set_text(_ov_no_lbl, no);
                lv_obj_center(_ov_no_lbl);
            }
            lv_obj_remove_flag(_ov_no, LV_OBJ_FLAG_HIDDEN);
        }
    }

    lv_obj_remove_flag(_ov, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(_ov);
}

void AppTamagoshi::hide_overlay(void)
{
    fx_stop();
    if (_ov != nullptr) {
        lv_obj_add_flag(_ov, LV_OBJ_FLAG_HIDDEN);
    }
}

void AppTamagoshi::post_overlay(int mode, const char *msg, int result)
{
    if (_ui_q == nullptr) {
        return;
    }
    UiEvt ev = {};
    ev.kind = UI_OVERLAY;
    ev.a = (uint32_t)mode;
    ev.b = result;
    snprintf(ev.text, sizeof(ev.text), "%s", (msg != nullptr) ? msg : "");
    xQueueSend(_ui_q, &ev, 0);
}

void AppTamagoshi::post_overlay_hide(void)
{
    if (_ui_q == nullptr) {
        return;
    }
    UiEvt ev = {};
    ev.kind = UI_OV_HIDE;
    xQueueSend(_ui_q, &ev, 0);
}

void AppTamagoshi::on_overlay_yes(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    if (self == nullptr) {
        return;
    }
    const int mode = self->_ov_mode;
    self->hide_overlay();

    if (mode == OV_BABY_CARD) {
        /* « Activer » : les attaques redemandent confirmation, les trois
           autres caracteres partent directement. */
        const uint32_t id = self->_sel_baby;
        if (!tama_baby_can_act(&self->_st, id)) {
            return;
        }
        const uint8_t perso = perso_of(&self->_st, id);
        self->_power_kind = perso;
        if (perso == TAMA_PERSO_PIRANHA || perso == TAMA_PERSO_TERRO) {
            self->show_overlay(OV_POWER_ASK,
                               (perso == TAMA_PERSO_PIRANHA)
                                   ? "Ce bebe va attaquer la collection.\n"
                                     "Il n'y a pas de retour en arriere."
                                   : "Ce bebe va exploser, et mourir.\n"
                                     "Il n'y a pas de retour en arriere.",
                               0);
        } else {
            self->fire_power(id);
        }
        return;
    }
    if (mode == OV_POWER_ASK) {
        self->fire_power(self->_sel_baby);
        return;
    }
    if (mode == OV_MARRY_REQ || mode == OV_FIGHT_REQ) {
        /* C'est la reponse attendue par la tache de travail. */
        self->_confirm_ok = true;
        xSemaphoreGive(self->_confirm_sem);
        return;
    }
    if (mode == OV_MARRY_WAIT || mode == OV_FIGHT_WAIT) {
        /* « Fermer » pendant l'attente : on l'arrete vraiment, au lieu de
           laisser la tache de travail attendre une reponse dans le vide. */
        self->_abort_wait = true;
        self->refresh_home();
        return;
    }
    if (mode == OV_DIVORCE) {
        /* La memoire est deja effacee : retour au compagnon, celibataire.
           On rafraichit tout de suite, sinon l'etiquette garderait le nom de
           l'ancien partenaire jusqu'au prochain evenement. */
        self->show_page(PAGE_HOME);
        self->refresh_home();
        self->post_cmd(OP_SCAN_ON, 0);
        return;
    }
    if (mode == OV_BABY) {
        /* La naissance est deja enregistree : on remet la collection a jour
           et on revient a l'accueil. */
        self->refresh_all();
        self->show_page(PAGE_HOME);
        return;
    }
    if (mode == OV_POWER_RUN || mode == OV_POWER_MIRROR ||
        mode == OV_BABY_CARD) {
        /* On referme sans quitter la collection : c'est la qu'on veut rester
           pour voir qui est encore la. */
        self->fx_stop();
        if (self->_page == PAGE_BABY) {
            self->refresh_baby();
        }
        return;
    }
    self->refresh_home();
}

void AppTamagoshi::on_overlay_no(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    if (self == nullptr) {
        return;
    }
    const int mode = self->_ov_mode;
    self->hide_overlay();
    if (mode == OV_POWER_ASK) {
        /* « Annuler » : on revient a la fiche, le pouvoir est intact. */
        self->show_baby_card(self->_sel_baby);
        return;
    }
    if (mode != OV_MARRY_REQ && mode != OV_FIGHT_REQ) {
        return;
    }
    self->_confirm_ok = false;
    xSemaphoreGive(self->_confirm_sem);
}

void AppTamagoshi::show_divorce(bool notify)
{
    const tama_bond_t *b = tama_active_bond(&_st);
    const uint32_t peer = (b != nullptr) ? b->id : _selected;

    show_overlay(OV_DIVORCE,
                 notify ? "Tu divorces.\nLa memoire du couple est effacee."
                        : "Ton partenaire a demande\nle divorce. Memoire effacee.",
                 0);
    if (notify) {
        post_cmd(OP_DIVORCE, peer);
    }
}

/* ------------------------------------------------------------------ */
/* pouvoirs : fiche, confirmation, animation, bilan                    */
/* ------------------------------------------------------------------ */

/* Une phrase par caractere, pour la fiche. Court : la carte fait 300 px. */
static const char *const k_perso_hint[TAMA_PERSO_COUNT + 1] = {
    "",
    "Tue un bebe toutes les 10 minutes,\npendant une demi-heure.",
    "Ne fait rien du tout.\nC'est deja beaucoup.",
    "Explose : -80 % a tous les autres,\net elle y reste.",
    "Rend tous ses points de vie\na toute la collection.",
    "Protege la collection\ndes attaques pendant 30 minutes.",
};

static void fx_anim_scale(void *var, int32_t v)
{
    lv_obj_set_style_transform_scale((lv_obj_t *)var, v, 0);
}

/* Un anneau au centre, qui grossit et s'efface. */
static void fx_ring(lv_obj_t *parent, uint32_t col, int w, int delay,
                    int dur, int from, int to)
{
    lv_obj_t *r = mk_ring(parent, 0, 0, 100, col, w);
    lv_obj_align(r, LV_ALIGN_CENTER, 0, 0);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, r);
    lv_anim_set_exec_cb(&a, fx_anim_scale);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, (uint32_t)dur);
    lv_anim_set_delay(&a, (uint32_t)delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    lv_anim_init(&a);
    lv_anim_set_var(&a, r);
    lv_anim_set_exec_cb(&a, fx_anim_opa);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&a, (uint32_t)dur);
    lv_anim_set_delay(&a, (uint32_t)delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

/* Une petite tache qui monte et s'efface (etincelle, goutte, poussiere). */
static void fx_spark(lv_obj_t *parent, uint32_t col, int x, int y, int d,
                     int dy, int delay, int dur)
{
    lv_obj_t *s = mk_box(parent, x, y, d, d, col, d / 2);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s);
    lv_anim_set_exec_cb(&a, fx_anim_y);
    lv_anim_set_values(&a, y, y + dy);
    lv_anim_set_duration(&a, (uint32_t)dur);
    lv_anim_set_delay(&a, (uint32_t)delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    lv_anim_init(&a);
    lv_anim_set_var(&a, s);
    lv_anim_set_exec_cb(&a, fx_anim_opa);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&a, (uint32_t)dur);
    lv_anim_set_delay(&a, (uint32_t)delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

/* L'animation du pouvoir qui part. Une par caractere, tres simple : deux
   machoires qui claquent, trois points qui s'envolent, une explosion, un
   soleil qui pulse, des anneaux de protection. */
void AppTamagoshi::fx_play(int kind, uint32_t color)
{
    if (_fx == nullptr) {
        return;
    }
    lv_obj_clean(_fx);
    lv_obj_remove_flag(_fx, LV_OBJ_FLAG_HIDDEN);
    _fx_kind = kind;
    const uint32_t col = (kind == TAMA_PERSO_NEUTRE) ? COL_DIM : color;

    switch (kind) {
    case TAMA_PERSO_PIRANHA: {
        lv_obj_t *up = lv_arc_create(_fx);
        lv_obj_align(up, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_size(up, 110, 110);
        lv_obj_remove_style(up, NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_opa(up, LV_OPA_TRANSP, LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(up, 12, LV_PART_MAIN);
        lv_obj_set_style_arc_color(up, lv_color_hex(col), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(up, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_remove_flag(up, LV_OBJ_FLAG_CLICKABLE);
        lv_arc_set_bg_angles(up, 180, 360);

        lv_obj_t *dn = lv_arc_create(_fx);
        lv_obj_align(dn, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_size(dn, 110, 110);
        lv_obj_remove_style(dn, NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_opa(dn, LV_OPA_TRANSP, LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(dn, 12, LV_PART_MAIN);
        lv_obj_set_style_arc_color(dn, lv_color_hex(col), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(dn, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_remove_flag(dn, LV_OBJ_FLAG_CLICKABLE);
        lv_arc_set_bg_angles(dn, 0, 180);

        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, up);
        lv_anim_set_exec_cb(&a, fx_jaw_up);
        lv_anim_set_values(&a, 0, 38);
        lv_anim_set_duration(&a, 150);
        lv_anim_set_playback_duration(&a, 150);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);

        lv_anim_init(&a);
        lv_anim_set_var(&a, dn);
        lv_anim_set_exec_cb(&a, fx_jaw_dn);
        lv_anim_set_values(&a, 0, 38);
        lv_anim_set_duration(&a, 150);
        lv_anim_set_playback_duration(&a, 150);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);

        /* Trois gouttes qui tombent du coin de la machoire. */
        fx_spark(_fx, col, 96, 74, 8, 40, 120, 500);
        fx_spark(_fx, col, 112, 82, 6, 34, 260, 460);
        fx_spark(_fx, col, 82, 86, 5, 30, 380, 420);
        break;
    }
    case TAMA_PERSO_NEUTRE: {
        /* Trois « z » qui s'envolent : il dort, il ne fait rien. */
        static const char *const k_z[3] = {"z", "z", "z"};
        static const int k_zy[3] = {96, 76, 58};
        static const int k_zx[3] = {52, 66, 82};
        static const int k_zd[3] = {18, 14, 11};
        for (int i = 0; i < 3; i++) {
            lv_obj_t *l = mk_label(_fx, k_z[i],
                                   (i == 0) ? &lv_font_montserrat_26
                                            : &lv_font_montserrat_20,
                                   col);
            lv_obj_set_pos(l, k_zx[i], k_zy[i]);
            lv_obj_set_style_text_opa(l, LV_OPA_TRANSP, 0);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, l);
            lv_anim_set_exec_cb(&a, fx_anim_y);
            lv_anim_set_values(&a, k_zy[i], k_zy[i] - 46);
            lv_anim_set_duration(&a, 900);
            lv_anim_set_delay(&a, (uint32_t)(i * 160));
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);

            lv_anim_init(&a);
            lv_anim_set_var(&a, l);
            lv_anim_set_exec_cb(&a, fx_anim_opa);
            lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
            lv_anim_set_duration(&a, 150);
            lv_anim_set_delay(&a, (uint32_t)(i * 160 + 520));
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
            (void)k_zd;
        }
        break;
    }
    case TAMA_PERSO_TERRO: {
        /* L'explosion : trois ondes et un eclat central. */
        fx_ring(_fx, col, 6, 0, 620, 256, 600);
        fx_ring(_fx, col, 4, 110, 620, 256, 560);
        fx_ring(_fx, 0xFFC94A, 3, 220, 560, 256, 520);
        lv_obj_t *core = mk_box(_fx, 0, 0, 26, 26, 0xFFF2C0, 13);
        lv_obj_align(core, LV_ALIGN_CENTER, 0, 0);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, core);
        lv_anim_set_exec_cb(&a, fx_anim_opa);
        lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
        lv_anim_set_duration(&a, 420);
        lv_anim_set_playback_duration(&a, 80);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
        for (int i = 0; i < 6; i++) {
            const int ang = i * 60;
            const int sx = 75 + (int)(34 * cosf(ang * 0.01745f));
            const int sy = 75 + (int)(34 * sinf(ang * 0.01745f));
            fx_spark(_fx, col, sx, sy, 7, (sy < 75) ? -26 : 26, 60 + i * 30, 520);
        }
        break;
    }
    case TAMA_PERSO_SOLAIRE: {
        /* Le soleil : un disque qui pulse, et des etincelles qui montent. */
        lv_obj_t *sun = mk_ring(_fx, 50, 50, 50, col, 8);
        lv_obj_align(sun, LV_ALIGN_CENTER, 0, -6);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, sun);
        lv_anim_set_exec_cb(&a, fx_anim_scale);
        lv_anim_set_values(&a, 256, 420);
        lv_anim_set_duration(&a, 420);
        lv_anim_set_playback_duration(&a, 420);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
        for (int i = 0; i < 6; i++) {
            const int x = 26 + i * 20;
            fx_spark(_fx, col, x, 104 - (i % 3) * 6, 6, -54, i * 90, 640);
        }
        break;
    }
    case TAMA_PERSO_AURA:
    default: {
        /* La protection : des anneaux qui battent, larges et lents. */
        fx_ring(_fx, col, 5, 0, 900, 256, 620);
        fx_ring(_fx, col, 4, 260, 900, 256, 580);
        fx_ring(_fx, col, 3, 520, 900, 256, 540);
        break;
    }
    }
}

void AppTamagoshi::fx_stop(void)
{
    if (_fx == nullptr) {
        return;
    }
    lv_obj_clean(_fx);
    lv_obj_add_flag(_fx, LV_OBJ_FLAG_HIDDEN);
    _fx_kind = 0;
}

void AppTamagoshi::decorate_cell(lv_obj_t *cell, lv_obj_t *face, int index)
{
    if (cell == nullptr || face == nullptr || index < 0 ||
        index >= (int)_st.baby_count) {
        return;
    }
    const tama_baby_t *b = &_st.babies[index];

    /* Tout le monde respire : deux pixels de rayon, tres lentement, et avec
       un decalage par vignette pour que la collection ne batte pas en choeur.
       C'est ce qui fait vivre la page quand rien ne se passe. */
    pulse_forever(face, fx_anim_scale, 252, 268, 2400,
                  (uint32_t)index * 210u);

    const bool shield = (_st.eff.kind == TAMA_PERSO_AURA);
    const bool bite = (_st.eff.kind == TAMA_PERSO_PIRANHA);

    uint32_t victim = 0;
    if (bite) {
        for (int i = 0; i < (int)_st.baby_count; i++) {
            if (_st.babies[i].id != _st.eff.author && _st.babies[i].hp > 0) {
                victim = _st.babies[i].id;
                break;
            }
        }
    }

    if (shield) {
        /* L'aura : un halo qui bat autour de chaque vignette. */
        lv_obj_set_style_border_width(cell, 2, 0);
        lv_obj_set_style_border_color(
            cell, lv_color_hex(tama_perso_rgb(TAMA_PERSO_AURA)), 0);
        pulse_forever(cell, fx_anim_border, 60, 235, 900, 0);
    } else if (bite && b->id == victim) {
        /* La victime tremble tant que la piranha s'acharne. */
        const int x = (int)lv_obj_get_x(cell);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, cell);
        lv_anim_set_exec_cb(&a, fx_anim_x);
        lv_anim_set_values(&a, x - 3, x + 3);
        lv_anim_set_duration(&a, 70);
        lv_anim_set_playback_duration(&a, 70);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_linear);
        lv_anim_start(&a);
    } else if (bite && b->id == _st.eff.author) {
        /* La piranha, elle, a le contour qui clignote : on sait qui mord. */
        lv_obj_set_style_border_width(cell, 2, 0);
        lv_obj_set_style_border_color(
            cell, lv_color_hex(tama_perso_rgb(TAMA_PERSO_PIRANHA)), 0);
        pulse_forever(cell, fx_anim_border, 40, 240, 320, 0);
    }

    /* Un pouvoir instantane (explosion, soin, rien) : une onde traverse la
       collection, une vignette apres l'autre. */
    if (_wave) {
        lv_obj_set_style_border_width(cell, 2, 0);
        lv_obj_set_style_border_color(
            cell, lv_color_hex(tama_perso_rgb(_power_kind)), 0);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, cell);
        lv_anim_set_exec_cb(&a, fx_anim_border);
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_duration(&a, 170);
        lv_anim_set_playback_duration(&a, 320);
        lv_anim_set_delay(&a, (uint32_t)index * 90u);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
}

void AppTamagoshi::show_baby_card(uint32_t baby_id)
{
    const int i = tama_baby_find(&_st, baby_id);
    if (i < 0) {
        return;
    }
    _sel_baby = baby_id;
    _power_kind = _st.babies[i].perso;
    char msg[96];
    if (tama_baby_can_act(&_st, baby_id)) {
        snprintf(msg, sizeof(msg), "%s", k_perso_hint[_st.babies[i].perso]);
    } else {
        snprintf(msg, sizeof(msg), "Son pouvoir a deja servi.");
    }
    show_overlay(OV_BABY_CARD, msg, 0);
}

void AppTamagoshi::show_power_result(uint32_t baby_id, const tama_power_t *r)
{
    _sel_baby = baby_id;
    char msg[112];
    if (r == nullptr) {
        msg[0] = '\0';
    } else if (r->blocked) {
        snprintf(msg, sizeof(msg),
                 "Une aura a tout absorbe.\nPersonne n'a ete touche.");
    } else if (r->kind == TAMA_PERSO_PIRANHA) {
        snprintf(msg, sizeof(msg),
                 "Elle mord : -%d PV par minute,\nun bebe tous les dix minutes.",
                 TAMA_PIRANHA_DMG);
    } else if (r->kind == TAMA_PERSO_TERRO) {
        snprintf(msg, sizeof(msg),
                 "Boom ! -80 %% a tous les autres,\net elle a explose.");
    } else if (r->kind == TAMA_PERSO_SOLAIRE) {
        snprintf(msg, sizeof(msg), "Toute la collection revit :\n30 PV partout.");
    } else if (r->kind == TAMA_PERSO_AURA) {
        snprintf(msg, sizeof(msg),
                 "L'aura protege la collection\npendant 30 minutes.");
    } else {
        snprintf(msg, sizeof(msg), "Il ne se passe rien.\nC'etait prevu.");
    }
    show_overlay(OV_POWER_RUN, msg, 0);
}

void AppTamagoshi::show_power_mirror(int kind, uint32_t at)
{
    /* Le pouvoir d'un bebe de l'autre montre. Ses bebes ne sont pas dans
       notre collection : on ne peut pas le rejouer, alors on le montre.
       Meme carte, meme animation, et l'heure du tir pour le compte a
       rebours — aucun PV ni effet touches ici. */
    _power_kind = (uint8_t)kind;
    _far_at = at;
    char msg[128];
    switch (kind) {
    case TAMA_PERSO_PIRANHA:
        snprintf(msg, sizeof(msg),
                 "Chez %s, une piranha mord :\nsa collection y passe, un bebe "
                 "a la fois.",
                 _far_name);
        break;
    case TAMA_PERSO_TERRO:
        snprintf(msg, sizeof(msg),
                 "Chez %s, un terroriste explose :\ntoute sa collection encaisse.",
                 _far_name);
        break;
    case TAMA_PERSO_SOLAIRE:
        snprintf(msg, sizeof(msg), "Chez %s, le soleil revient :\ntoute sa "
                                   "collection repart a 30 PV.",
                 _far_name);
        break;
    case TAMA_PERSO_AURA:
        snprintf(msg, sizeof(msg), "Chez %s, une aura se leve :\nsa collection "
                                   "est protegee 30 minutes.",
                 _far_name);
        break;
    default:
        snprintf(msg, sizeof(msg), "Chez %s, il ne se passe rien.\nIl l'a fait "
                                   "expres.",
                 _far_name);
        break;
    }
    show_overlay(OV_POWER_MIRROR, msg, 0);
}

void AppTamagoshi::fire_power(uint32_t baby_id)
{
    const uint32_t at = (uint32_t)time(nullptr);
    _power_kind = perso_of(&_st, baby_id);
    /* Le nom et le genome avant le tir : le terroriste disparait en
       explosant. */
    char who[TAMA_NAME_LEN] = {0};
    memset(_power_genome, 0, sizeof(_power_genome));
    {
        const int idx = tama_baby_find(&_st, baby_id);
        if (idx >= 0) {
            snprintf(who, sizeof(who), "%s", _st.babies[idx].name);
            memcpy(_power_genome, _st.babies[idx].genome, TAMA_GENOME_LEN);
        }
    }
    tama_power_t r;
    const int rc = tama_power_fire(&_st, baby_id, at, &r);
    if (rc < 0) {
        show_overlay(OV_POWER_RUN, "Une aura a tout absorbe.\nRien ne se passe.",
                     0);
        return;
    }
    if (rc == 0) {
        toast("Ce bebe ne peut plus rien faire");
        return;
    }
    _st.power_seq = at;
    _st.power_last = baby_id;
    tama_store_save(&_st);
    show_power_result(baby_id, &r);
    ESP_LOGI(TAG, "pouvoir parti : %s (%s), %u mort(s), %s",
             tama_perso_name(r.kind), who, (unsigned)r.deaths,
             r.blocked ? "bloque" : "applique");

    /* Les pouvoirs instantanes font passer une onde sur la collection ; les
       deux longs (piranha, aura) ont leur propre halo, qui dure. */
    _wave = (r.kind == TAMA_PERSO_TERRO || r.kind == TAMA_PERSO_SOLAIRE ||
             r.kind == TAMA_PERSO_NEUTRE);

    /* L'autre montre rejoue le meme pouvoir, a la meme heure : elle doit
       arriver au meme resultat, sans qu'on lui envoie les degats. */
    const tama_bond_t *b = tama_active_bond(&_st);
    if (b != nullptr) {
        post_power_cmd(b->id, baby_id, at);
    }
    if (_page == PAGE_BABY) {
        refresh_baby();
    }
}

int AppTamagoshi::tick_power(void)
{
    if (_st.eff.kind == 0) {
        return 0;
    }
    const uint32_t now = (uint32_t)time(nullptr);
    tama_power_t r;
    const int rc = tama_power_tick(&_st, now, &r);
    if (rc == 0) {
        return 0;
    }
    tama_store_save(&_st);
    if (_page == PAGE_BABY) {
        refresh_baby();
    } else {
        refresh_home();
    }
    if (r.deaths > 0) {
        char txt[48];
        snprintf(txt, sizeof(txt), "%u bebe(s) n'ont pas survecu",
                 (unsigned)r.deaths);
        toast(txt);
    }
    return rc;
}

void AppTamagoshi::on_baby_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    /* La cible courante est la vignette, meme si le doigt a touche un de ses
       enfants (silhouette, nom, barre de vie). */
    lv_obj_t *t = (lv_obj_t *)lv_event_get_current_target(e);
    const uint32_t id =
        (t != nullptr) ? (uint32_t)(uintptr_t)lv_obj_get_user_data(t) : 0;
    if (self != nullptr && id != 0) {
        self->show_baby_card(id);
    }
}


/* ------------------------------------------------------------------ */
/* cache-cache                                                         */
/* ------------------------------------------------------------------ */
/*
 * Un jeu de piste entre les deux montres, sans effet sur le couple : chacune
 * ecoute les annonces de l'autre et transforme le RSSI en distance. Le chiffre
 * affiche est une mise en scene (le signal n'est pas une distance), mais la
 * victoire, elle, se joue sur une vraie mesure : il faut etre a un metre ou
 * moins pendant plus d'une seconde.
 *
 * Le bip suit la proximite comme un compteur Geiger : lent au loin, rapide
 * tout pres. Il sort par le haut-parleur de la montre, dans une petite tache
 * a part : l'ouverture du codec touche l'I2C et n'a rien a faire sur la tache
 * d'interface.
 */
static const float k_rssi_1m = -52.0f;   /* RSSI attendu a un metre      */
static const float k_path_n  = 2.2f;     /* attenuation en interieur     */
static const float k_found_m = 1.0f;     /* la victoire : un metre       */

void AppTamagoshi::build_hide(void)
{
    _hide = mk_box(_root, 0, 0, SCR_W, _scr_h, COL_BG, 0);
    lv_obj_add_flag(_hide, LV_OBJ_FLAG_HIDDEN);
    /* Juste au-dessus de l'accueil, mais sous les surcouches (une demande en
       mariage recue pendant la partie doit rester visible). */
    lv_obj_move_to_index(_hide, 1);

    back_button(_hide, 14, 8, on_back_cb, this);
    lv_obj_t *title = mk_label(_hide, "Cache-cache", &lv_font_montserrat_22,
                               COL_TEXT);
    lv_obj_set_pos(title, 88, 20);

    const int dy = (_scr_h - 502) / 2;

    _hide_dist = mk_label(_hide, "?", &lv_font_montserrat_48, COL_TEXT);
    lv_obj_set_width(_hide_dist, SCR_W);
    lv_obj_set_pos(_hide_dist, 0, 96 + dy);
    lv_obj_set_style_text_align(_hide_dist, LV_TEXT_ALIGN_CENTER, 0);

    _hide_state = mk_label(_hide, "cherche...", &lv_font_montserrat_26,
                           COL_DIM);
    lv_obj_set_width(_hide_state, SCR_W);
    lv_obj_set_pos(_hide_state, 0, 164 + dy);
    lv_obj_set_style_text_align(_hide_state, LV_TEXT_ALIGN_CENTER, 0);

    _hide_bar = lv_bar_create(_hide);
    lv_obj_remove_flag(_hide_bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(_hide_bar, 35, 216 + dy);
    lv_obj_set_size(_hide_bar, 340, 30);
    lv_bar_set_range(_hide_bar, 0, 100);
    lv_bar_set_value(_hide_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(_hide_bar, lv_color_hex(COL_CARD2),
                              LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_hide_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(_hide_bar, 15, LV_PART_MAIN);
    lv_obj_set_style_radius(_hide_bar, 15, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_hide_bar, lv_color_hex(COL_BLUE),
                              LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(_hide_bar, LV_OPA_COVER, LV_PART_INDICATOR);

    _hide_dbm = mk_label(_hide, "", &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(_hide_dbm, SCR_W);
    lv_obj_set_pos(_hide_dbm, 0, 256 + dy);
    lv_obj_set_style_text_align(_hide_dbm, LV_TEXT_ALIGN_CENTER, 0);

    _hide_hint = mk_label(_hide,
                          "Approche-toi : plus le bip est rapide,\n"
                          "plus l'autre montre est proche.",
                          &lv_font_montserrat_14, COL_TEXT);
    lv_obj_set_width(_hide_hint, 380);
    lv_obj_set_pos(_hide_hint, 15, 300 + dy);
    lv_obj_set_style_text_align(_hide_hint, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *note = mk_label(_hide, "Jeu facultatif : ton couple ne change pas.",
                              &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(note, 380);
    lv_obj_set_pos(note, 15, 430 + dy);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_CENTER, 0);

    ESP_LOGI(TAG, "cache-cache : page construite");
}

void AppTamagoshi::hide_enter(void)
{
    _hide_found = false;
    _hide_have = false;
    _hide_rssi = 0.0f;
    _hide_near_ms = 0;
    _hide_ui_ms = 0;
    _hide_log_ms = 0;
    _beep_period = 0;

    if (_hide_dist != nullptr) {
        lv_label_set_text(_hide_dist, "?");
        lv_obj_set_style_text_color(_hide_dist, lv_color_hex(COL_TEXT), 0);
    }
    if (_hide_state != nullptr) {
        lv_label_set_text(_hide_state, "cherche...");
        lv_obj_set_style_text_color(_hide_state, lv_color_hex(COL_DIM), 0);
    }
    if (_hide_bar != nullptr) {
        lv_bar_set_value(_hide_bar, 0, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(_hide_bar, lv_color_hex(COL_BLUE),
                                  LV_PART_INDICATOR);
    }
    if (_hide_dbm != nullptr) {
        lv_label_set_text(_hide_dbm, "");
    }

    post_cmd(OP_SCAN_ON, 0);
    beep_ensure();
    ESP_LOGI(TAG, "cache-cache : partie commencee");
}

void AppTamagoshi::hide_leave(void)
{
    _beep_period = 0;
    post_cmd(OP_SCAN_OFF, 0);
    ESP_LOGI(TAG, "cache-cache : fin de partie");
}

void AppTamagoshi::hide_tick(void)
{
    if (_hide == nullptr || _page != PAGE_HIDE) {
        return;
    }

    const int64_t now = esp_timer_get_time();
    const uint32_t now_ms = (uint32_t)(now / 1000);

    uint32_t id = 0;
    int8_t rssi = 0;
    uint32_t age = 0;
    const bool seen = _ble_on && tama_ble_live_rssi(&id, &rssi, &age);

    if (!seen) {
        /* Rien depuis 3 s : on le dit, et on remet la barre a zero. */
        _hide_have = false;
        _hide_found = false;
        _hide_near_ms = 0;
        _beep_period = 0;
        if (now_ms - _hide_ui_ms >= 200) {
            _hide_ui_ms = now_ms;
            if (_hide_dist != nullptr) {
                lv_label_set_text(_hide_dist, "?");
                lv_obj_set_style_text_color(_hide_dist,
                                            lv_color_hex(COL_DIM), 0);
            }
            if (_hide_state != nullptr) {
                lv_label_set_text(_hide_state, "signal perdu");
                lv_obj_set_style_text_color(_hide_state,
                                            lv_color_hex(COL_DIM), 0);
            }
            if (_hide_bar != nullptr) {
                lv_bar_set_value(_hide_bar, 0, LV_ANIM_ON);
            }
            if (_hide_dbm != nullptr) {
                lv_label_set_text(_hide_dbm,
                                  _ble_on ? "aucune montre entendue"
                                          : "bluetooth indisponible");
            }
        }
        return;
    }

    /* Lissage : une mesure BLE saute de 10 dBm sans qu'on bouge d'un pas. */
    if (!_hide_have) {
        _hide_rssi = (float)rssi;
        _hide_have = true;
    } else {
        _hide_rssi = _hide_rssi * 0.72f + (float)rssi * 0.28f;
    }

    float d = powf(10.0f, (k_rssi_1m - _hide_rssi) / (10.0f * k_path_n));
    if (d < 0.15f) {
        d = 0.15f;
    }
    if (d > 60.0f) {
        d = 60.0f;
    }

    /* Barre dramatisée : logarithmique, la zone « chaud » bouge beaucoup plus
       que la zone « froid ». C'est le jeu, pas un instrument. */
    int pct = (int)(100.0f * (1.0f - log10f(d + 0.3f) / log10f(15.5f)));
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }

    uint32_t col = COL_BLUE;
    const char *state = "glacial";
    if (d <= k_found_m) {
        col = COL_RED;
        state = "brulant";
    } else if (d <= 2.5f) {
        col = COL_YELLOW;
        state = "tres chaud";
    } else if (d <= 5.0f) {
        col = COL_YELLOW;
        state = "chaud";
    } else if (d <= 10.0f) {
        col = COL_CYAN;
        state = "tiede";
    }

    /* Victoire : un metre ou moins, tenu 1,2 s. Le seuil porte sur la mesure
       lissee, pas sur la barre : on ne gagne pas en agitant la montre. */
    if (!_hide_found && d <= k_found_m) {
        if (_hide_near_ms == 0) {
            _hide_near_ms = now_ms;
        } else if (now_ms - _hide_near_ms >= 1200) {
            _hide_found = true;
            ESP_LOGI(TAG, "cache-cache : TROUVE (%d dBm, ~%.1f m)",
                     (int)rssi, d);
        }
    } else if (d > k_found_m + 0.35f) {
        _hide_near_ms = 0;
    }

    if (_hide_found) {
        _beep_period = 0;
    } else {
        int period = (int)(90.0f + d * 210.0f);
        if (period < 90) {
            period = 90;
        }
        if (period > 1600) {
            period = 1600;
        }
        _beep_period = period;
    }

    if (now_ms - _hide_ui_ms >= 200) {
        _hide_ui_ms = now_ms;
        char buf[48];
        if (_hide_found) {
            snprintf(buf, sizeof(buf), "TROUVE !");
            if (_hide_dist != nullptr) {
                lv_label_set_text(_hide_dist, buf);
                lv_obj_set_style_text_color(_hide_dist,
                                            lv_color_hex(COL_GREEN), 0);
            }
            if (_hide_state != nullptr) {
                lv_label_set_text(_hide_state, "l'autre montre est la");
                lv_obj_set_style_text_color(_hide_state,
                                            lv_color_hex(COL_GREEN), 0);
            }
            if (_hide_bar != nullptr) {
                lv_bar_set_value(_hide_bar, 100, LV_ANIM_ON);
                lv_obj_set_style_bg_color(_hide_bar, lv_color_hex(COL_GREEN),
                                          LV_PART_INDICATOR);
            }
        } else {
            if (d < 10.0f) {
                snprintf(buf, sizeof(buf), "~ %d,%d m", (int)d,
                         (int)((d - (float)(int)d) * 10.0f));
            } else {
                snprintf(buf, sizeof(buf), "~ %d m", (int)d);
            }
            if (_hide_dist != nullptr) {
                lv_label_set_text(_hide_dist, buf);
                lv_obj_set_style_text_color(_hide_dist,
                                            lv_color_hex(COL_TEXT), 0);
            }
            if (_hide_state != nullptr) {
                lv_label_set_text(_hide_state, state);
                lv_obj_set_style_text_color(_hide_state, lv_color_hex(col), 0);
            }
            if (_hide_bar != nullptr) {
                lv_bar_set_value(_hide_bar, pct, LV_ANIM_ON);
                lv_obj_set_style_bg_color(_hide_bar, lv_color_hex(col),
                                          LV_PART_INDICATOR);
            }
        }
        if (_hide_dbm != nullptr) {
            snprintf(buf, sizeof(buf), "signal %d dBm - il y a %u ms",
                     (int)rssi, (unsigned)age);
            lv_label_set_text(_hide_dbm, buf);
        }
    }

    /* Une ligne par seconde dans le journal : de quoi calibrer a la main. */
    if (now_ms - _hide_log_ms >= 1000) {
        _hide_log_ms = now_ms;
        ESP_LOGI(TAG, "cache-cache : %08X %d dBm, ~%.1f m, barre %d, bip %d ms%s",
                 (unsigned)id, (int)rssi, d, pct, (int)_beep_period,
                 _hide_found ? ", trouve" : "");
    }
}

void AppTamagoshi::beep_ensure(void)
{
    if (_beep_run) {
        return;
    }
    _beep_run = true;
    _beep_period = 0;
    if (xTaskCreate(beep_task, "tama_bip", 6144, this, 4, &_beep_task) !=
        pdPASS) {
        _beep_run = false;
        _beep_task = nullptr;
        ESP_LOGW(TAG, "bip : tache impossible");
    }
}

void AppTamagoshi::beep_task(void *arg)
{
    AppTamagoshi *self = (AppTamagoshi *)arg;
    esp_codec_dev_handle_t spk = nullptr;
    bool opened = false;

    /* Un « tic » de 6 ms a 1,4 kHz, adouci sur 2 ms de chaque cote : le carre
       a 3 kHz de la premiere version traversait la piece et agressait. */
    static int16_t tick[144];
    const int n = (int)(sizeof(tick) / sizeof(tick[0]));
    for (int i = 0; i < n; i++) {
        float edge = 1.0f;
        if (i < 48) {
            edge = (float)i / 48.0f;
        } else if ((n - i) < 48) {
            edge = (float)(n - i) / 48.0f;
        }
        tick[i] = (int16_t)(11000.0f * edge *
                            sinf(6.2831853f * 1400.0f * (float)i / 24000.0f));
    }
    /* 20 ms de silence. Le flux I2S ne doit jamais se vider : sinon la DMA
       rejoue le dernier morceau et le bip devient un sifflement continu. */
    static int16_t quiet[480] = {0};

    while (self->_beep_run) {
        const int p = self->_beep_period;
        if (p <= 0) {
            if (opened && spk != nullptr) {
                /* Silence puis mute avant de fermer : couper le codec en plein
                   flux laissait un sifflement strident en revenant a l'ecran
                   precedent. */
                esp_codec_dev_write(spk, quiet, sizeof(quiet));
                esp_codec_dev_write(spk, quiet, sizeof(quiet));
                esp_codec_dev_set_out_mute(spk, true);
                esp_codec_dev_close(spk);
                spk = nullptr;
                opened = false;
            }
            vTaskDelay(pdMS_TO_TICKS(120));
            continue;
        }

        if (!opened) {
            i2s_std_config_t cfg = {};
            cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(24000);
            cfg.slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(
                I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
            cfg.gpio_cfg.mclk = BSP_I2S_MCLK;
            cfg.gpio_cfg.bclk = BSP_I2S_SCLK;
            cfg.gpio_cfg.ws = BSP_I2S_LCLK;
            cfg.gpio_cfg.dout = BSP_I2S_DOUT;
            cfg.gpio_cfg.din = BSP_I2S_DSIN;

            /* 24 kHz, comme la Musique et l'Assistant : le BSP memorise la
               premiere configuration et les autres applis doivent la suivre. */
            const esp_err_t err = bsp_audio_init(&cfg);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "bip : bsp_audio_init %s (on continue)",
                         esp_err_to_name(err));
            }
            spk = bsp_audio_codec_speaker_init();
            if (spk != nullptr) {
                esp_codec_dev_sample_info_t fs = {};
                fs.bits_per_sample = 16;
                fs.channel = 1;
                fs.sample_rate = 24000;
                if (esp_codec_dev_open(spk, &fs) == ESP_OK) {
                    esp_codec_dev_set_out_vol(spk, 66);
                    esp_codec_dev_set_out_mute(spk, false);
                    opened = true;
                    ESP_LOGI(TAG, "bip : haut-parleur pret");
                } else {
                    ESP_LOGW(TAG, "bip : ouverture du codec en echec");
                    spk = nullptr;
                }
            } else {
                ESP_LOGW(TAG, "bip : haut-parleur indisponible");
            }
            if (!opened) {
                /* Pas de son : on continue sans, le jeu reste jouable. */
                self->_beep_period = 0;
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
        }

        esp_codec_dev_write(spk, tick, sizeof(tick));
        /* Le reste de la periode est du silence ecrit, pas du silence subi :
           le rythme du bip se lit a l'oreille sans trou dans le flux. */
        int rest = p - 6;
        while (rest > 0 && self->_beep_run && self->_beep_period == p) {
            const int c = (rest > 20) ? 20 : rest;
            esp_codec_dev_write(spk, quiet, (size_t)c * 48);
            rest -= c;
        }
    }

    if (opened && spk != nullptr) {
        esp_codec_dev_write(spk, quiet, sizeof(quiet));
        esp_codec_dev_set_out_mute(spk, true);
        esp_codec_dev_close(spk);
    }
    self->_beep_task = nullptr;
    vTaskDelete(nullptr);
}

void AppTamagoshi::build_home(void)
{
    _home = mk_box(_root, 0, 0, SCR_W, _scr_h, COL_BG, 0);
    lv_obj_set_style_bg_opa(_home, LV_OPA_TRANSP, 0);

    /* Tout est cale sur une maquette de 502 px de haut, puis decale si la
       zone utile differe (autre dalle, barre systeme desactivee...). */
    const int dy = (_scr_h - 502) / 2;

    /* bandeau haut : deux tuiles centrees. L'icone « reseau » est en
       sommeil pour le moment ; la page WiFi reste dans le code, il suffit
       de remettre une troisieme tuile pour la rappeler. */
    /* Trois tuiles en haut, dans les memes colonnes que les trois du bas :
       cache-cache, partenaire, marier au-dessus de battre, divorcer, bebes. */
    static const int k_top_cx[3] = {68, 205, 342};
    static const int k_top_glyph[3] = {8, 1, 2};   /* cache-cache, chercher, marier */
    static const char *const top_cap[3] = {"Cache-cache", "Partenaire", "Marier"};
    static const uint32_t top_col[3] = {COL_GREEN, COL_CYAN, COL_PINK};
    for (int i = 0; i < 3; i++) {
        icon_tile(_home, k_top_cx[i], 14 + dy, k_top_glyph[i], top_col[i],
                  on_icon_cb, this, top_cap[i]);
    }

    /* compagnon */
    place_pet(_home, 190, 110, 92 + dy, &_pet);

    _lbl_name = mk_label(_home, "Mochi", &lv_font_montserrat_24, COL_TEXT);
    lv_obj_set_width(_lbl_name, 380);
    lv_obj_set_pos(_lbl_name, 15, 290 + dy);
    lv_obj_set_style_text_align(_lbl_name, LV_TEXT_ALIGN_CENTER, 0);

    _lbl_status = mk_label(_home, "Celibataire", &lv_font_montserrat_16, COL_PINK);
    lv_obj_set_width(_lbl_status, 380);
    lv_obj_set_pos(_lbl_status, 15, 322 + dy);
    lv_obj_set_style_text_align(_lbl_status, LV_TEXT_ALIGN_CENTER, 0);

    _lbl_memory = mk_label(_home, "", &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(_lbl_memory, 380);
    lv_obj_set_pos(_lbl_memory, 15, 348 + dy);
    lv_obj_set_style_text_align(_lbl_memory, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(_lbl_memory, LV_LABEL_LONG_WRAP);

    /* bandeau bas */
    static const char *const bot_cap[3] = {"Battre", "Divorcer", "Bebes"};
    static const uint32_t bot_col[3] = {COL_RED, COL_DIM, COL_YELLOW};
    for (int i = 0; i < 3; i++) {
        icon_tile(_home, k_icon_x[i] + 22, 400 + dy, 3 + i, bot_col[i],
                  on_icon_cb, this, bot_cap[i]);
    }

    /* Reperes de mise en page : verifient que rien ne sort de l'ecran. */
    ESP_LOGI(TAG, "accueil : zone %d px, pet %d..%d, nom %d, etat %d, "
             "memoire %d, tuiles bas %d..%d",
             _scr_h, 92 + dy, 92 + dy + 190, 290 + dy, 322 + dy, 348 + dy,
             400 + dy, 400 + dy + 66);

    /* toast : juste sous les tuiles du haut */
    _toast = mk_label(_home, "", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_set_width(_toast, 330);
    lv_obj_set_pos(_toast, 40, 84 + dy);
    lv_obj_set_style_text_align(_toast, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(_toast, lv_color_hex(0x33164A), 0);
    lv_obj_set_style_bg_opa(_toast, LV_OPA_90, 0);
    lv_obj_set_style_radius(_toast, 12, 0);
    lv_obj_set_style_pad_all(_toast, 8, 0);
    lv_obj_add_flag(_toast, LV_OBJ_FLAG_HIDDEN);
}

void AppTamagoshi::place_pet(lv_obj_t *parent, int size, int x, int y,
                             lv_obj_t **out)
{
    lv_obj_t *g = lv_image_create(parent);
    lv_image_set_src(g, &pet_frames[0]);
    lv_obj_set_size(g, size, size);
    lv_obj_set_pos(g, x, y);
    lv_obj_remove_flag(g, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g, on_pet_cb, LV_EVENT_CLICKED, this);
    lv_obj_set_style_bg_opa(g, LV_OPA_TRANSP, 0);
    *out = g;
}

void AppTamagoshi::tint_pet(lv_obj_t *gif, uint32_t color, lv_opa_t opa)
{
    if (gif == nullptr) {
        return;
    }
    lv_obj_set_style_image_recolor(gif, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(gif, opa, 0);
}

void AppTamagoshi::build_net(void)
{
    _net = mk_box(_root, 0, 0, SCR_W, _scr_h, COL_BG, 0);
    lv_obj_add_flag(_net, LV_OBJ_FLAG_HIDDEN);

    back_button(_net, 14, 8, on_back_cb, this);

    lv_obj_t *title = mk_label(_net, "Reseau", &lv_font_montserrat_22, COL_TEXT);
    lv_obj_set_pos(title, 88, 20);
    _net_status = mk_label(_net, "", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_set_width(_net_status, 390);
    lv_obj_set_pos(_net_status, 12, 76);
    lv_obj_set_style_text_align(_net_status, LV_TEXT_ALIGN_LEFT, 0);

    _net_list = lv_obj_create(_net);
    lv_obj_remove_style_all(_net_list);
    lv_obj_set_pos(_net_list, 12, 112);
    lv_obj_set_size(_net_list, 386, _scr_h - 112 - 72);
    lv_obj_set_style_bg_opa(_net_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_row(_net_list, 8, 0);
    lv_obj_set_flex_flow(_net_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(_net_list, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *btn = mk_box(_net, 12, _scr_h - 60, 386, 48, COL_CARD2, 14);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(COL_BLUE), 0);
    lv_obj_set_style_border_opa(btn, LV_OPA_50, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(btn, on_net_scan_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *lb = mk_label(btn, "Choisir un reseau", &lv_font_montserrat_16,
                            COL_TEXT);
    lv_obj_center(lb);
}

void AppTamagoshi::build_baby(void)
{
    _baby = mk_box(_root, 0, 0, SCR_W, _scr_h, COL_BG, 0);
    lv_obj_add_flag(_baby, LV_OBJ_FLAG_HIDDEN);

    /* En-tete de 72 px : le bouton retour occupe 62 px a partir de 14,8 et ne
       doit pas passer sous la collection (qui commencait a 60 px). */
    back_button(_baby, 14, 8, on_back_cb, this);
    lv_obj_t *title = mk_label(_baby, "Bebes", &lv_font_montserrat_22, COL_TEXT);
    lv_obj_set_pos(title, 88, 20);

    _baby_count = mk_label(_baby, "0 / 10", &lv_font_montserrat_14, COL_DIM);
    lv_obj_set_width(_baby_count, 90);
    lv_obj_set_pos(_baby_count, 300, 26);
    lv_obj_set_style_text_align(_baby_count, LV_TEXT_ALIGN_RIGHT, 0);

    /* La collection peut depasser l'ecran : elle defile. */
    _baby_body = mk_box(_baby, 0, 72, SCR_W, _scr_h - 72, COL_BG, 0);
    lv_obj_set_style_bg_opa(_baby_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(_baby_body, 0, 0);
    lv_obj_add_flag(_baby_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(_baby_body, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(_baby_body, LV_SCROLLBAR_MODE_AUTO);
    refresh_baby();
}

void AppTamagoshi::build_discovery(void)
{
    _disc = mk_box(_root, 0, 0, SCR_W, _scr_h, 0x000000, 0);
    lv_obj_set_style_bg_opa(_disc, LV_OPA_60, 0);
    lv_obj_add_flag(_disc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(_disc, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *card = mk_box(_disc, 30, (_scr_h - 330) / 2, 350, 330, COL_CARD, 18);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(COL_CYAN), 0);
    lv_obj_set_style_border_opa(card, LV_OPA_40, 0);

    lv_obj_t *t = mk_label(card, "Partenaires", &lv_font_montserrat_20, COL_TEXT);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 12);

    _disc_hint = mk_label(card, "Recherche...", &lv_font_montserrat_12, COL_DIM);
    lv_obj_set_width(_disc_hint, 310);
    lv_obj_set_pos(_disc_hint, 20, 42);
    lv_obj_set_style_text_align(_disc_hint, LV_TEXT_ALIGN_CENTER, 0);

    _disc_list = lv_obj_create(card);
    lv_obj_remove_style_all(_disc_list);
    lv_obj_set_pos(_disc_list, 12, 68);
    lv_obj_set_size(_disc_list, 326, 190);
    lv_obj_set_style_bg_opa(_disc_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_row(_disc_list, 6, 0);
    lv_obj_set_flex_flow(_disc_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(_disc_list, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *close = mk_box(card, 95, 272, 160, 44, 0x3A2050, 12);
    lv_obj_add_flag(close, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(close, on_back_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *lc = mk_label(close, "Fermer", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_center(lc);
}

/* ------------------------------------------------------------------ */
/* rafraichissement                                                    */
/* ------------------------------------------------------------------ */
/*
 * Le nom du compagnon est une variable : chaque montre annonce le sien, et
 * l'autre le lit. La memoire d'un couple garde l'identifiant (stable) et le
 * dernier nom entendu ; quand le partenaire a ete renomme, c'est l'annonce
 * qui fait foi des qu'on le retrouve.
 */
const char *AppTamagoshi::peer_live_name(uint32_t id) const
{
    for (int i = 0; i < _peer_count; i++) {
        if (_peers[i].id == id && _peers[i].name[0] != '\0') {
            return _peers[i].name;
        }
    }
    return nullptr;
}

const char *AppTamagoshi::peer_label(uint32_t id) const
{
    const char *live = peer_live_name(id);
    if (live != nullptr) {
        return live;
    }
    for (int i = 0; i < (int)_st.bond_count; i++) {
        if (_st.bonds[i].id == id && _st.bonds[i].name[0] != '\0') {
            return _st.bonds[i].name;
        }
    }
    if (id != 0 && id == _st.last_peer && _st.last_peer_name[0] != '\0') {
        return _st.last_peer_name;
    }
    return "ton partenaire";
}

void AppTamagoshi::refresh_home(void)
{
    if (_lbl_name == nullptr) {
        return;
    }
    lv_label_set_text(_lbl_name, _st.pet.name);

    char buf[96];
    const tama_bond_t *b = tama_active_bond(&_st);
    if (_busy) {
        snprintf(buf, sizeof(buf), "%s", _busy_text[0] ? _busy_text : "Un instant...");
        lv_obj_set_style_text_color(_lbl_status, lv_color_hex(COL_CYAN), 0);
    } else if (b != nullptr && b->state == TAMA_BOND_MARRIED) {
        const char *live = peer_live_name(b->id);
        const char *who = (live != nullptr) ? live : b->name;
        /* Le statut dit le lien, et le tableau de chasse avec ce partenaire. */
        if (b->fights > 0) {
            snprintf(buf, sizeof(buf), "Marie avec %s · %u combat%s",
                     who, (unsigned)b->fights, (b->fights > 1) ? "s" : "");
        } else {
            snprintf(buf, sizeof(buf), "Marie avec %s", who);
        }
        lv_obj_set_style_text_color(_lbl_status, lv_color_hex(COL_PINK), 0);
    } else if (_selected != 0) {
        bool known = false;
        for (int i = 0; i < _peer_count; i++) {
            if (_peers[i].id == _selected) {
                snprintf(buf, sizeof(buf), "Partenaire : %s", _peers[i].name);
                known = true;
                break;
            }
        }
        if (!known) {
            /* Partenaire retenu d'une session precedente : on affiche son nom
               memorise plutot que « choisi », en attendant de le retrouver. */
            if (_selected == _st.last_peer && _st.last_peer_name[0] != '\0') {
                snprintf(buf, sizeof(buf), "Partenaire : %s", _st.last_peer_name);
            } else {
                snprintf(buf, sizeof(buf), "Partenaire choisi");
            }
        }
        lv_obj_set_style_text_color(_lbl_status, lv_color_hex(COL_CYAN), 0);
    } else {
        int div = -1;
        for (int i = 0; i < (int)_st.bond_count; i++) {
            if (_st.bonds[i].state == TAMA_BOND_DIVORCED) {
                div = i;
            }
        }
        if (div >= 0) {
            const char *live = peer_live_name(_st.bonds[div].id);
            snprintf(buf, sizeof(buf), "Divorce de %s",
                     (live != nullptr) ? live : _st.bonds[div].name);
            lv_obj_set_style_text_color(_lbl_status, lv_color_hex(COL_DIM), 0);
        } else {
            snprintf(buf, sizeof(buf), "Celibataire");
            lv_obj_set_style_text_color(_lbl_status, lv_color_hex(COL_DIM), 0);
        }
    }
    lv_label_set_text(_lbl_status, buf);

    if (tama_is_pregnant(&_st)) {
        preg_text(buf, sizeof(buf), &_st, (uint32_t)time(nullptr));
        lv_obj_set_style_text_color(_lbl_memory, lv_color_hex(COL_YELLOW), 0);
    } else if (tama_has_baby(&_st)) {
        const tama_baby_t *last = tama_baby_last(&_st);
        snprintf(buf, sizeof(buf), "%u bebe%s · dernier : %s",
                 (unsigned)_st.baby_count, (_st.baby_count > 1) ? "s" : "",
                 (last != nullptr) ? last->name : "?");
        lv_obj_set_style_text_color(_lbl_memory, lv_color_hex(COL_YELLOW), 0);
    } else if (_st.log_count > 0) {
        char ev[24];
        const tama_event_t *e = &_st.log[_st.log_head];
        tama_event_text(e, ev, sizeof(ev));
        snprintf(buf, sizeof(buf), "Dernier souvenir : %s", ev);
        lv_obj_set_style_text_color(_lbl_memory, lv_color_hex(COL_DIM), 0);
    } else {
        snprintf(buf, sizeof(buf), "Un oeuf vient d'arriver");
        lv_obj_set_style_text_color(_lbl_memory, lv_color_hex(COL_DIM), 0);
    }
    lv_label_set_text(_lbl_memory, buf);
}

void AppTamagoshi::refresh_net(void)
{
    if (_net_status == nullptr) {
        return;
    }
    char buf[256];
    char ip[24] = "-";
    wifi_ap_record_t ap;
    const bool connected = (esp_wifi_sta_get_ap_info(&ap) == ESP_OK);
    if (connected) {
        esp_netif_ip_info_t info;
        esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (netif && esp_netif_get_ip_info(netif, &info) == ESP_OK) {
            snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));
        }
    }
    snprintf(buf, sizeof(buf),
             "%s%s%s\nMoi : %s  ·  %08X  ·  meute %08X  ·  seq %u",
             connected ? "Connecte : " : "Non connecte",
             connected ? (char *)ap.ssid : "",
             connected ? "" : " (les montres sans WiFi se voient quand meme)",
             _st.device_name, (unsigned)_st.device_id, (unsigned)_st.net_hash,
             (unsigned)_st.save_seq);
    if (connected) {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "\nIP %s", ip);
    }
    lv_label_set_text(_net_status, buf);
}

/*
 * Page « Bebes » : la collection. Une carte de grossesse tant que le bebe
 * n'est pas ne, un bouton pour en concevoir un, puis les vignettes.
 */
void AppTamagoshi::refresh_baby(void)
{
    if (_baby_body == nullptr) {
        return;
    }
    lv_obj_clean(_baby_body);
    _preg_lbl = nullptr;
    _preg_bar = nullptr;
    _preg_sub = nullptr;

    if (_baby_count != nullptr) {
        char cb[24];
        snprintf(cb, sizeof(cb), "%u / %u", (unsigned)_st.baby_count,
                 (unsigned)TAMA_BABY_SLOTS);
        lv_label_set_text(_baby_count, cb);
    }

    int y = 6;
    const bool preg = tama_is_pregnant(&_st);

    if (preg) {
        const uint8_t color = tama_baby_pick_color(&_st, _st.preg.baby.genome);
        lv_obj_t *card = mk_box(_baby_body, 12, y, 386, 96, COL_CARD, 16);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(COL_YELLOW), 0);
        lv_obj_set_style_border_opa(card, LV_OPA_50, 0);

        draw_egg(card, 24, 18, 52, 62, tama_color_rgb(color));

        _preg_lbl = mk_label(card, "", &lv_font_montserrat_18, COL_YELLOW);
        lv_obj_set_pos(_preg_lbl, 96, 16);

        _preg_sub = mk_label(card, "il naitra tout seul", &lv_font_montserrat_12,
                             COL_DIM);
        lv_obj_set_pos(_preg_sub, 96, 42);

        _preg_bar = lv_bar_create(card);
        lv_obj_set_pos(_preg_bar, 96, 70);
        lv_obj_set_size(_preg_bar, 268, 8);
        lv_bar_set_range(_preg_bar, 0, 100);
        lv_obj_set_style_bg_color(_preg_bar, lv_color_hex(0x2A1A40),
                                  LV_PART_MAIN);
        lv_obj_set_style_bg_opa(_preg_bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(_preg_bar, lv_color_hex(COL_YELLOW),
                                  LV_PART_INDICATOR);
        lv_obj_set_style_radius(_preg_bar, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(_preg_bar, 4, LV_PART_INDICATOR);

        y += 104;
    }

    /* Concevoir : seulement si c'est possible, sinon on dit pourquoi. */
    if (tama_can_get_pregnant(&_st)) {
        lv_obj_t *btn = mk_box(_baby_body, 12, y, 386, 54, COL_CARD2, 16);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(COL_PINK), 0);
        lv_obj_set_style_border_opa(btn, LV_OPA_50, 0);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(btn, on_icon_cb, LV_EVENT_CLICKED, this);
        lv_obj_set_user_data(btn, (void *)(intptr_t)7);
        lv_obj_t *l = mk_label(btn, "Faire un bebe", &lv_font_montserrat_16,
                               COL_TEXT);
        lv_obj_center(l);
        make_passive(btn);
        y += 62;
    } else if (!tama_has_active_partner(&_st)) {
        lv_obj_t *h = mk_label(_baby_body,
                               "Marie-toi d'abord : un bebe a besoin\nde deux montres.",
                               &lv_font_montserrat_12, COL_DIM);
        lv_obj_set_width(h, 386);
        lv_obj_set_pos(h, 12, y + 6);
        lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
        y += 46;
    } else if (tama_baby_full(&_st)) {
        lv_obj_t *h = mk_label(_baby_body,
                               "La maison est pleine (10 bebes).",
                               &lv_font_montserrat_12, COL_DIM);
        lv_obj_set_width(h, 386);
        lv_obj_set_pos(h, 12, y + 6);
        lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
        y += 34;
    }

    if (!tama_has_baby(&_st)) {
        /* Pendant une grossesse, la carte au-dessus suffit : pas de texte
           « aucun bebe » qui contredirait le compte a rebours. */
        if (!preg) {
            const char *hint = tama_has_active_partner(&_st)
                                   ? "Aucun bebe pour le moment.\n\n"
                                     "Touche « Faire un bebe »,\n"
                                     "il naitra une heure plus tard."
                                   : "Aucun bebe pour le moment.\n\n"
                                     "Marie-toi d'abord :\n"
                                     "un bebe a besoin de deux montres.";
            lv_obj_t *h = mk_label(_baby_body, hint, &lv_font_montserrat_16,
                                   COL_DIM);
            lv_obj_set_width(h, 340);
            lv_obj_set_pos(h, 35, y + 40);
            lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
        }
        update_pregnancy_ui();
        return;
    }

    /* Les vignettes : deux colonnes, du plus ancien au plus recent.
       Chacune est une cible tactile : on la touche pour ouvrir la fiche du
       bebe (caractere, points de vie, pouvoir). */
    const int cell_w = 186;
    const int cell_h = 80;
    const int gap = 8;
    for (int i = 0; i < (int)_st.baby_count && i < TAMA_BABY_SLOTS; i++) {
        const tama_baby_t *b = &_st.babies[i];
        const int col = i % 2;
        const int row = i / 2;
        const int cx = 12 + col * (cell_w + gap);
        const int cy = y + row * (cell_h + gap);

        const uint32_t tint = tama_color_rgb(b->color);
        lv_obj_t *cell = mk_box(_baby_body, cx, cy, cell_w, cell_h, COL_CARD,
                                14);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(cell, (void *)(uintptr_t)b->id);
        lv_obj_add_event_cb(cell, on_baby_cb, LV_EVENT_CLICKED, this);
        /* filet de couleur a gauche : la teinte se lit meme de loin */
        mk_box(cell, 0, 0, 5, cell_h, tint, 2);

        /* La silhouette dans sa propre boite : c'est elle qu'on fait respirer,
           et pas le texte de la vignette (qui baverait). */
        lv_obj_t *face = mk_box(cell, 14, 16, 48, 48, COL_CARD, 0);
        lv_obj_set_style_bg_opa(face, LV_OPA_TRANSP, 0);
        draw_baby_face(face, 0, 0, 48, tint, b->shape);

        lv_obj_t *name = mk_label(cell, b->name, &lv_font_montserrat_16, tint);
        lv_obj_set_pos(name, 70, 8);
        lv_obj_set_width(name, 110);

        /* Le caractere, en petit, avec son signe. Un pouvoir deja parti
           laisse un signe en veilleuse : on voit qu'il a servi. */
        const uint32_t before = lv_obj_get_child_count(cell);
        draw_perso_glyph(cell, 70, 30, 14, b->perso);
        if (b->used) {
            const uint32_t n = lv_obj_get_child_count(cell);
            for (uint32_t k = before; k < n; k++) {
                lv_obj_set_style_opa(lv_obj_get_child(cell, k), LV_OPA_40, 0);
            }
        }
        char sb[40];
        snprintf(sb, sizeof(sb), "gen. %u", (unsigned)b->generation);
        lv_obj_t *gen = mk_label(cell, sb, &lv_font_montserrat_10, COL_DIM);
        lv_obj_set_pos(gen, 88, 31);

        /* Les points de vie : une barre, verte tant que tout va bien. */
        uint32_t hp_col = COL_GREEN;
        if (b->hp <= TAMA_BABY_HP / 3) {
            hp_col = COL_RED;
        } else if (b->hp <= (2 * TAMA_BABY_HP) / 3) {
            hp_col = COL_YELLOW;
        }
        lv_obj_t *bar = lv_bar_create(cell);
        lv_obj_set_pos(bar, 70, 52);
        lv_obj_set_size(bar, 108, 7);
        lv_bar_set_range(bar, 0, TAMA_BABY_HP);
        lv_bar_set_value(bar, b->hp, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0x2A1A40), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(bar, lv_color_hex(hp_col), LV_PART_INDICATOR);
        lv_obj_set_style_radius(bar, 3, LV_PART_MAIN);
        lv_obj_set_style_radius(bar, 3, LV_PART_INDICATOR);

        make_passive(cell);
        decorate_cell(cell, face, i);
    }
    _wave = false;

    update_pregnancy_ui();
}

/* Le compte a rebours, sans reconstruire la page. */
void AppTamagoshi::update_pregnancy_ui(void)
{
    if (!tama_is_pregnant(&_st)) {
        _preg_txt[0] = '\0';
        return;
    }
    const uint32_t now = (uint32_t)time(nullptr);
    const int left = tama_pregnancy_left(&_st, now);

    /* Le texte est calcule une seule fois, journalise quand il change (donc
       environ une fois par minute) et pose aux deux endroits. Cette ligne est
       la preuve, dans le journal, que la montre affiche bien son compte a
       rebours. */
    char buf[48];
    preg_text(buf, sizeof(buf), &_st, now);
    if (strcmp(buf, _preg_txt) != 0) {
        snprintf(_preg_txt, sizeof(_preg_txt), "%s", buf);
        ESP_LOGI(TAG, "compte a rebours : %s (%d s)", buf, left);
    }

    if (_preg_lbl != nullptr && strcmp(lv_label_get_text(_preg_lbl), buf) != 0) {
        lv_label_set_text(_preg_lbl, buf);
    }
    if (_preg_bar != nullptr) {
        int done = 100;
        if (TAMA_GESTATION_S > 0) {
            done = (int)(((int64_t)(TAMA_GESTATION_S - left) * 100) /
                         TAMA_GESTATION_S);
        }
        if (done < 0) done = 0;
        if (done > 100) done = 100;
        if (lv_bar_get_value(_preg_bar) != (int32_t)done) {
            lv_bar_set_value(_preg_bar, done, LV_ANIM_OFF);
        }
    }
    /* L'accueil affiche la meme chose sur sa ligne « memoire ». */
    if (_lbl_memory != nullptr) {
        refresh_home();
    }
}

int AppTamagoshi::tick_pregnancy(void)
{
    const int born = tama_pregnancy_update(&_st, (uint32_t)time(nullptr));
    if (born) {
        tama_store_save(&_st);
        const tama_baby_t *b = tama_baby_last(&_st);
        ESP_LOGI(TAG, "naissance : %s (gen. %u), %u bebe(s) %08X",
                 (b != nullptr) ? b->name : "?",
                 (b != nullptr) ? (unsigned)b->generation : 0u,
                 (unsigned)_st.baby_count, (unsigned)(b ? b->id : 0));
    }
    return born;
}

void AppTamagoshi::show_birth(void)
{
    const tama_baby_t *b = tama_baby_last(&_st);
    if (b == nullptr) {
        return;
    }
    char txt[64];
    /* Le nom est deja affiche en grand sous la silhouette ; la ligne du bas
       donne la generation et la place dans la collection. */
    snprintf(txt, sizeof(txt), "generation %u - %u / %u bebes",
             (unsigned)b->generation, (unsigned)_st.baby_count,
             (unsigned)TAMA_BABY_SLOTS);
    show_overlay(OV_BABY, txt, 0);
    refresh_all();
    toast("Un bebe est ne !");
}

void AppTamagoshi::refresh_all(void)
{
    refresh_home();
    refresh_net();
    refresh_baby();
}

/* ------------------------------------------------------------------ */
/* navigation et retours                                               */
/* ------------------------------------------------------------------ */
void AppTamagoshi::show_page(int page)
{
    const int prev = _page;
    _page = page;

    /* Toute navigation referme les surcouches. Sans cela, un « Fermer »
       qui n'arrivait pas a identifier sa cible laissait la liste de
       partenaires par-dessus la page demandee. */
    if (_disc) {
        lv_obj_add_flag(_disc, LV_OBJ_FLAG_HIDDEN);
    }
    if (_ov) {
        lv_obj_add_flag(_ov, LV_OBJ_FLAG_HIDDEN);
    }

    if (page == PAGE_NET && _net == nullptr) {
        build_net();
    }
    if (page == PAGE_BABY && _baby == nullptr) {
        build_baby();
    }
    if (page == PAGE_HIDE && _hide == nullptr) {
        build_hide();
    }
    if (_home) {
        if (page == PAGE_HOME) lv_obj_remove_flag(_home, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(_home, LV_OBJ_FLAG_HIDDEN);
    }
    if (_net) {
        if (page == PAGE_NET) lv_obj_remove_flag(_net, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(_net, LV_OBJ_FLAG_HIDDEN);
    }
    if (_baby) {
        if (page == PAGE_BABY) lv_obj_remove_flag(_baby, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(_baby, LV_OBJ_FLAG_HIDDEN);
    }
    if (_hide) {
        if (page == PAGE_HIDE) lv_obj_remove_flag(_hide, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(_hide, LV_OBJ_FLAG_HIDDEN);
    }
    if (page == PAGE_NET) {
        refresh_net();
    } else if (page == PAGE_BABY) {
        refresh_baby();
    } else if (page == PAGE_HIDE) {
        hide_enter();
    }
    if (prev == PAGE_HIDE && page != PAGE_HIDE) {
        hide_leave();
    }
}

/* ------------------------------------------------------------------ */
/* evenements d'interface                                              */
/* ------------------------------------------------------------------ */
void AppTamagoshi::on_icon(int glyph)
{
    switch (glyph) {
    case 0:
        show_page(PAGE_NET);
        break;
    case 1:
        if (_disc == nullptr) {
            build_discovery();
        }
        /* Chercher interrompt une demande en cours d'attente : l'utilisateur
           ne doit jamais rester bloque derriere une action sans reponse. */
        _abort_wait = true;
        if (_disc) {
            lv_obj_remove_flag(_disc, LV_OBJ_FLAG_HIDDEN);
        }
        if (_disc_hint) {
            lv_label_set_text(_disc_hint, "Recherche...");
        }
        rebuild_peer_list();
        _last_scan_ms = 0;
        post_cmd(OP_SCAN_ON, 0);
        break;
    case 2:
        if (_selected == 0) {
            toast("Choisis d'abord un partenaire");
        } else {
            post_cmd(OP_MARRY, _selected);
        }
        break;
    case 3:
        if (_selected == 0) {
            toast("Choisis d'abord un partenaire");
        } else {
            post_cmd(OP_FIGHT, _selected);
        }
        break;
    case 4:
        /* Divorce = effacer la memoire du couple, des deux cotes, avec
           l'animation de la montre. Aucun partenaire n'est requis : c'est le
           meme effet que « Effacer la memoire » du panneau. */
        _abort_wait = true;
        show_divorce(true);
        break;
    case 5:
        /* La tuile « Bebes » ouvre la collection. Concevoir un bebe se fait
           depuis cette page : c'est la qu'on voit la place qui reste. */
        show_page(PAGE_BABY);
        break;
    case 8:
        /* Jeu facultatif : on entre, on cherche, on ressort. Rien d'autre ne
           bouge. */
        show_page(PAGE_HIDE);
        break;
    case 7: {
        /* « Faire un bebe », depuis la page collection. Le partenaire est
           celui qu'on a choisi, sinon le conjoint (on peut s'etre marie en
           acceptant une demande, sans avoir jamais rien choisi). */
        uint32_t peer = _selected;
        if (peer == 0) {
            const tama_bond_t *b = tama_active_bond(&_st);
            if (b != nullptr && b->state == TAMA_BOND_MARRIED) {
                peer = b->id;
            }
        }
        if (peer == 0) {
            toast("Choisis d'abord un partenaire");
        } else {
            post_cmd(OP_BABY, peer);
        }
        break;
    }
    default:
        show_page(PAGE_HOME);
        break;
    }
}

#if defined(XZ_TAMATAP) || defined(XZ_TAMABENCH)
/* Banc : retrouve la tuile par son pictogramme et lui envoie CLICKED,
   la derniere etape de la sequence du doigt. Le journal dit sur quelle
   page on a atterri : si le cablage des donnees d'evenement est faux,
   rien ne se passe et la page ne bouge pas. */
void AppTamagoshi::debug_tap(int glyph)
{
    lv_obj_t *parent = (glyph == 6) ? _net : _home;
    if (parent == nullptr) {
        ESP_LOGE(TAG, "TAP %d : page absente", glyph);
        return;
    }
    const uint32_t n = lv_obj_get_child_count(parent);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(parent, i);
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) {
            continue;
        }
        if (lv_obj_get_width(c) < 44) {
            continue;
        }
        if ((int)(intptr_t)lv_obj_get_user_data(c) != glyph) {
            continue;
        }
        ESP_LOGI(TAG, "TAP icone %d a (%d,%d)", glyph,
                 (int)lv_obj_get_x(c), (int)lv_obj_get_y(c));
        lv_obj_send_event(c, LV_EVENT_CLICKED, nullptr);
        ESP_LOGI(TAG, "TAP icone %d -> page %d", glyph, _page);
        return;
    }
    ESP_LOGE(TAG, "TAP icone %d introuvable", glyph);
}
#endif /* XZ_TAMATAP || XZ_TAMABENCH */

#ifdef XZ_TAMATAP
void AppTamagoshi::debug_tap0_cb(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    lv_timer_del(t);
    if (self) {
        self->debug_tap(0);
    }
}

void AppTamagoshi::debug_tap_back_cb(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    lv_timer_del(t);
    if (self) {
        self->debug_tap(6);
    }
}
#endif

#ifdef XZ_TAMABENCH
/* Cherche un objet cliquable d'une taille donnee dans un sous-arbre. */
static lv_obj_t *bench_find(lv_obj_t *o, int w, int h)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_get_width(c) == w && lv_obj_get_height(c) == h &&
            lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) {
            return c;
        }
        lv_obj_t *r = bench_find(c, w, h);
        if (r != nullptr) {
            return r;
        }
    }
    return nullptr;
}

/* Banc complet : les six tuiles et le compagnon, un appui toutes les
   1,2 s. Chaque etape journalise la page atteinte, l'eventuelle
   surcouche de decouverte et le texte du toast. */
void AppTamagoshi::bench_cb(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    if (self == nullptr) {
        lv_timer_del(t);
        return;
    }
    static int step = 0;
    const int s = step++;

    switch (s) {
    case 0: self->debug_tap(1); break;      /* chercher  */
    case 1:
        /* Fermer : bouton 160 x 44 de la surcouche de decouverte. */
        if (self->_disc != nullptr) {
            lv_obj_t *close = bench_find(self->_disc, 160, 44);
            if (close != nullptr) {
                ESP_LOGI(TAG, "BANC fermer : bouton trouve");
                lv_obj_send_event(close, LV_EVENT_CLICKED, nullptr);
            } else {
                ESP_LOGE(TAG, "BANC fermer : bouton introuvable");
            }
        }
        break;
    default:
        lv_timer_del(t);
        return;
    }

    ESP_LOGI(TAG, "BANC %d : page %d, decouverte %s, toast %s", s, self->_page,
             (self->_disc != nullptr &&
              !lv_obj_has_flag(self->_disc, LV_OBJ_FLAG_HIDDEN)) ? "visible" : "cachee",
             (self->_toast != nullptr &&
              !lv_obj_has_flag(self->_toast, LV_OBJ_FLAG_HIDDEN))
                 ? lv_label_get_text(self->_toast) : "aucun");
}
#endif

#ifdef XZ_HITPROBE
/* Descend dans l'arbre comme le fait le pilote tactile : le dernier enfant
   visible et cliquable qui contient le point gagne. */
static lv_obj_t *probe_find(lv_obj_t *o, const lv_point_t *p)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (int i = (int)n - 1; i >= 0; i--) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) {
            continue;
        }
        lv_obj_t *r = probe_find(c, p);
        if (r != nullptr) {
            return r;
        }
    }
    return lv_obj_hit_test(o, p) ? o : nullptr;
}

void AppTamagoshi::probe_at(int x, int y, const char *what)
{
    lv_point_t p = {(lv_coord_t)x, (lv_coord_t)y};
    lv_obj_t *hit = probe_find(lv_scr_act(), &p);
    if (hit == nullptr) {
        ESP_LOGI(TAG, "HIT %-10s (%3d,%3d) -> rien", what, x, y);
        return;
    }
    lv_area_t a;
    lv_obj_get_coords(hit, &a);
    ESP_LOGI(TAG, "HIT %-10s (%3d,%3d) -> %dx%d [%d..%d %d..%d] ud=%d enfants=%u",
             what, x, y, (int)lv_area_get_width(&a), (int)lv_area_get_height(&a),
             (int)a.x1, (int)a.x2, (int)a.y1, (int)a.y2,
             (int)(intptr_t)lv_obj_get_user_data(hit),
             (unsigned)lv_obj_get_child_count(hit));
}

void AppTamagoshi::probe_cb(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    lv_timer_del(t);
    if (self == nullptr) {
        return;
    }
    static const char *const top[3] = {"haut-gauche", "haut-centre", "haut-droite"};
    static const char *const bot[3] = {"bas-gauche", "bas-centre", "bas-droite"};
    for (int i = 0; i < 3; i++) {
        self->probe_at(k_icon_x[i] + 22, 18 + 22, top[i]);
    }
    for (int i = 0; i < 3; i++) {
        self->probe_at(k_icon_x[i] + 22, 404 + 22, bot[i]);
    }
    self->probe_at(k_icon_x[0] + 22, 68, "legende");
    self->probe_at(205, 187, "compagnon");
    self->probe_at(205, 480, "vide-bas");
}
#endif

void AppTamagoshi::toast(const char *text)
{
    /* Appelee aussi depuis la tache de travail : dans ce cas on ne touche pas
       a LVGL, on passe par la file d'evenements d'interface. */
    if (_lvgl_task != nullptr && xTaskGetCurrentTaskHandle() != _lvgl_task) {
        post_toast(text);
        return;
    }
    if (_toast == nullptr) {
        return;
    }
    lv_label_set_text(_toast, text);
    lv_obj_remove_flag(_toast, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(_toast);
    _toast_until = esp_timer_get_time() + 2500000;
}

void AppTamagoshi::post_toast(const char *text)
{
    if (_ui_q == nullptr) {
        return;
    }
    UiEvt ev = {};
    ev.kind = UI_TOAST;
    snprintf(ev.text, sizeof(ev.text), "%s", text);
    xQueueSend(_ui_q, &ev, 0);
}

void AppTamagoshi::post_refresh(void)
{
    if (_ui_q == nullptr) {
        return;
    }
    UiEvt ev = {};
    ev.kind = UI_REFRESH;
    xQueueSend(_ui_q, &ev, 0);
}

void AppTamagoshi::on_icon_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    /* La cible courante est la tuile qui porte le rappel, meme si
       l'evenement a rebondi depuis un de ses enfants decoratifs. */
    lv_obj_t *t = (lv_obj_t *)lv_event_get_current_target(e);
    if (self == nullptr || t == nullptr) {
        return;
    }
    /* L'instance vient des donnees de l'evenement ; le pictogramme, des
       donnees de l'objet. Les deux etaient confondus auparavant, ce qui
       rendait tous les boutons muets (ou pire). */
    const int glyph = (int)(intptr_t)lv_obj_get_user_data(t);
    ESP_LOGI(TAG, "appui icone %d", glyph);
    self->on_icon(glyph);
}

void AppTamagoshi::on_pet_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    lv_obj_t *t = (lv_obj_t *)lv_event_get_target(e);
    if (self == nullptr || t == nullptr || t != self->_pet) {
        return;
    }
    self->show_page(PAGE_BABY);
}

void AppTamagoshi::on_back_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    lv_obj_t *t = (lv_obj_t *)lv_event_get_target(e);
    if (self == nullptr || t == nullptr) {
        return;
    }
    /* Le bouton « Fermer » est un petit-fils de la surcouche (carte ->
       bouton) : on remonte toute la chaine, pas seulement le parent
       direct. C'est ce qui rendait le bouton inoperant. */
    for (lv_obj_t *p = t; p != nullptr; p = lv_obj_get_parent(p)) {
        if (p == self->_disc) {
            lv_obj_add_flag(self->_disc, LV_OBJ_FLAG_HIDDEN);
            self->post_cmd(OP_SCAN_OFF, 0);
            self->_last_scan_ms = 0;
            return;
        }
    }
    self->show_page(PAGE_HOME);
}

void AppTamagoshi::on_peer_row_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    lv_obj_t *row = (lv_obj_t *)lv_event_get_target(e);
    if (self == nullptr || row == nullptr) {
        return;
    }

    /* Doigt pose / relache : la liste ne se reconstruit pas entre les deux. */
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->_row_down = true;
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->_row_down = false;
        if (self->_peer_dirty) {
            self->_peer_dirty = false;
            self->rebuild_peer_list();
        }
        return;
    }
    if (code != LV_EVENT_CLICKED) {
        return;
    }

    const uint32_t id = (uint32_t)(uintptr_t)lv_obj_get_user_data(row);
    self->_selected = id;
    if (self->_disc) {
        lv_obj_add_flag(self->_disc, LV_OBJ_FLAG_HIDDEN);
    }
    self->post_cmd(OP_SCAN_OFF, 0);
    char who[40] = "Partenaire choisi";
    const char *nm = nullptr;
    for (int i = 0; i < self->_peer_count; i++) {
        if (self->_peers[i].id == id) {
            nm = self->_peers[i].name;
            snprintf(who, sizeof(who), "Partenaire : %s", nm);
            break;
        }
    }
    /* Le choix est ecrit tout de suite : il survivra a l'extinction, mariage
       ou pas. */
    tama_remember_peer(&self->_st, id, nm);
    tama_store_save(&self->_st);
    self->toast(who);
    self->refresh_home();
}

/* ------------------------------------------------------------------ */
/* liste des partenaires                                               */
/* ------------------------------------------------------------------ */
void AppTamagoshi::rebuild_peer_list(void)
{
    if (_disc_list == nullptr) {
        return;
    }
    /* Jamais pendant qu'un doigt est sur une ligne : le dessous disparaitrait. */
    if (_row_down) {
        _peer_dirty = true;
        return;
    }
    lv_obj_clean(_disc_list);
    if (_peer_count == 0) {
        lv_obj_t *l = mk_label(_disc_list, "Aucun partenaire pour le moment",
                               &lv_font_montserrat_12, COL_DIM);
        lv_obj_set_width(l, 300);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        return;
    }
    for (int i = 0; i < _peer_count; i++) {
        lv_obj_t *row = mk_box(_disc_list, 0, 0, 320, 50, COL_CARD2, 10);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(COL_CYAN), 0);
        lv_obj_set_style_border_opa(row, LV_OPA_30, 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(row, (void *)(uintptr_t)_peers[i].id);
        lv_obj_add_event_cb(row, on_peer_row_cb, LV_EVENT_CLICKED, this);
        lv_obj_add_event_cb(row, on_peer_row_cb, LV_EVENT_PRESSED, this);
        lv_obj_add_event_cb(row, on_peer_row_cb, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(row, on_peer_row_cb, LV_EVENT_PRESS_LOST, this);

        lv_obj_t *n = mk_label(row, _peers[i].name, &lv_font_montserrat_16, COL_TEXT);
        lv_obj_set_pos(n, 12, 8);

        char sub[48];
        snprintf(sub, sizeof(sub), "%08X  %d dBm",
                 (unsigned)_peers[i].id, _peers[i].rssi);
        lv_obj_t *s = mk_label(row, sub, &lv_font_montserrat_10, COL_DIM);
        lv_obj_set_pos(s, 12, 28);
    }
}

/* ------------------------------------------------------------------ */
/* page reseau                                                        */
/* ------------------------------------------------------------------ */
void AppTamagoshi::net_scan(void)
{
    if (_net_list == nullptr) {
        return;
    }
    lv_obj_clean(_net_list);
    lv_obj_t *info = mk_label(_net_list, "Recherche en cours...",
                              &lv_font_montserrat_12, COL_DIM);
    (void)info;

    wifi_scan_config_t sc = {};
    sc.show_hidden = 1;
    esp_err_t err = esp_wifi_scan_start(&sc, true);
    if (err != ESP_OK) {
        lv_obj_clean(_net_list);
        lv_obj_t *l = mk_label(_net_list, esp_err_to_name(err),
                               &lv_font_montserrat_12, COL_RED);
        (void)l;
        return;
    }

    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    if (n > 12) {
        n = 12;
    }
    lv_obj_clean(_net_list);
    if (n == 0) {
        lv_obj_t *l = mk_label(_net_list, "Aucun reseau trouve",
                               &lv_font_montserrat_12, COL_DIM);
        (void)l;
        return;
    }

    wifi_ap_record_t *recs = (wifi_ap_record_t *)calloc(n, sizeof(wifi_ap_record_t));
    if (recs == nullptr) {
        return;
    }
    uint16_t got = n;
    esp_wifi_scan_get_ap_records(&got, recs);
    _net_count = got;
    for (int i = 0; i < got; i++) {
        memcpy(_net_ssids[i], recs[i].ssid, 32);
        _net_ssids[i][32] = '\0';

        lv_obj_t *row = mk_box(_net_list, 0, 0, 386, 46, COL_CARD, 10);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(row, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, on_net_row_cb, LV_EVENT_CLICKED, this);

        char line[56];
        snprintf(line, sizeof(line), "%.32s", _net_ssids[i][0] ? _net_ssids[i] : "(cache)");
        lv_obj_t *l = mk_label(row, line, &lv_font_montserrat_14, COL_TEXT);
        lv_obj_set_pos(l, 12, 12);

        char rssi[24];
        snprintf(rssi, sizeof(rssi), "%d dBm", recs[i].rssi);
        lv_obj_t *r = mk_label(row, rssi, &lv_font_montserrat_10, COL_DIM);
        lv_obj_align(r, LV_ALIGN_RIGHT_MID, -12, 0);
    }
    free(recs);
}

void AppTamagoshi::net_choose(int index)
{
    if (index < 0 || index >= _net_count) {
        return;
    }
    snprintf(_net_ssid, sizeof(_net_ssid), "%s", _net_ssids[index]);
    _net_pass[0] = '\0';

    if (_net_kb) {
        lv_obj_del(_net_kb);
        _net_kb = nullptr;
    }
    if (_net_ta) {
        lv_obj_del(_net_ta);
        _net_ta = nullptr;
    }

    _net_ta = lv_textarea_create(_net);
    lv_textarea_set_one_line(_net_ta, true);
    lv_textarea_set_password_mode(_net_ta, true);
    lv_textarea_set_max_length(_net_ta, 64);
    lv_textarea_set_placeholder_text(_net_ta, "mot de passe");
    lv_obj_set_size(_net_ta, 386, 52);
    lv_obj_set_pos(_net_ta, 12, 116);
    lv_obj_set_style_text_font(_net_ta, &lv_font_montserrat_18, 0);

    lv_obj_t *lbl = mk_label(_net, _net_ssid, &lv_font_montserrat_14, COL_DIM);
    lv_obj_set_pos(lbl, 14, 92);

    _net_kb = lv_keyboard_create(_net);
    lv_obj_set_size(_net_kb, LV_PCT(100), 250);
    lv_obj_align(_net_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_mode(_net_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(_net_kb, _net_ta);
    lv_obj_add_event_cb(_net_kb, on_kb_ready, LV_EVENT_READY, this);
    lv_obj_add_event_cb(_net_kb, on_kb_cancel, LV_EVENT_CANCEL, this);
    lv_obj_move_foreground(_net_kb);
}

void AppTamagoshi::net_connect(const char *ssid, const char *pass)
{
    wifi_config_t wc = {};
    const size_t sl = strnlen(ssid, 32);
    const size_t pl = strnlen(pass, 64);
    memcpy(wc.sta.ssid, ssid, sl);
    memcpy(wc.sta.password, pass, pl);
    wc.sta.threshold.authmode = (pl == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wc);
    if (err == ESP_OK) {
        esp_wifi_disconnect();
        esp_wifi_connect();
        ESP_LOGI(TAG, "reseau %s enregistre", ssid);
    } else {
        ESP_LOGW(TAG, "config WiFi : %s", esp_err_to_name(err));
    }
}

void AppTamagoshi::net_save_hash(void)
{
    if (_net_ssid[0] == '\0') {
        return;
    }
    const uint32_t h = tama_fnv1a(_net_ssid, strlen(_net_ssid));
    if (h == _st.net_hash) {
        return;
    }
    _st.net_hash = h;
    tama_store_save(&_st);
    tama_ble_set_net_hash(h);
}

void AppTamagoshi::on_net_row_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    lv_obj_t *row = (lv_obj_t *)lv_event_get_target(e);
    if (self == nullptr || row == nullptr) {
        return;
    }
    self->net_choose((int)(intptr_t)lv_obj_get_user_data(row));
}

void AppTamagoshi::on_net_scan_cb(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    if (self) {
        self->net_scan();
    }
}

void AppTamagoshi::on_kb_ready(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    if (self == nullptr || self->_net_ta == nullptr) {
        return;
    }
    snprintf(self->_net_pass, sizeof(self->_net_pass), "%s",
             lv_textarea_get_text(self->_net_ta));
    if (self->_net_kb) {
        lv_obj_del(self->_net_kb);
        self->_net_kb = nullptr;
    }
    if (self->_net_ta) {
        lv_obj_del(self->_net_ta);
        self->_net_ta = nullptr;
    }
    self->net_connect(self->_net_ssid, self->_net_pass);
    self->net_save_hash();
    self->toast("Reseau enregistre");
    self->refresh_net();
}

void AppTamagoshi::on_kb_cancel(lv_event_t *e)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_event_get_user_data(e);
    if (self == nullptr) {
        return;
    }
    if (self->_net_kb) {
        lv_obj_del(self->_net_kb);
        self->_net_kb = nullptr;
    }
    if (self->_net_ta) {
        lv_obj_del(self->_net_ta);
        self->_net_ta = nullptr;
    }
}

/* ------------------------------------------------------------------ */
/* boucle d'interface                                                  */
/* ------------------------------------------------------------------ */
void AppTamagoshi::on_tick(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    if (self == nullptr || !self->_running) {
        return;
    }
    self->on_ui_drain(self);

    /* Le jeu « cache-cache » vit a 10 Hz : c'est lui qui lit le signal. */
    if (self->_page == PAGE_HIDE) {
        self->hide_tick();
    }

    const int64_t now = esp_timer_get_time();
    if (self->_toast_until != 0 && now > self->_toast_until) {
        if (self->_toast) {
            lv_obj_add_flag(self->_toast, LV_OBJ_FLAG_HIDDEN);
        }
        self->_toast_until = 0;
    }

    /* La recherche a une duree de vie, QUELLE QUE SOIT la page affichee :
       avant, elle ne s'arretait que si la liste etait visible, et une montre
       laissee sur l'accueil scannait sans fin (radio occupee, journal sature,
       liste reconstruite sans arret). */
    const uint32_t now_ms = (uint32_t)(now / 1000);
    if (self->_last_scan_ms != 0 && now_ms > self->_last_scan_ms) {
        self->_last_scan_ms = 0;
        self->post_cmd(OP_SCAN_OFF, 0);
        if (self->_disc != nullptr &&
            !lv_obj_has_flag(self->_disc, LV_OBJ_FLAG_HIDDEN) &&
            self->_disc_hint) {
            lv_label_set_text(self->_disc_hint, "Recherche terminee");
        }
    }

    /* Grossesse : une fois par seconde suffit, et c'est la seule chose qui
       fait avancer le temps quand l'application est ouverte. */
    if (now_ms - self->_preg_tick_ms >= 1000) {
        self->_preg_tick_ms = now_ms;
        /* La piranha frappe une fois par minute : la meme horloge fait aussi
           avancer son acharnement. */
        self->tick_power();
        /* Carte d'un pouvoir long ouverte : le compte a rebours vit. */
        if (self->_ov != nullptr && self->_ov_mode == OV_POWER_RUN &&
            self->_ov_sub != nullptr) {
            const bool long_power = (self->_power_kind == TAMA_PERSO_PIRANHA ||
                                     self->_power_kind == TAMA_PERSO_AURA);
            if (!long_power) {
                lv_obj_add_flag(self->_ov_sub, LV_OBJ_FLAG_HIDDEN);
            } else {
                char sb[48];
                const int left =
                    tama_power_left(&self->_st, (uint32_t)time(nullptr));
                if (self->_st.eff.kind != 0 && left > 0) {
                    snprintf(sb, sizeof(sb), "%s - %d min %02d s",
                             tama_perso_name(self->_power_kind), left / 60,
                             left % 60);
                } else {
                    snprintf(sb, sizeof(sb), "%s - termine",
                             tama_perso_name(self->_power_kind));
                }
                lv_label_set_text(self->_ov_sub, sb);
                lv_obj_set_style_text_color(
                    self->_ov_sub,
                    lv_color_hex(tama_perso_rgb(self->_power_kind)), 0);
                lv_obj_remove_flag(self->_ov_sub, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (self->_ov != nullptr && self->_ov_mode == OV_POWER_MIRROR &&
                   self->_ov_sub != nullptr) {
            /* Le pouvoir de l'autre montre : pas de compte a rebours ici. Son
               horloge n'est pas la notre, et nous n'avons aucun effet a
               suivre — un chiffre serait faux. */
            lv_obj_add_flag(self->_ov_sub, LV_OBJ_FLAG_HIDDEN);
        }
        if (self->tick_pregnancy()) {
            self->show_birth();
        } else if (tama_is_pregnant(&self->_st)) {
            /* La page collection est ouverte mais sans carte de grossesse
               (rafraichissement perdu, grossesse armee pendant qu'on etait
               ailleurs) : on la reconstruit, sinon la montre qui recoit la
               demande reste sur une page sans compte a rebours. */
            if (self->_page == PAGE_BABY && self->_baby_body != nullptr &&
                self->_preg_lbl == nullptr) {
                self->refresh_baby();
            } else {
                self->update_pregnancy_ui();
            }
        }
    }
}

void AppTamagoshi::on_anim(lv_timer_t *t)
{
    AppTamagoshi *self = (AppTamagoshi *)lv_timer_get_user_data(t);
    if (self == nullptr || !self->_running) {
        return;
    }

    /* Surcouche ouverte : c'est SON animation qui tourne, pas celle du pet. */
    if (self->_ov != nullptr &&
        !lv_obj_has_flag(self->_ov, LV_OBJ_FLAG_HIDDEN)) {
        if (self->_ov_count > 1 && self->_ov_img != nullptr &&
            self->_ov_frames != nullptr) {
            self->_ov_frame = (self->_ov_frame + 1) % self->_ov_count;
            lv_image_set_src(self->_ov_img, &self->_ov_frames[self->_ov_frame]);
        }
        return;
    }

    if (self->_pet == nullptr || pet_frame_count <= 1) {
        return;
    }
    self->_frame = (self->_frame + 1) % pet_frame_count;
    lv_image_set_src(self->_pet, &pet_frames[self->_frame]);
}

void AppTamagoshi::on_ui_drain(AppTamagoshi *self)
{
    UiEvt ev;
    while (xQueueReceive(self->_ui_q, &ev, 0) == pdTRUE) {
        switch (ev.kind) {
        case UI_REFRESH:
            self->_busy = false;
            self->_busy_text[0] = '\0';
            self->refresh_all();
            break;
        case UI_BUSY:
            self->_busy = true;
            snprintf(self->_busy_text, sizeof(self->_busy_text), "%.39s", ev.text);
            self->refresh_home();
            break;
        case UI_TOAST:
            self->toast(ev.text);
            break;
        case UI_PEER: {
            /* Un meme pair est annonce plusieurs fois par seconde : on ne
               reconstruit la liste que si quelque chose change vraiment,
               sinon on passait son temps a detruire et recreer les lignes. */
            int idx = -1;
            for (int i = 0; i < self->_peer_count; i++) {
                if (self->_peers[i].id == ev.a) {
                    idx = i;
                    break;
                }
            }
            bool changed = false;
            if (idx < 0) {
                if (self->_peer_count < 8) {
                    idx = self->_peer_count++;
                    self->_peers[idx].id = ev.a;
                    self->_peers[idx].rssi = (int8_t)ev.b;
                    snprintf(self->_peers[idx].name, sizeof(self->_peers[idx].name),
                             "%.11s", ev.text);
                    changed = true;
                }
            } else {
                self->_peers[idx].rssi = (int8_t)ev.b;
                if (strncmp(self->_peers[idx].name, ev.text,
                            sizeof(self->_peers[idx].name) - 1) != 0) {
                    snprintf(self->_peers[idx].name, sizeof(self->_peers[idx].name),
                             "%.11s", ev.text);
                    changed = true;
                }
            }
            if (changed) {
                self->rebuild_peer_list();
                self->refresh_home();
            }
            break;
        }
        case UI_OVERLAY:
            self->show_overlay((int)ev.a, ev.text, (int)ev.b);
            break;
        case UI_OV_HIDE:
            self->hide_overlay();
            break;
        case UI_POWER: {
            /* Un pouvoir est arrive par le BLE : meme carte, meme animation
               que celui qui l'a lance. */
            self->_sel_baby = ev.a;
            self->_power_kind = (uint8_t)ev.b;
            tama_power_t r = {};
            r.fired = 1;
            r.kind = (uint8_t)ev.b;
            r.deaths = (uint8_t)(ev.c & 0xFF);
            r.blocked = (uint8_t)((ev.c >> 8) & 0xFF);
            self->show_power_result(ev.a, &r);
            self->_wave = (r.kind == TAMA_PERSO_TERRO ||
                           r.kind == TAMA_PERSO_SOLAIRE ||
                           r.kind == TAMA_PERSO_NEUTRE);
            if (self->_page == PAGE_BABY) {
                self->refresh_baby();
            }
            break;
        }
        case UI_POWER_FAR: {
            /* Le pouvoir de l'autre montre : la carte s'affiche, mais notre
               collection ne bouge pas — ce ne sont pas nos bebes. */
            const int kind = (int)(ev.a & 0xFF);
            self->show_power_mirror(kind, (uint32_t)ev.b);
            self->_wave = (kind == TAMA_PERSO_TERRO ||
                           kind == TAMA_PERSO_SOLAIRE ||
                           kind == TAMA_PERSO_NEUTRE);
            if (self->_page == PAGE_BABY) {
                self->refresh_baby();
            }
            break;
        }
        default:
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* tache de travail                                                    */
/* ------------------------------------------------------------------ */
void AppTamagoshi::worker_entry(void *arg)
{
    AppTamagoshi *self = (AppTamagoshi *)arg;
    self->worker_loop();
}

void AppTamagoshi::post_cmd(uint8_t op, uint32_t peer)
{
    if (_cmd_q == nullptr || !_running) {
        return;
    }
    if (op == OP_MARRY || op == OP_FIGHT || op == OP_BABY) {
        _busy = true;
        const char *txt = (op == OP_MARRY) ? "Mariage..."
                        : (op == OP_FIGHT) ? "Combat..." : "Bebe...";
        snprintf(_busy_text, sizeof(_busy_text), "%s", txt);
        refresh_home();
    }
    Cmd c = {};
    c.op = op;
    c.peer = peer;
    xQueueSend(_cmd_q, &c, 0);
}

void AppTamagoshi::post_power_cmd(uint32_t peer, uint32_t baby, uint32_t at)
{
    if (_cmd_q == nullptr || !_running) {
        return;
    }
    Cmd c = {};
    c.op = OP_POWER;
    c.peer = peer;
    c.a = baby;
    c.b = at;
    c.kind = _power_kind;
    memcpy(c.genome, _power_genome, TAMA_GENOME_LEN);
    xQueueSend(_cmd_q, &c, 0);
}

void AppTamagoshi::worker_loop(void)
{
    for (;;) {
#ifdef TAMA_SELFTEST
        selftest_tick();          /* l'appli n'est pas ouverte : hors garde */
#endif
        /* Les trames recues sont decodees ici, sur cette tache (10 Ko), et non
           sur celle de NimBLE : c'est ce qui faisait redemarrer la montre qui
           recevait une demande. */
        if (_ble_on || tama_ble_started()) {
            tama_ble_poll();
        }
        Cmd c;
        if (xQueueReceive(_cmd_q, &c, pdMS_TO_TICKS(40)) == pdTRUE) {
            if (_running) {
                switch (c.op) {
                case OP_BLE_ON:
                    if (!_ble_on) {
                        /* On annonce le nom du compagnon, pas "TP-XXXX" : c'est
                         * lui que l'autre montre affiche en decouvrant. Le nom
                         * technique reste le repli si le compagnon n'en a pas. */
                        const char *adv_name =
                            (_st.pet.name[0] != '\0') ? _st.pet.name : _st.device_name;
                        const esp_err_t e = tama_ble_start(
                            _st.device_id, adv_name, _st.net_hash,
                            on_peer_cb, on_msg_cb, this);
                        _ble_on = (e == ESP_OK);
                        ESP_LOGI(TAG, "BLE %s", _ble_on ? "demarre" : "indisponible");
                    }
                    break;
                case OP_SCAN_ON:
                    do_discover(true);
                    break;
                case OP_SCAN_OFF:
                    do_discover(false);
                    break;
                case OP_MARRY:
                    do_marry(c.peer);
                    break;
                case OP_FIGHT:
                    do_fight(c.peer);
                    break;
                case OP_DIVORCE:
                    do_divorce(c.peer);
                    break;
                case OP_BABY:
                    do_baby(c.peer);
                    break;
                case OP_POWER:
                    do_power(c.peer, c.a, c.b, c.kind, c.genome);
                    break;
                default:
                    break;
                }
            }
            if (c.op >= OP_MARRY && c.op != OP_POWER) {
                UiEvt ev = {};
                ev.kind = UI_REFRESH;
                xQueueSend(_ui_q, &ev, 0);
            }
        }

        MsgItem mi;
        while (xQueueReceive(_msg_q, &mi, 0) == pdTRUE) {
            if (_running) {
                handle_msg(&mi.m, mi.peer);
            } else {
                /* Application fermee : le message est perdu. On le dit, sinon
                   l'autre montre attend une reponse qui n'arrivera jamais. */
                ESP_LOGW(TAG, "message %s de %08X ignore : application fermee",
                         tama_msg_name(mi.m.type), (unsigned)mi.peer);
            }
        }
    }
}

void AppTamagoshi::do_discover(bool on)
{
    if (!_ble_on) {
        return;
    }
    tama_ble_scan(on);
    if (on) {
        /* Pendant le cache-cache, le scan reste ouvert : il EST le jeu. */
        _last_scan_ms = (_page == PAGE_HIDE)
                            ? 0
                            : (uint32_t)(esp_timer_get_time() / 1000) + 15000;
    }
}

/* ------------------------------------------------------------------ */
/* protocole                                                           */
/* ------------------------------------------------------------------ */
void AppTamagoshi::fill_pet(tama_msg_t *m, uint8_t type)
{
    tama_msg_clear(m, type, _st.device_id);
    m->seq = _seq++;
    m->net_hash = _st.net_hash;
    m->pet_id = _st.pet.id;
    m->generation = _st.pet.generation;
    m->stage = _st.pet.stage;
    m->hunger = _st.pet.hunger;
    m->joy = _st.pet.joy;
    memcpy(m->genome, _st.pet.genome, TAMA_GENOME_LEN);
    tama_pet_stats(&_st.pet, &m->hp, &m->atk, &m->def, &m->spd);
    snprintf(m->name, sizeof(m->name), "%s", _st.pet.name);
}

void AppTamagoshi::peer_pet_from(const tama_msg_t *m, tama_pet_t *out) const
{
    memset(out, 0, sizeof(*out));
    out->id = m->pet_id;
    out->generation = m->generation;
    out->stage = m->stage;
    out->hunger = m->hunger;
    out->joy = m->joy;
    memcpy(out->genome, m->genome, TAMA_GENOME_LEN);
    snprintf(out->name, sizeof(out->name), "%s", m->name);
}

esp_err_t AppTamagoshi::send_msg(uint32_t peer, const tama_msg_t *m)
{
    esp_err_t e = ESP_FAIL;
    /* Trois essais, chacun reparti d'un lien neuf : le premier peut tomber
       pendant que l'autre montre coupe son lien, le suivant passe. */
    for (int attempt = 0; attempt < 3; attempt++) {
        e = tama_ble_send(peer, m, 8000);
        if (e == ESP_OK) {
            return e;
        }
        ESP_LOGW(TAG, "envoi %s, essai %d : %s", tama_msg_name(m->type),
                 attempt + 1, esp_err_to_name(e));
        tama_ble_close(peer);
        vTaskDelay(pdMS_TO_TICKS(250 + 250 * attempt));
    }
    ESP_LOGW(TAG, "envoi %s : abandon (%s)", tama_msg_name(m->type),
             esp_err_to_name(e));
    return e;
}

bool AppTamagoshi::wait_reply(uint32_t peer, uint8_t type, tama_msg_t *out,
                              uint32_t timeout_ms)
{
    const int64_t t0 = esp_timer_get_time();
    while ((esp_timer_get_time() - t0) < (int64_t)timeout_ms * 1000) {
        /* Une trame recue n'est decodee QUE par ici : sans cet appel, la
           reponse de l'autre montre restait dans la file de la pile BLE
           pendant tout le temps d'attente — d'ou des actions qui semblaient
           bloquees 45 s. */
        tama_ble_poll();
        if (_abort_wait) {
            _abort_wait = false;
            _aborted = true;
            return false;
        }
        MsgItem mi;
        if (xQueueReceive(_msg_q, &mi, pdMS_TO_TICKS(50)) == pdTRUE) {
            /* On accepte la reponse si elle vient du bon pair, que la pile
               l'identifie par l'identifiant annonce (src) ou par le lien. */
            if (mi.m.type == type && (mi.m.src == peer || mi.peer == peer)) {
                *out = mi.m;
                return true;
            }
            handle_msg(&mi.m, mi.peer);
        }
        /* L'autotest n'ouvre pas l'application : la fenetre d'ecoute doit
           quand meme courir, sinon le test s'arrete avant la reponse. */
        if (!_running && !_no_ui) {
            return false;
        }
    }
    return false;
}

void AppTamagoshi::do_marry(uint32_t peer)
{
    if (!tama_can_marry(&_st)) {
        toast("Tu es deja marie");
        return;
    }

    /* La radio se consacre a l'echange : plus de balayage pendant l'action. */
    do_discover(false);
    _aborted = false;
    _abort_wait = false;

    /* On montre tout de suite SA propre animation de mariage : la demande
       part pendant qu'elle tourne, et l'attente se lit sur l'ecran. */
    const char *who = peer_label(peer);
    char txt[64];
    snprintf(txt, sizeof(txt), "Demande envoyee a %.16s.\nEn attente de sa reponse...", who);
    post_overlay(OV_MARRY_WAIT, txt, 0);

    tama_msg_t m;
    fill_pet(&m, TAMA_MSG_MARRY_REQ);
    if (send_msg(peer, &m) != ESP_OK) {
        ESP_LOGW(TAG, "mariage : partenaire injoignable");
        post_overlay(OV_MARRY_NO, "Partenaire injoignable.\nRapproche les deux montres.", 0);
        return;
    }
    /* On libere le lien : c'est la seule facon pour l'autre montre de nous
       repondre, puisqu'elle ne peut pas nous notifier — elle se connectera et
       ECRIRA sa reponse, sens qui marche toujours. */
    tama_ble_close(peer);
    vTaskDelay(pdMS_TO_TICKS(120));       /* on laisse la pile respirer */
    tama_msg_t r;
    bool got = wait_reply(peer, TAMA_MSG_MARRY_ACK, &r, 9000);
    if (!got && !_aborted) {
        /* Rien en 9 s : on redemande la MEME demande. L'autre montre la
           reconnait et renvoie sa reponse sans redemander a son utilisateur
           (utile quand une notification s'est perdue). */
        ESP_LOGW(TAG, "mariage : pas de reponse, on redemande");
        send_msg(peer, &m);
        tama_ble_close(peer);
        vTaskDelay(pdMS_TO_TICKS(120));
        got = wait_reply(peer, TAMA_MSG_MARRY_ACK, &r, 28000);
    }
    if (!got) {
        if (_aborted) {
            /* L'utilisateur a ferme la carte : on rend la main tout de suite. */
            ESP_LOGI(TAG, "mariage : attente interrompue");
            post_overlay_hide();
            return;
        }
        ESP_LOGW(TAG, "mariage : pas de reponse");
        post_overlay(OV_MARRY_NO, "Pas de reponse.\nL'autre montre n'a pas repondu.", 0);
        return;
    }
    if (!r.accept) {
        ESP_LOGI(TAG, "mariage refuse");
        post_overlay(OV_MARRY_NO, "Demande refusee.", 0);
        return;
    }
    tama_marry(&_st, peer, r.name, nullptr, (uint32_t)time(nullptr));
    const int idx = tama_bond_find(&_st, peer);
    if (idx >= 0) {
        _st.bonds[idx].pet_id = r.pet_id;
    }
    tama_store_save(&_st);
    ESP_LOGI(TAG, "mariage : accepte par %08X", (unsigned)peer);
    snprintf(txt, sizeof(txt), "%s et toi etes maries.",
             (r.name[0] != '\0') ? r.name : who);
    post_overlay(OV_MARRY_OK, txt, 0);
    ESP_LOGI(TAG, "pile de la tache de travail : %u octets libres",
             (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)));
}

void AppTamagoshi::do_divorce(uint32_t peer)
{
    /* Prevenir l'autre montre (si on en a une) : elle effacera sa memoire du
       couple et montrera sa propre animation. Sans reponse, on divorce quand
       meme de son cote. */
    if (peer != 0) {
        do_discover(false);
        tama_msg_t m;
        tama_msg_clear(&m, TAMA_MSG_DIVORCE, _st.device_id);
        m.seq = _seq++;
        m.partner_id = peer;
        if (send_msg(peer, &m) == ESP_OK) {
            tama_ble_close(peer);
            vTaskDelay(pdMS_TO_TICKS(120));
            tama_msg_t r;
            wait_reply(peer, TAMA_MSG_DIVORCE_ACK, &r, 4000);
        }
    }

    /* Meme effet que « Effacer la memoire » du panneau : l'etat repart neuf,
       l'identifiant de la montre et son nom compile sont conserves. */
    tama_store_reset(&_st);
    _selected = 0;
    _peer_count = 0;
    ESP_LOGI(TAG, "divorce : memoire effacee (seq %u)", (unsigned)_st.save_seq);
}

void AppTamagoshi::do_baby(uint32_t peer)
{
    if (!tama_is_married_to(&_st, peer)) {
        post_toast("Il faut d'abord se marier");
        return;
    }
    if (tama_is_pregnant(&_st)) {
        post_toast("Une grossesse est deja en cours");
        return;
    }
    if (tama_baby_full(&_st)) {
        post_toast("La maison est pleine (10 bebes)");
        return;
    }

    do_discover(false);
    _aborted = false;
    _abort_wait = false;

    tama_msg_t m;
    fill_pet(&m, TAMA_MSG_BABY_REQ);
    m.nonce = esp_random();
    if (m.nonce == 0) {
        m.nonce = 1;
    }
    if (send_msg(peer, &m) != ESP_OK) {
        post_toast("Partenaire injoignable");
        return;
    }
    tama_ble_close(peer);
    vTaskDelay(pdMS_TO_TICKS(120));

    tama_msg_t r;
    bool got = wait_reply(peer, TAMA_MSG_BABY_ACK, &r, 9000);
    if (!got && !_aborted) {
        /* Meme demande, meme nonce : l'autre montre reconnait le bebe et
           confirme au lieu de refuser. */
        ESP_LOGI(TAG, "bebe : pas de reponse, on redemande la meme chose");
        send_msg(peer, &m);
        tama_ble_close(peer);
        vTaskDelay(pdMS_TO_TICKS(120));
        got = wait_reply(peer, TAMA_MSG_BABY_ACK, &r, 21000);
    }
    if (!got) {
        if (_aborted) {
            post_overlay_hide();
            return;
        }
        post_toast("Pas de reponse");
        return;
    }
    if (!r.accept) {
        post_toast("Refuse");
        return;
    }

    tama_pet_t other;
    peer_pet_from(&r, &other);
    const uint32_t seed = tama_fight_seed(m.nonce, r.nonce, _st.device_id, peer);
    tama_baby_t baby;
    tama_baby_make_sym(&baby, &_st.pet, &other, seed, _st.device_id);
    if (r.baby_id != 0 && r.baby_id != baby.id) {
        ESP_LOGW(TAG, "bebe : tirages differents (moi %08X, elle %08X)",
                 (unsigned)baby.id, (unsigned)r.baby_id);
    }

    /* Le bebe est deja tire : il ne reste qu'a attendre l'heure. Les deux
       montres ont le meme (meme graine, memes parents). */
    if (!tama_expect_baby(&_st, &baby, (uint32_t)time(nullptr))) {
        /* L'autre montre a accepte mais ici c'est impossible : mieux vaut le
           dire que rester muet, sinon on croit que rien ne s'est passe. */
        ESP_LOGE(TAG, "grossesse impossible ici : %s",
                 !tama_has_active_partner(&_st) ? "pas marie"
                 : tama_is_pregnant(&_st)       ? "deja enceinte"
                                                : "maison pleine");
        post_toast("Le bebe arrive chez l'autre montre");
        return;
    }
    tama_store_save(&_st);
    ESP_LOGI(TAG, "grossesse ouverte : %s (garde %08X) dans %d s", baby.name,
             (unsigned)baby.owner, TAMA_GESTATION_S);
    post_toast("Un bebe arrive dans 1 h");
    post_refresh();
}

void AppTamagoshi::do_fight(uint32_t peer)
{
    /* Le defi n'est pas automatique : l'autre montre doit l'accepter. En
       attendant, on joue sa propre animation de combat. */
    do_discover(false);
    _aborted = false;
    _abort_wait = false;
    const char *who = peer_label(peer);
    char txt[64];
    snprintf(txt, sizeof(txt), "Defi envoye a %.16s.\nEn attente de sa reponse...", who);
    post_overlay(OV_FIGHT_WAIT, txt, 0);

    tama_msg_t m;
    fill_pet(&m, TAMA_MSG_FIGHT_REQ);
    m.nonce = esp_random();
    {
        const tama_baby_t *b = tama_baby_last(&_st);
        m.baby_id = (b != nullptr && b->owner == _st.device_id) ? b->id : 0;
    }
    m.baby_owner = m.baby_id ? _st.device_id : 0;
    if (send_msg(peer, &m) != ESP_OK) {
        ESP_LOGW(TAG, "combat : partenaire injoignable");
        post_overlay(OV_FIGHT_NO, "Partenaire injoignable.\nRapproche les deux montres.", 0);
        return;
    }
    tama_ble_close(peer);
    vTaskDelay(pdMS_TO_TICKS(120));
    tama_msg_t r;
    bool got = wait_reply(peer, TAMA_MSG_FIGHT_ACK, &r, 9000);
    if (!got && !_aborted) {
        ESP_LOGW(TAG, "combat : pas de reponse, on redemande");
        send_msg(peer, &m);
        tama_ble_close(peer);
        vTaskDelay(pdMS_TO_TICKS(120));
        got = wait_reply(peer, TAMA_MSG_FIGHT_ACK, &r, 28000);
    }
    if (!got) {
        if (_aborted) {
            ESP_LOGI(TAG, "combat : attente interrompue");
            post_overlay_hide();
            return;
        }
        ESP_LOGW(TAG, "combat : pas de reponse");
        post_overlay(OV_FIGHT_NO, "Pas de reponse.\nL'autre montre n'a pas repondu.", 0);
        return;
    }
    if (!r.accept) {
        ESP_LOGI(TAG, "combat refuse");
        post_overlay(OV_FIGHT_NO, "Defi refuse.", 0);
        return;
    }
    handle_fight_result(peer, &r, m.nonce, r.nonce, _st.device_id, peer);
    ESP_LOGI(TAG, "pile de la tache de travail : %u octets libres",
             (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)));
}

void AppTamagoshi::handle_fight_result(uint32_t peer, const tama_msg_t *peer_msg,
                                       uint32_t nonce_self, uint32_t nonce_peer,
                                       uint32_t id_init, uint32_t id_resp)
{
    tama_pet_t other;
    peer_pet_from(peer_msg, &other);

    const uint32_t seed = tama_fight_seed(nonce_self, nonce_peer, id_init, id_resp);
    int self_won = 0;
    uint8_t d_self = 0, d_peer = 0;
    uint16_t hp_self = 0, hp_peer = 0;
    tama_fight_duel(&_st.pet, &other, seed, &self_won, &d_self, &d_peer,
                    &hp_self, &hp_peer);

    int idx = tama_bond_find(&_st, peer);
    if (idx < 0) {
        idx = tama_bond_upsert(&_st, peer, peer_msg->name, nullptr);
    }
    if (idx >= 0) {
        _st.bonds[idx].fights++;
        if (self_won == 1) {
            _st.bonds[idx].wins++;
        }
    }
    _st.fight_count++;
    tama_log_add(&_st, self_won == 1 ? TAMA_EV_FIGHT_WIN
                     : (self_won == 0 ? TAMA_EV_FIGHT_LOSS : TAMA_EV_FIGHT_WIN),
                 peer, 0, (uint32_t)time(nullptr));
    tama_store_save(&_st);

    char txt[64];
    snprintf(txt, sizeof(txt), "%s contre %s\nPV : %u · %u",
             _st.pet.name, peer_msg->name, (unsigned)hp_self,
             (unsigned)hp_peer);
    post_overlay(OV_FIGHT_RES, txt, self_won);

    if (self_won == 1 && peer_msg->baby_id != 0 &&
        peer_msg->baby_owner == peer) {
        do_steal(peer, peer_msg->baby_id);
    }
}

void AppTamagoshi::do_power(uint32_t peer, uint32_t baby, uint32_t at,
                            uint8_t kind, const uint8_t *genome)
{
    tama_msg_t m;
    fill_pet(&m, TAMA_MSG_POWER);
    m.baby_id = baby;
    m.nonce = at;                /* l'heure du declenchement, pas la mienne */
    m.flags = (uint16_t)kind;

    /* Figes au moment du tir par fire_power : apres, le bebe peut avoir
       disparu (le terroriste se tue). L'identifiant seul ne suffit pas a le
       reconnaitre — deux montres ont deja eu le meme numero pour deux bebes
       differents —, le genome tranche. */
    if (genome != nullptr) {
        memcpy(m.genome, genome, TAMA_GENOME_LEN);
    }

    if (send_msg(peer, &m) != ESP_OK) {
        /* Le pair n'est peut-etre plus dans le cache (aucune recherche
           recente) : on balaie quatre secondes, puis on reessaie. Sans cela,
           « Activer » echouait silencieusement quand la recherche d'ouverture
           etait finie. */
        ESP_LOGI(TAG, "pouvoir : pair inconnu, balayage de 4 s");
        do_discover(true);
        vTaskDelay(pdMS_TO_TICKS(4000));
        do_discover(false);
        if (send_msg(peer, &m) != ESP_OK) {
            ESP_LOGW(TAG, "pouvoir : envoi impossible");
            return;
        }
    }
    /* Comme pour le mariage : on referme derriere soi pour que l'autre montre
       puisse ouvrir SON lien et repondre. Sans cette fermeture, l'acquittement
       n'arrive jamais (l'autre montre n'arrive pas a se connecter) et l'on
       croit a un echec alors que le pouvoir est passe. */
    tama_ble_close(peer);
    vTaskDelay(pdMS_TO_TICKS(120));

    tama_msg_t r;
    bool got = wait_reply(peer, TAMA_MSG_POWER_ACK, &r, 6000);
    if (!got) {
        ESP_LOGI(TAG, "pouvoir : pas d'acquittement, on redemande");
        send_msg(peer, &m);
        tama_ble_close(peer);
        vTaskDelay(pdMS_TO_TICKS(120));
        got = wait_reply(peer, TAMA_MSG_POWER_ACK, &r, 12000);
    }
    if (got) {
        ESP_LOGI(TAG, "pouvoir : l'autre montre a suivi");
    } else {
        ESP_LOGW(TAG, "pouvoir : l'autre montre n'a pas repondu");
    }
}

void AppTamagoshi::do_steal(uint32_t peer, uint32_t baby_id)
{
    tama_msg_t m;
    tama_msg_clear(&m, TAMA_MSG_STEAL, _st.device_id);
    m.seq = _seq++;
    m.baby_id = baby_id;
    m.baby_owner = _st.device_id;
    if (send_msg(peer, &m) != ESP_OK) {
        return;
    }
    tama_ble_close(peer);
    vTaskDelay(pdMS_TO_TICKS(120));
    tama_msg_t r;
    if (!wait_reply(peer, TAMA_MSG_STEAL_ACK, &r, 8000)) {
        return;
    }
    tama_baby_t b = {};
    b.id = r.baby_id;
    b.owner = _st.device_id;
    b.parent_a = r.pet_id;
    b.parent_b = r.partner_id;
    b.generation = r.generation;
    memcpy(b.genome, r.genome, TAMA_GENOME_LEN);
    snprintf(b.name, sizeof(b.name), "%s", r.name);
    b.present = 1;
    tama_baby_keep(&_st, &b);
    tama_store_save(&_st);
    post_toast("Bebe vole !");
    post_refresh();
}

void AppTamagoshi::handle_msg(const tama_msg_t *m, uint32_t peer)
{
    switch (m->type) {
    case TAMA_MSG_MARRY_REQ: {
        /* Demande deja traitee (elle revient parce que la reponse s'est
           perdue) : on renvoie la meme reponse sans redemander. */
        if (_cache[0].valid && _cache[0].peer == peer &&
            _cache[0].seq == m->seq && esp_timer_get_time() < _cache[0].until) {
            ESP_LOGI(TAG, "mariage : demande repetee, reponse renvoyee");
            send_msg(peer, &_cache[0].ack);
            return;
        }

        tama_msg_t ack;
        tama_msg_clear(&ack, TAMA_MSG_MARRY_ACK, _st.device_id);
        ack.seq = m->seq;
        snprintf(ack.name, sizeof(ack.name), "%s", _st.pet.name);

        if (tama_is_married_to(&_st, peer)) {
            /* Deja maries : on confirme au lieu de refuser. C'est ce qui
               remet les deux montres d'accord quand une reponse s'est perdue
               en route (l'une croit au mariage, l'autre non). */
            ack.accept = 1;
            send_msg(peer, &ack);
            ESP_LOGI(TAG, "mariage : deja maries avec %08X, confirmation",
                     (unsigned)peer);
            return;
        }
        if (!tama_can_marry(&_st)) {
            ack.accept = 0;
            send_msg(peer, &ack);
            return;
        }

        /* Personne n'est marie sans l'avoir accepte : c'est la montre qui
           recoit la demande qui decide, avec sa propre animation. */
        char txt[64];
        snprintf(txt, sizeof(txt), "%.16s veut t'epouser.\nTu acceptes ?", m->name);
        xSemaphoreTake(_confirm_sem, 0);
        post_overlay(OV_MARRY_REQ, txt, 0);

        const bool got = (xSemaphoreTake(_confirm_sem, pdMS_TO_TICKS(25000)) == pdTRUE);
        ack.accept = (got && _confirm_ok) ? 1 : 0;
        if (!ack.accept) {
            if (got) {
                /* Refus explicite : la carte reste, avec « Fermer », des deux
                   cotes. Un simple delai, lui, referme l'ecran. */
                post_overlay(OV_MARRY_NO, "Demande refusee.", 0);
            } else {
                post_overlay_hide();
            }
        } else {
            tama_marry(&_st, peer, m->name, nullptr, (uint32_t)time(nullptr));
            const int idx = tama_bond_find(&_st, peer);
            if (idx >= 0) {
                _st.bonds[idx].pet_id = m->pet_id;
            }
            tama_store_save(&_st);
            snprintf(txt, sizeof(txt), "%s et toi etes maries.", m->name);
            post_overlay(OV_MARRY_OK, txt, 0);
        }
        const esp_err_t se = send_msg(peer, &ack);
        ESP_LOGI(TAG, "mariage : reponse %s -> %s", ack.accept ? "oui" : "non",
                 esp_err_to_name(se));
        _cache[0].peer = peer;
        _cache[0].seq = m->seq;
        _cache[0].valid = true;
        _cache[0].until = esp_timer_get_time() + 90000000LL;   /* 90 s */
        _cache[0].ack = ack;
        break;
    }

    case TAMA_MSG_FIGHT_REQ: {
        /* Defi deja traite : on renvoie la meme reponse, sans recompter un
           combat (elle porte le meme nonce). */
        if (_cache[1].valid && _cache[1].peer == peer &&
            _cache[1].seq == m->seq && esp_timer_get_time() < _cache[1].until) {
            ESP_LOGI(TAG, "combat : defi repete, reponse renvoyee");
            send_msg(peer, &_cache[1].ack);
            return;
        }

        /* Le combat non plus n'est pas automatique : on demande d'abord. */
        char txt[64];
        snprintf(txt, sizeof(txt), "%.16s te defie !\nTu acceptes le combat ?", m->name);
        xSemaphoreTake(_confirm_sem, 0);
        post_overlay(OV_FIGHT_REQ, txt, 0);

        const bool got = (xSemaphoreTake(_confirm_sem, pdMS_TO_TICKS(25000)) == pdTRUE);
        if (!got || !_confirm_ok) {
            tama_msg_t no;
            fill_pet(&no, TAMA_MSG_FIGHT_ACK);
            no.seq = m->seq;
            no.accept = 0;
            const esp_err_t se = send_msg(peer, &no);
            ESP_LOGI(TAG, "combat : reponse non -> %s", esp_err_to_name(se));
            _cache[1].peer = peer;
            _cache[1].seq = m->seq;
            _cache[1].valid = true;
            _cache[1].until = esp_timer_get_time() + 90000000LL;
            _cache[1].ack = no;
            if (got) {
                post_overlay(OV_FIGHT_NO, "Defi refuse.", 0);
            } else {
                post_overlay_hide();
            }
            break;
        }

        tama_msg_t ack;
        fill_pet(&ack, TAMA_MSG_FIGHT_ACK);
        ack.seq = m->seq;
        ack.nonce = esp_random();
        ack.accept = 1;
        {
            const tama_baby_t *b = tama_baby_last(&_st);
            ack.baby_id = (b != nullptr && b->owner == _st.device_id) ? b->id : 0;
        }
        ack.baby_owner = ack.baby_id ? _st.device_id : 0;
        const esp_err_t se = send_msg(peer, &ack);
        ESP_LOGI(TAG, "combat : reponse oui -> %s", esp_err_to_name(se));
        _cache[1].peer = peer;
        _cache[1].seq = m->seq;
        _cache[1].valid = true;
        _cache[1].until = esp_timer_get_time() + 90000000LL;
        _cache[1].ack = ack;
        handle_fight_result(peer, m, m->nonce, ack.nonce, peer, _st.device_id);
        break;
    }

    case TAMA_MSG_DIVORCE: {
        /* L'autre montre efface la memoire du couple : on repond d'abord, puis
           on fait pareil, et on montre notre propre animation de divorce. */
        tama_msg_t ack;
        tama_msg_clear(&ack, TAMA_MSG_DIVORCE_ACK, _st.device_id);
        ack.seq = m->seq;
        ack.accept = 1;
        send_msg(peer, &ack);

        tama_store_reset(&_st);
        _selected = 0;
        _peer_count = 0;
        ESP_LOGI(TAG, "divorce demande par l'autre montre : memoire effacee");
        post_overlay(OV_DIVORCE,
                     "Ton partenaire a demande\nle divorce. Memoire effacee.", 0);
        break;
    }

    case TAMA_MSG_BABY_REQ: {
        tama_msg_t ack;
        fill_pet(&ack, TAMA_MSG_BABY_ACK);
        ack.seq = m->seq;

        /* Le nonce de reponse est tire de la demande, pas du hasard : une
           demande renvoyee (reponse perdue) redonne ainsi le MEME bebe, et on
           peut repondre « oui » a nouveau au lieu de refuser. L'ordre des
           quatre elements est celui du demandeur (son nonce, le notre, son
           identifiant, le notre), donc les deux montres tirent le meme. */
        ack.nonce = m->nonce ^ _st.device_id;
        if (ack.nonce == 0) {
            ack.nonce = 1;
        }

        tama_pet_t other;
        peer_pet_from(m, &other);
        const uint32_t seed =
            tama_fight_seed(m->nonce, ack.nonce, peer, _st.device_id);
        tama_baby_t b;
        tama_baby_make_sym(&b, &_st.pet, &other, seed, peer);

        if (tama_is_pregnant(&_st)) {
            if (_st.preg.baby.id == b.id) {
                ack.accept = 1;
                ack.baby_id = _st.preg.baby.id;
                ack.baby_owner = _st.preg.baby.owner;
                ack.pet_id = _st.preg.baby.parent_a;
                ack.partner_id = _st.preg.baby.parent_b;
                ack.generation = _st.preg.baby.generation;
                memcpy(ack.genome, _st.preg.baby.genome, TAMA_GENOME_LEN);
                snprintf(ack.name, sizeof(ack.name), "%s", _st.preg.baby.name);
                send_msg(peer, &ack);
                ESP_LOGI(TAG, "bebe : demande repetee, grossesse deja en cours "
                              "(%s), confirmation", _st.preg.baby.name);
                return;
            }
            ack.accept = 0;
            send_msg(peer, &ack);
            ESP_LOGW(TAG, "bebe refuse : une grossesse est deja en cours (%s)",
                     _st.preg.baby.name);
            return;
        }
        if (!tama_is_married_to(&_st, peer)) {
            ack.accept = 0;
            send_msg(peer, &ack);
            ESP_LOGW(TAG, "bebe refuse : pas marie avec %08X", (unsigned)peer);
            return;
        }
        if (tama_baby_full(&_st)) {
            ack.accept = 0;
            send_msg(peer, &ack);
            ESP_LOGW(TAG, "bebe refuse : la maison est pleine (%u)",
                     (unsigned)_st.baby_count);
            return;
        }

        /* ATTENTION A L'ORDRE : on ecrit l'etat, on previent l'interface, et
           seulement ensuite on repond. En repondant d'abord (send_msg peut
           reprendre jusqu'a trois fois), l'autre montre affichait son compte a
           rebours avant que celui-ci ne soit arme ici : la montre qui recoit
           semblait n'avoir rien. */
        if (!tama_expect_baby(&_st, &b, (uint32_t)time(nullptr))) {
            ack.accept = 0;
            send_msg(peer, &ack);
            ESP_LOGE(TAG, "bebe : grossesse impossible cote receveur");
            return;
        }
        ack.accept = 1;
        ack.baby_id = b.id;
        ack.baby_owner = peer;
        ack.pet_id = b.parent_a;
        ack.partner_id = b.parent_b;
        ack.generation = b.generation;
        memcpy(ack.genome, b.genome, TAMA_GENOME_LEN);
        snprintf(ack.name, sizeof(ack.name), "%s", b.name);

        tama_store_save(&_st);
        post_toast("Un bebe arrive dans 1 h");
        post_refresh();

        send_msg(peer, &ack);
        ESP_LOGI(TAG, "grossesse ouverte avec %08X : %s (garde %08X) dans %d s",
                 (unsigned)peer, b.name, (unsigned)b.owner, TAMA_GESTATION_S);
        break;
    }

    case TAMA_MSG_POWER: {
        /* L'autre montre a declenche un pouvoir : on rejoue le meme, a la
           meme heure. Le resultat est identique des deux cotes parce qu'il ne
           depend que de la collection et de cette heure-la. */
        tama_msg_t ack;
        fill_pet(&ack, TAMA_MSG_POWER_ACK);
        ack.nonce = m->nonce;
        ack.baby_id = m->baby_id;

        if (m->nonce <= _st.power_seq && m->baby_id == _st.power_last) {
            /* Deja applique : on confirme, sans refrapper. */
            send_msg(peer, &ack);
            return;
        }
        tama_power_t r;
        const int bi = tama_baby_find(&_st, m->baby_id);
        /* Meme identifiant ne veut pas dire meme bebe : les deux montres en
           ont eu un chacune sous le meme numero. Le genome tranche. */
        const bool same_baby =
            (bi >= 0) &&
            (memcmp(_st.babies[bi].genome, m->genome, TAMA_GENOME_LEN) == 0);
        const int rc = same_baby
                           ? tama_power_fire(&_st, m->baby_id,
                                             (uint32_t)time(nullptr), &r)
                           : 0;
        if (!same_baby || rc == 0) {
            /* Ce bebe n'est pas le notre (ou il ne peut plus rien faire) :
               on ne rejoue pas SON calcul sur NOS bebes. On montre l'action,
               avec sa carte et sa propre animation. Acquittement quand meme,
               sinon l'emetteur croirait s'etre trompe. */
            snprintf(_far_name, sizeof(_far_name), "%.12s",
                     (m->name[0] != '\0') ? m->name : peer_label(m->src));
            if (_far_name[0] == '\0') {
                snprintf(_far_name, sizeof(_far_name), "%.12s", "l'autre montre");
            }
            UiEvt ev = {};
            ev.kind = UI_POWER_FAR;
            ev.a = (uint32_t)(m->flags & 0xFF);
            ev.b = (int32_t)m->nonce;
            xQueueSend(_ui_q, &ev, 0);
            send_msg(peer, &ack);
            ESP_LOGI(TAG,
                     "pouvoir de l'autre montre : %s chez %s (nonce %u, "
                     "bebe %08X %s), affiche sans y toucher",
                     tama_perso_name((int)(m->flags & 0xFF)), _far_name,
                     (unsigned)m->nonce, (unsigned)m->baby_id,
                     same_baby ? "a nous mais epuise" : "pas a nous");
            break;
        }
        if (rc != 0) {
            _st.power_seq = m->nonce;
            _st.power_last = m->baby_id;
            tama_store_save(&_st);
            UiEvt ev = {};
            ev.kind = UI_POWER;
            ev.a = m->baby_id;
            ev.b = (int32_t)r.kind;
            ev.c = (int32_t)((uint32_t)r.deaths | ((uint32_t)r.blocked << 8));
            xQueueSend(_ui_q, &ev, 0);
            ESP_LOGI(TAG, "pouvoir recu de %08X : %s, %u mort(s), %s",
                     (unsigned)peer, tama_perso_name(r.kind),
                     (unsigned)r.deaths, r.blocked ? "bloque" : "applique");
        }
        send_msg(peer, &ack);
        break;
    }

    case TAMA_MSG_STEAL: {
        const int bi = tama_baby_find(&_st, m->baby_id);
        if (bi >= 0 && _st.babies[bi].owner == _st.device_id) {
            tama_baby_set_custody(&_st, m->baby_owner, (uint32_t)time(nullptr));

            tama_msg_t ack;
            tama_msg_clear(&ack, TAMA_MSG_STEAL_ACK, _st.device_id);
            ack.baby_id = _st.babies[bi].id;
            ack.baby_owner = m->baby_owner;
            ack.pet_id = _st.babies[bi].parent_a;
            ack.partner_id = _st.babies[bi].parent_b;
            ack.generation = _st.babies[bi].generation;
            memcpy(ack.genome, _st.babies[bi].genome, TAMA_GENOME_LEN);
            snprintf(ack.name, sizeof(ack.name), "%s", _st.babies[bi].name);
            send_msg(peer, &ack);
            tama_store_save(&_st);
            post_toast("Ton bebe a ete vole...");
            post_refresh();
        }
        break;
    }

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* callbacks BLE                                                       */
/* ------------------------------------------------------------------ */
void AppTamagoshi::on_peer_cb(const tama_peer_t *p, void *ctx)
{
    AppTamagoshi *self = (AppTamagoshi *)ctx;
    if (self == nullptr || self->_ui_q == nullptr) {
        return;
    }
    UiEvt ev = {};
    ev.kind = UI_PEER;
    ev.a = p->id;
    ev.b = p->rssi;
    snprintf(ev.text, sizeof(ev.text), "%s", p->name);
    xQueueSend(self->_ui_q, &ev, 0);
}

void AppTamagoshi::on_msg_cb(const tama_msg_t *m, uint32_t peer_id, void *ctx)
{
    AppTamagoshi *self = (AppTamagoshi *)ctx;
    if (self == nullptr || self->_msg_q == nullptr) {
        return;
    }
    ESP_LOGI(TAG, "recu %s de %08X", tama_msg_name(m->type), (unsigned)peer_id);
    MsgItem mi = {};
    mi.m = *m;
    mi.peer = peer_id;
    xQueueSend(self->_msg_q, &mi, 0);
}


