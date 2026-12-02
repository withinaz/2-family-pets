"""Apercu hors carte du decor et des combattants de l'app Fight.

Reproduit la geometrie de main/app_fight.cpp (echelle d'art 3, origines 46/166,
ART_OY 72) pour dessiner le decor et les poses dans un PNG, sans flasher.

    python tools/preview_fight.py            -> tools/fight_preview.png
"""
import math
import os

from PIL import Image, ImageDraw

CW, CH = 410, 396
CANVAS_Y = 56
ART_AS = 3
ART_OX = (46, 166)
ART_OY = 72
ART_W, ART_H = 66, 88

OUT = (0x0E, 0x0A, 0x18)
SKIN = ((0xFF, 0xC7, 0x9A), (0xC9, 0x8A, 0x55))
HAIR = ((0x24, 0x1A, 0x2A), (0xF2, 0xD2, 0x4A))
BAND = ((0xF2, 0xC3, 0x3C), (0x46, 0xE0, 0xD0))
GI = ((0xE0, 0x36, 0x2E), (0x2C, 0x7B, 0xE8))
GI_D = ((0x8E, 0x12, 0x18), (0x14, 0x40, 0x8A))
PANT = ((0x2C, 0x2A, 0x6E), (0xD8, 0xDC, 0xEA))
BELT = ((0xF2, 0xC3, 0x3C), (0x46, 0xE0, 0xD0))

img = Image.new("RGB", (CW, CH), (0, 0, 0))
d = ImageDraw.Draw(img)


def px(x, y, c):
    if 0 <= x < CW and 0 <= y < CH:
        d.point((x, y), fill=c)


def fp(side, ax, ay, c):
    cx = ART_OX[side] + ax * ART_AS if side == 0 else ART_OX[1] + (ART_W - 1 - ax) * ART_AS
    cy = ART_OY + ay * ART_AS
    d.rectangle([cx, cy, cx + ART_AS - 1, cy + ART_AS - 1], fill=c)


def frect(side, x0, y0, x1, y1, c):
    if x1 < x0:
        x0, x1 = x1, x0
    if y1 < y0:
        y0, y1 = y1, y0
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            fp(side, x, y, c)


def fcirc(side, cx, cy, r, c):
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r:
                fp(side, cx + dx, cy + dy, c)


def fline(side, x0, y0, x1, y1, t, c):
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    h = t // 2
    for i in range(n + 1):
        x = round(x0 + (x1 - x0) * i / n)
        y = round(y0 + (y1 - y0) * i / n)
        for j in range(-h, h + 1):
            for k in range(-h, h + 1):
                fp(side, x + k, y + j, c)


def limb(side, x0, y0, x1, y1, fill, out, bend=0, t=6):
    mx, my = (x0 + x1) // 2, (y0 + y1) // 2
    if bend:
        dx, dy = x1 - x0, y1 - y0
        ln = max(math.hypot(dx, dy), 1.0)
        mx += int(-dy * bend / ln)
        my += int(dx * bend / ln)
    fline(side, x0, y0, mx, my, t, out)
    fline(side, x0, y0, mx, my, max(2, t - 2), fill)
    fline(side, mx, my, x1, y1, t, out)
    fline(side, mx, my, x1, y1, max(2, t - 2), fill)


def arm(side, sx, sy, hx, hy, sleeve, skin, out, bend):
    ex, ey = (sx + hx) // 2, (sy + hy) // 2
    dx, dy = hx - sx, hy - sy
    ln = max(math.hypot(dx, dy), 1.0)
    ex += int(-dy * bend / ln)
    ey += int(dx * bend / ln)
    fline(side, sx, sy, ex, ey, 6, out)
    fline(side, sx, sy, ex, ey, 4, sleeve)
    fline(side, ex, ey, hx, hy, 5, out)
    fline(side, ex, ey, hx, hy, 3, skin)
    fcirc(side, hx, hy, 3, out)
    fcirc(side, hx, hy, 2, skin)


