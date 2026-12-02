#!/usr/bin/env python3
"""
Icone de lanceur du Tamagoshi (150x150, ARGB8888) pour esp-brookesia.

    python components/tamagoshi/tools/tama_icon.py

Ecrit components/tamagoshi/icons/app_icon_tamagoshi.c et .h.
"""
import os
import sys

from PIL import Image, ImageDraw

SIZE = 150
SS = 4
N = SIZE * SS
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "icons")


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle([0, 0, size - 1, size - 1], radius=radius, fill=255)
    return m


def build():
    img = Image.new("RGBA", (N, N), (0, 0, 0, 0))

    # tuile : degrade vertical corail -> magenta profond
    top = (0xFF, 0x8A, 0x5C)
    bot = (0xB0, 0x18, 0x5B)
    tile = Image.new("RGB", (N, N))
    d = ImageDraw.Draw(tile)
    for y in range(N):
        d.line([(0, y), (N, y)], fill=mix(top, bot, y / (N - 1)))

    mask = rounded_mask(N, 34 * SS)
    img.paste(tile, (0, 0), mask)

    # liseré clair en haut
    rim = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    dr = ImageDraw.Draw(rim)
    dr.rounded_rectangle([3 * SS, 3 * SS, N - 3 * SS, N - 3 * SS],
                         radius=31 * SS, outline=(255, 220, 230, 150),
                         width=2 * SS)
    img = Image.alpha_composite(img, rim)

    # glyphe : petite creature (corps, oreilles, yeux, sourire)
    g = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    dg = ImageDraw.Draw(g)
    white = (255, 246, 250, 255)
    shadow = (120, 20, 60, 255)

    cx, cy = N // 2, int(N * 0.56)
    body_r = int(N * 0.215)
    # oreilles
    dg.polygon([(cx - body_r, cy - body_r // 2),
                (cx - body_r // 2, cy - body_r - 16 * SS),
                (cx - 8 * SS, cy - body_r // 2)], fill=white)
    dg.polygon([(cx + body_r, cy - body_r // 2),
                (cx + body_r // 2, cy - body_r - 16 * SS),
                (cx + 8 * SS, cy - body_r // 2)], fill=white)
    # corps
    dg.ellipse([cx - body_r, cy - body_r, cx + body_r, cy + body_r],
               fill=white)
    # yeux
    er = 9 * SS
    for sx in (-1, 1):
        ex = cx + sx * 26 * SS
        dg.ellipse([ex - er, cy - er - 6 * SS, ex + er, cy + er - 6 * SS],
                   fill=shadow)
        dg.ellipse([ex - er // 3, cy - er - 6 * SS, ex + er // 3, cy - 6 * SS],
                   fill=(255, 255, 255, 255))
    # sourire
    dg.arc([cx - 26 * SS, cy + 4 * SS, cx + 26 * SS, cy + 40 * SS],
           20, 160, fill=shadow, width=5 * SS)

    img = Image.alpha_composite(img, g)
    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    return img


def to_argb_words(img):
    px = img.load()
    w, h = img.size
    words = []
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            words.append((a << 24) | (r << 16) | (g << 8) | b)
    return words


def load_icon(path):
    """Charge une image fournie par l'utilisateur et la cadre en 150x150."""
    img = Image.open(path).convert("RGBA")
    img.thumbnail((SIZE, SIZE), Image.LANCZOS)
    canvas = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((SIZE - img.width) // 2,
                                 (SIZE - img.height) // 2))
    return canvas


def main():
    source = sys.argv[1] if len(sys.argv) > 1 else None
    if source:
        if not os.path.isfile(source):
            print("image introuvable :", source)
            return 2
        img = load_icon(source)
        origin = os.path.basename(source)
        print("icone :", source, "->", f"{SIZE}x{SIZE}")
    else:
        img = build()
        origin = "dessin par defaut"
    os.makedirs(OUT, exist_ok=True)
    words = to_argb_words(img)
    lines = []
    for i in range(0, len(words), 8):
        lines.append("    " + ", ".join("0x%08X" % v for v in words[i:i + 8]) + ",")
    body = "\n".join(lines)

    src = f"""/*
 * Icone du Tamagoshi : {origin}
 * 150x150 ARGB8888 -- genere par tools/tama_icon.py
 */
#include "tama_icons.h"

static const uint32_t app_icon_tamagoshi_map[{len(words)}] = {{
{body}
}};

const lv_image_dsc_t app_icon_tamagoshi = {{
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_ARGB8888,
    .header.flags = 0,
    .header.w = {SIZE},
    .header.h = {SIZE},
    .header.stride = {SIZE * 4},
    .header.reserved_2 = 0,
    .data_size = (uint32_t)sizeof(app_icon_tamagoshi_map),
    .data = (const uint8_t *)app_icon_tamagoshi_map,
    .reserved = NULL,
    .reserved_2 = NULL,
}};
"""
    cpath = os.path.join(OUT, "app_icon_tamagoshi.c")
    with open(cpath, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)

    hpath = os.path.join(OUT, "tama_icons.h")
    with open(hpath, "w", encoding="utf-8", newline="\n") as f:
        f.write("""/*
 * Icone du lanceur Tamagoshi.
 */
#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const lv_image_dsc_t app_icon_tamagoshi;

#ifdef __cplusplus
}
#endif
""")
    img.save(os.path.join(OUT, "app_icon_tamagoshi.png"))
    print("ecrit", os.path.relpath(cpath, ROOT), f"({SIZE}x{SIZE})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