def box(side, x0, y0, x1, y1, fill, out):
    frect(side, x0 - 1, y0 - 1, x1 + 1, y1 + 1, out)
    frect(side, x0, y0, x1, y1, fill)


def fighter(side, pose):
    lean = pose.get("lean", 0)
    hx = 33 + lean
    hy = 20 + pose.get("head_dy", 0)
    fnx, fny = pose["fn"]
    ffx, ffy = pose["ff"]
    fkx, fky = pose["fk"]
    skin, hair, band = SKIN[side], HAIR[side], BAND[side]
    gi, pant, belt = GI[side], PANT[side], BELT[side]

    # jambes
    limb(side, 30 + lean, 51, 27, 69, pant, OUT, -2, 7)
    limb(side, 27, 69, 24, 85, pant, OUT, 0, 6)
    kx, ky = (fkx + 36 + lean) // 2, (fky + 56) // 2
    fline(side, 36 + lean, 51, kx, ky, 7, OUT)
    fline(side, 36 + lean, 51, kx, ky, 5, pant)
    fline(side, kx, ky, fkx, fky, 6, OUT)
    fline(side, kx, ky, fkx, fky, 4, pant)

    # torse : trapeze (epaules larges, taille fine)
    for i in range(18):
        y = 30 + i
        hw = 8 - i // 4
        frect(side, 33 + lean - hw, y, 33 + lean + hw, y, gi)
    frect(side, 25 + lean - 1, 29, 41 + lean + 1, 30, OUT)
    frect(side, 24 + lean, 31, 24 + lean, 46, OUT)
    frect(side, 42 + lean, 31, 42 + lean, 46, OUT)
    box(side, 28 + lean, 46, 38 + lean, 51, belt, OUT)
    frect(side, 31 + lean, 30, 35 + lean, 33, skin)      # col en V

    # tete : cheveux puis visage
    fcirc(side, hx, hy, 8, OUT)
    fcirc(side, hx, hy, 7, hair)
    fcirc(side, hx + 1, hy + 3, 5, skin)
    frect(side, hx - 7, hy - 1, hx + 8, hy + 1, band)
    frect(side, hx + 2, hy + 3, hx + 3, hy + 3, (0x1A, 0x10, 0x20))
    frect(side, hx + 6, hy + 3, hx + 7, hy + 3, (0x1A, 0x10, 0x20))
    frect(side, hx + 1, hy + 1, hx + 3, hy + 1, hair)
    fp(side, hx + 4, hy + 6, (0x8A, 0x4A, 0x3A))

    # bras
    arm(side, 25 + lean, 33, ffx, ffy, gi, skin, OUT, 4)
    arm(side, 41 + lean, 33, fnx, fny, gi, skin, OUT, -4)


def background():
    stops = [(0, (0x1C, 0x0A, 0x38)), (60, (0x51, 0x12, 0x64)), (110, (0x8E, 0x1F, 0x72)),
             (160, (0xD9, 0x44, 0x60)), (210, (0xFF, 0x8A, 0x3C)), (250, (0xFF, 0xC8, 0x5E))]
    for y in range(0, 250):
        i = 0
        while i < 4 and y > stops[i + 1][0]:
            i += 1
        y0, c0 = stops[i]
        y1, c1 = stops[i + 1]
        t = (y - y0) / max(y1 - y0, 1)
        c = tuple(int(c0[k] + (c1[k] - c0[k]) * t) for k in range(3))
        d.line([(0, y), (CW, y)], fill=c)

    # soleil
    for dy in range(-44, 45):
        y = 148 + dy
        if not 0 <= y < 250:
            continue
        if y > 152 and (y - 152) % 9 > 4:
            continue
        half = int(math.sqrt(max(0.0, 44 * 44 - dy * dy)))
        col = (0xFF, 0xE8, 0x73) if y < 150 else (0xFF, 0xB3, 0x3C)
        d.line([(295 - half, y), (295 + half, y)], fill=col)

    # immeubles
    seed = 0x1F35C7
    x = -12
    while x < CW:
        seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
        w = 16 + (seed >> 16) % 30
        seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
        h = 26 + (seed >> 16) % 74
        top = 250 - h
        d.rectangle([x, top, x + w, 249], fill=(0x2A, 0x12, 0x40))
        for wy in range(top + 6, 246, 9):
            for wx in range(x + 3, x + w - 3, 7):
                seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
                if (seed >> 20) % 100 < 42:
                    d.point((wx, wy), fill=(0xFF, 0xD8, 0x7A))
        seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
        x += w + 3 + (seed >> 16) % 8

    # sol
    for y in range(250, CH):
        t = (y - 250) / (CH - 250)
        c = tuple(int(a + (b - a) * t) for a, b in zip((0x1A, 0x0F, 0x2A), (0x2A, 0x10, 0x38)))
        d.line([(0, y), (CW, y)], fill=c)
    for y in range(246, 256):
        d.line([(0, y), (CW, y)], fill=(0xFF, 0x6A, 0x3C))

    line = (0x6A, 0x1C, 0x50)
    for k in range(-9, 10):
        d.line([(205 + k * 3, 252), (205 + k * 46, CH - 1)], fill=line)
    for i in range(1, 10):
        y = 250 + i * i * 2
        if y < CH:
            d.line([(0, y), (CW, y)], fill=line)

    # foule
    seed = 0x51A3
    for x in range(2, CW, 15):
        seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
        cx = x + (seed >> 18) % 5
        seed = (seed * 1664525 + 1013904223) & 0xFFFFFFFF
        cy = 378 + (seed >> 18) % 12
        d.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], fill=(0x0E, 0x07, 0x18))
        d.arc([cx - 6, cy - 6, cx + 6, cy + 6], 180, 360, fill=(0x3A, 0x10, 0x30))

    # ombres
    for s, fx in enumerate((ART_OX[0] + 44 * ART_AS, ART_OX[1] + 21 * ART_AS)):
        d.ellipse([fx - 36, 322, fx + 36, 336], fill=(0x12, 0x0A, 0x1E))


GUARD = {"lean": 1, "head_dy": 0, "fn": (46, 26), "ff": (39, 29), "fk": (42, 85)}


def scene(name, p0, p1, dot=None):
    global img, d
    img = Image.new("RGB", (CW, CH), (0, 0, 0))
    d = ImageDraw.Draw(img)
    background()
    fighter(0, p0)
    fighter(1, p1)
    if dot:
        x, y = dot
        d.ellipse([x - 9, y - 9, x + 9, y + 9], fill=(0xFF, 0x3C, 0x8C))
        d.ellipse([x - 6, y - 6, x + 6, y + 6], fill=(0xFF, 0xFF, 0xFF))
    img.save(os.path.join("tools", name))
    print("ecrit tools/" + name)


if __name__ == "__main__":
    hurts = {"lean": -5, "head_dy": 3, "fn": (33, 20), "ff": (27, 22), "fk": (40, 85)}

    scene("fight_preview.png", GUARD, GUARD)

    jab = dict(GUARD)
    jab.update({"lean": 6, "fn": (72, 22)})
    scene("fight_preview2.png", jab, hurts, dot=(262, 138))

    kick = dict(GUARD)
    kick.update({"lean": -5, "fk": (72, 42)})
    scene("fight_preview3.png", kick, hurts, dot=(262, 198))

    win = dict(GUARD)
    win.update({"fn": (48, 4), "ff": (20, 6)})
    lose = dict(GUARD)
    lose.update({"lean": -5, "head_dy": 5, "fn": (33, 56), "ff": (30, 58)})
    scene("fight_preview4.png", lose, win)
