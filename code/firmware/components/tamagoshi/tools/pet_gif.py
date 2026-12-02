#!/usr/bin/env python3
"""
Prepare les animations du Tamagoshi pour le plugin.

    python components/tamagoshi/tools/pet_gif.py --demo
    python components/tamagoshi/tools/pet_gif.py mon-pet.gif
    python components/tamagoshi/tools/pet_gif.py --as divorce --demo
    python components/tamagoshi/tools/pet_gif.py --as divorce mon-divorce.gif
    python components/tamagoshi/tools/pet_gif.py --as marry --demo
    python components/tamagoshi/tools/pet_gif.py --as fight mon-combat.gif

Sans argument d'entree, fabrique un GIF de demonstration. Avec un GIF, le
redimensionne (190x190 au plus, fond du theme), impose 60 ms par image et
ecrit le tableau C correspondant :

    --as pet       pet.gif      -> pet_asset.c       (pet_frames)
    --as divorce   divorce.gif  -> divorce_asset.c   (divorce_frames)
    --as marry     marry.gif    -> marry_asset.c     (marry_frames)
    --as fight     fight.gif    -> fight_asset.c     (fight_frames)

Le firmware n'embarque que ces tableaux : remplacer le GIF puis relancer la
commande suffit, aucun code C a toucher.
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageDraw

SIZE = 190
BG = (0x12, 0x0A, 0x1E)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Maximum d'images gardees : au-dela, le GIF est tronque (et on le dit).
# Chaque image de 190x190 coute 72 200 octets de flash : le plafond des
# animations d'action est plus bas pour que les quatre tiennent dans la
# partition de l'application (14 Mo, voir partitions.csv).
MAX_FRAMES = 32

KINDS = {
    "pet": {
        "gif": os.path.join(ROOT, "pet.gif"),
        "c": os.path.join(ROOT, "pet_asset.c"),
        "header": "pet_asset.h",
        "symbol": "pet",
        "titre": "Compagnon anime",
        "max": 32,
    },
    "divorce": {
        "gif": os.path.join(ROOT, "divorce.gif"),
        "c": os.path.join(ROOT, "divorce_asset.c"),
        "header": "divorce_asset.h",
        "symbol": "divorce",
        "titre": "Divorce anime",
        "max": 24,
    },
    "marry": {
        "gif": os.path.join(ROOT, "marry.gif"),
        "c": os.path.join(ROOT, "marry_asset.c"),
        "header": "marry_asset.h",
        "symbol": "marry",
        "titre": "Mariage anime",
        "max": 24,
    },
    "fight": {
        "gif": os.path.join(ROOT, "fight.gif"),
        "c": os.path.join(ROOT, "fight_asset.c"),
        "header": "fight_asset.h",
        "symbol": "fight",
        "titre": "Combat anime",
        "max": 24,
    },
}


def contain(img, size):
    img = img.convert("RGBA")
    img.thumbnail((size, size), Image.LANCZOS)
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((size - img.width) // 2,
                                 (size - img.height) // 2))
    return canvas


def flatten(frame):
    bg = Image.new("RGBA", frame.size, BG + (255,))
    return Image.alpha_composite(bg, frame).convert("RGB")


# ------------------------------------------------------------------ demos
def demo_pet(path, size):
    ss = 4
    n = size * ss
    frames = []
    for i in range(16):
        img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        t = i / 16.0
        bounce = abs(math.sin(t * math.pi * 2.0))
        dy = int(-10 * ss * bounce)
        squash = 1.0 - 0.06 * (1.0 - bounce)

        cx, cy = n // 2, int(n * 0.58) + dy
        rx = int(n * 0.26)
        ry = int(n * 0.23 * squash)

        # ombre
        d.ellipse([cx - rx, int(n * 0.78), cx + rx, int(n * 0.86)],
                  fill=(0, 0, 0, 70))

        # oreilles
        ear = int(n * 0.10)
        d.polygon([(cx - rx + ear // 2, cy - ry // 2),
                   (cx - rx + ear, cy - ry - ear),
                   (cx - rx + 2 * ear, cy - ry // 2)],
                  fill=(0xFF, 0xC4, 0xD6, 255))
        d.polygon([(cx + rx - ear // 2, cy - ry // 2),
                   (cx + rx - ear, cy - ry - ear),
                   (cx + rx - 2 * ear, cy - ry // 2)],
                  fill=(0xFF, 0xC4, 0xD6, 255))

        # corps
        d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry],
                  fill=(0xFF, 0x8F, 0xB8, 255))
        d.ellipse([cx - rx + 6 * ss, cy - ry + 6 * ss,
                   cx + rx - 6 * ss, cy + ry - 6 * ss],
                  fill=(0xFF, 0xA9, 0xC9, 255))

        # yeux (cligne aux images 6 et 7)
        blink = i in (6, 7)
        er = int(n * 0.032)
        for sx in (-1, 1):
            ex = cx + sx * int(n * 0.10)
            ey = cy - int(n * 0.04)
            if blink:
                d.line([ex - er, ey, ex + er, ey],
                       fill=(0x5A, 0x14, 0x33, 255), width=4 * ss)
            else:
                d.ellipse([ex - er, ey - er, ex + er, ey + er],
                          fill=(0x5A, 0x14, 0x33, 255))
                d.ellipse([ex - er // 3, ey - er, ex + er // 3, ey - er // 3],
                          fill=(255, 255, 255, 255))

        # joues
        for sx in (-1, 1):
            bx = cx + sx * int(n * 0.17)
            by = cy + int(n * 0.06)
            d.ellipse([bx - 12 * ss, by - 7 * ss, bx + 12 * ss, by + 7 * ss],
                      fill=(0xFF, 0x6F, 0x9E, 120))

        # bouche
        d.arc([cx - int(n * 0.07), cy + int(n * 0.02),
               cx + int(n * 0.07), cy + int(n * 0.14)],
              15, 165, fill=(0x5A, 0x14, 0x33, 255), width=4 * ss)

        img = img.resize((size, size), Image.LANCZOS)
        frames.append(flatten(img))

    frames[0].save(path, save_all=True, append_images=frames[1:],
                   duration=60, loop=0, optimize=True, disposal=2)
    return path


def _heart(d, cx, cy, r, color, split=0.0, gap=0):
    """Un coeur fait de deux disques et d'un triangle ; split 0..1 l'ecarte."""
    off = int(r * split)
    for sx in (-1, 1):
        hx = cx + sx * (r // 2 + off)
        d.ellipse([hx - r // 2, cy - r // 2, hx + r // 2, cy + r // 2], fill=color)
    d.polygon([(cx - r + off, cy + gap),
               (cx + r - off, cy + gap),
               (cx + off, cy + int(r * 1.35) + gap)], fill=color)


def demo_divorce(path, size):
    """Deux compagnons qui s'eloignent et un coeur qui se brise."""
    ss = 4
    n = size * ss
    frames = []
    for i in range(20):
        img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        # 0..1 : la separation se fait sur les 3/4 de l'animation
        t = min(1.0, i / 15.0)
        ease = t * t * (3.0 - 2.0 * t)

        # le coeur se fend a partir du milieu et tombe
        crack = max(0.0, (i - 6) / 14.0)
        if crack <= 0.0:
            _heart(d, n // 2, int(n * 0.25), int(n * 0.13),
                   (0xFF, 0x4F, 0x7A, 255))
        else:
            fall = int(ease * n * 0.16)
            gap = int(crack * n * 0.10)
            _heart(d, n // 2, int(n * 0.25) + fall, int(n * 0.13),
                   (0xD8, 0x3A, 0x63, 255), split=crack * 0.55, gap=gap * -1)

        # les deux compagnons : rose a gauche, cyan a droite
        r = int(n * 0.17)
        base_y = int(n * 0.66)
        dx = int(ease * n * 0.22)
        for sx, col in ((-1, (0xFF, 0x8F, 0xB8, 255)),
                        (1, (0x39, 0xE0, 0xC8, 255))):
            cx = n // 2 + sx * (int(n * 0.17) + dx)
            cy = base_y + int(math.sin(t * math.pi) * n * 0.01)
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)
            # yeux fermes (tristesse) a partir de la separation
            ey = cy - int(r * 0.15)
            er = int(r * 0.16)
            for ex in (-1, 1):
                x = cx + ex * int(r * 0.35)
                if t > 0.25:
                    d.line([x - er, ey, x + er, ey],
                           fill=(0x5A, 0x14, 0x33, 255), width=3 * ss)
                else:
                    d.ellipse([x - er, ey - er, x + er, ey + er],
                              fill=(0x5A, 0x14, 0x33, 255))
            # bouche tombante
            d.arc([cx - int(r * 0.35), cy + int(r * 0.25),
                   cx + int(r * 0.35), cy + int(r * 0.75)],
                  195, 345, fill=(0x5A, 0x14, 0x33, 255), width=3 * ss)

        img = img.resize((size, size), Image.LANCZOS)
        frames.append(flatten(img))

    frames[0].save(path, save_all=True, append_images=frames[1:],
                   duration=60, loop=0, optimize=True, disposal=2)
    return path


def _face(d, cx, cy, r, col, mood, ss):
    """Un compagnon rond. mood : open, closed, happy, angry."""
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)
    dark = (0x5A, 0x14, 0x33, 255)
    eye = int(r * 0.17)
    ey = cy - int(r * 0.12)
    for sx in (-1, 1):
        x = cx + sx * int(r * 0.36)
        if mood == "closed":
            d.line([x - eye, ey, x + eye, ey], fill=dark, width=3 * ss)
        else:
            d.ellipse([x - eye, ey - eye, x + eye, ey + eye], fill=dark)
            d.ellipse([x - eye // 3, ey - eye, x + eye // 3, ey - eye // 3],
                      fill=(255, 255, 255, 255))
        if mood == "angry":
            top = ey - int(r * 0.52)
            d.line([x - sx * eye, top + int(r * 0.12), x + sx * eye, top - int(r * 0.06)],
                   fill=dark, width=3 * ss)
    if mood == "happy":
        d.arc([cx - int(r * 0.32), cy + int(r * 0.06),
               cx + int(r * 0.32), cy + int(r * 0.58)],
              15, 165, fill=dark, width=3 * ss)
    elif mood == "angry":
        d.arc([cx - int(r * 0.28), cy + int(r * 0.30),
               cx + int(r * 0.28), cy + int(r * 0.80)],
              195, 345, fill=dark, width=3 * ss)
    else:
        d.line([cx - int(r * 0.16), cy + int(r * 0.36),
                cx + int(r * 0.16), cy + int(r * 0.36)],
               fill=dark, width=3 * ss)


def demo_marry(path, size):
    """Deux compagnons qui se rejoignent, un coeur qui bat."""
    ss = 4
    n = size * ss
    frames = []
    for i in range(16):
        img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        t = min(1.0, i / 10.0)
        ease = t * t * (3.0 - 2.0 * t)

        gap = int(n * (0.30 - 0.15 * ease))
        r = int(n * 0.15)
        bob = int(math.sin(i / 16.0 * math.pi * 2.0) * n * 0.012)
        _face(d, n // 2 - gap, int(n * 0.62) + bob, r,
              (0xFF, 0x8F, 0xB8, 255), "happy", ss)
        _face(d, n // 2 + gap, int(n * 0.62) + bob, r,
              (0x39, 0xE0, 0xC8, 255), "happy", ss)

        # le coeur apparait, gonfle et bat
        beat = 0.62 + 0.38 * math.sin(i / 16.0 * math.pi * 4.0) ** 2
        hr = int(n * 0.095 * (0.35 + 0.65 * ease) * beat)
        if i >= 3 and hr > 2:
            _heart(d, n // 2, int(n * 0.25) - int(ease * n * 0.02), hr,
                   (0xFF, 0x4F, 0x7A, 255))

        # etincelles autour du coeur sur la fin
        if i >= 8:
            for k in range(6):
                a = (k / 6.0) * math.pi * 2 + i * 0.18
                rad = int(n * (0.28 + 0.012 * (i - 8)))
                sx = n // 2 + int(math.cos(a) * rad)
                sy = int(n * 0.26) + int(math.sin(a) * rad * 0.65)
                s = max(1, int(n * 0.009))
                d.ellipse([sx - s, sy - s, sx + s, sy + s],
                          fill=(0xFF, 0xE1, 0x8A, 255))

        img = img.resize((size, size), Image.LANCZOS)
        frames.append(flatten(img))

    frames[0].save(path, save_all=True, append_images=frames[1:],
                   duration=60, loop=0, optimize=True, disposal=2)
    return path


def demo_fight(path, size):
    """Face a face, la charge, l'impact, puis le recul."""
    ss = 4
    n = size * ss
    frames = []
    for i in range(16):
        img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        r = int(n * 0.15)
        base_y = int(n * 0.60)

        if i <= 4:                       # face a face, on se toise
            gap = n * 0.20
        elif i <= 8:                     # la charge
            gap = n * (0.20 - 0.19 * ((i - 4) / 4.0))
        else:                            # le recul
            gap = n * (0.01 + 0.26 * ((i - 8) / 8.0))

        shake = int(n * 0.010 * math.sin(i * 2.3)) if 2 <= i <= 8 else 0
        _face(d, n // 2 - int(gap) + shake, base_y, r,
              (0xFF, 0x8F, 0xB8, 255), "angry", ss)
        _face(d, n // 2 + int(gap) - shake, base_y, r,
              (0x39, 0xE0, 0xC8, 255), "angry", ss)

        # l'impact : rayons + etoile blanche, du plus fort (image 7) au calme
        if 5 <= i <= 12:
            k = max(0.0, 1.0 - abs(i - 7) / 5.0)
            for a_i in range(8):
                a = a_i * math.pi / 4.0 + i * 0.10
                ln = int(n * 0.15 * k)
                d.line([n // 2, base_y,
                        n // 2 + int(math.cos(a) * ln),
                        base_y + int(math.sin(a) * ln)],
                       fill=(0xFF, 0xE1, 0x8A, 255), width=3 * ss)
            sr = int(n * 0.055 * k)
            if sr > 1:
                d.polygon([(n // 2, base_y - sr * 2), (n // 2 + sr, base_y - sr),
                           (n // 2 + sr * 2, base_y), (n // 2 + sr, base_y + sr),
                           (n // 2, base_y + sr * 2), (n // 2 - sr, base_y + sr),
                           (n // 2 - sr * 2, base_y), (n // 2 - sr, base_y - sr)],
                          fill=(0xFF, 0xFF, 0xFF, 255))

        # poussiere soulevee
        if i >= 8:
            for k in range(5):
                a = (k / 5.0) * math.pi * 2
                rad = int(n * (0.10 + 0.030 * (i - 8)))
                px = n // 2 + int(math.cos(a) * rad)
                py = base_y + int(r * 0.85) + int(math.sin(a) * rad * 0.30)
                s = max(1, int(n * 0.007))
                d.ellipse([px - s, py - s, px + s, py + s],
                          fill=(0x9A, 0x8F, 0xB0, 200))

        img = img.resize((size, size), Image.LANCZOS)
        frames.append(flatten(img))

    frames[0].save(path, save_all=True, append_images=frames[1:],
                   duration=60, loop=0, optimize=True, disposal=2)
    return path


_DEMOS = {
    "pet": demo_pet,
    "divorce": demo_divorce,
    "marry": demo_marry,
    "fight": demo_fight,
}


def demo(kind, path, size):
    return _DEMOS[kind](path, size)


# ------------------------------------------------------------------ outils
def normalise(src, dst, size):
    im = Image.open(src)
    frames = []
    for i in range(im.n_frames):
        im.seek(i)
        frames.append(flatten(contain(im, size)))
    if not frames:
        raise SystemExit("GIF vide")
    frames[0].save(dst, save_all=True, append_images=frames[1:],
                   duration=60, loop=0, optimize=True, disposal=2)
    return len(frames)


def emit_c(gif_path, out_c, size, symbol="pet", header="pet_asset.h",
           titre="Compagnon anime", max_frames=MAX_FRAMES):
    """Ecrit les images en RGB565 : plus de decodeur GIF au demarrage, un
    simple blit par image. Le GIF aplati sur le fond du theme sert de source."""
    im = Image.open(gif_path)
    frames = []
    for i in range(im.n_frames):
        if i >= max_frames:
            print("  ! %d images : garde les %d premieres" % (im.n_frames, max_frames))
            break
        im.seek(i)
        frames.append(flatten(contain(im, size)))
    n = len(frames)
    if n == 0:
        raise SystemExit("GIF vide")

    arrays = []
    for idx, img in enumerate(frames):
        px = img.load()
        data = bytearray(size * size * 2)
        o = 0
        for y in range(size):
            for x in range(size):
                r, g, b = px[x, y]
                v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                data[o] = v & 0xFF
                data[o + 1] = v >> 8
                o += 2
        lines = []
        for i in range(0, len(data), 32):
            lines.append("    " + ", ".join("0x%02X" % c for c in data[i:i + 32]) + ",")
        arrays.append(
            f"static const uint8_t {symbol}_frame_{idx}[{len(data)}] = {{\n"
            + "\n".join(lines) + "\n};")

    desc = []
    for i in range(n):
        desc.append(
            f"    {{ .header = {{ .magic = LV_IMAGE_HEADER_MAGIC,"
            f" .cf = LV_COLOR_FORMAT_RGB565, .w = {size}, .h = {size} }},\n"
            f"      .data_size = sizeof({symbol}_frame_{i}), .data = {symbol}_frame_{i} }},")

    with open(out_c, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"""/*
 * {titre} -- genere par tools/pet_gif.py depuis {os.path.basename(gif_path)}
 * {n} images de {size}x{size} en RGB565, 60 ms par image.
 * Ne pas modifier a la main : remplacer le GIF puis relancer l'outil.
 *
 * Pourquoi des images brutes et pas le GIF : le decodeur GIF de LVGL coutait
 * assez de CPU pour saturer la file du pilote QSPI de la dalle (bandes
 * striees). Un blit RGB565 ne demande presque rien.
 */
#include "{header}"

{chr(10).join(arrays)}

const lv_image_dsc_t {symbol}_frames[{n}] = {{
{chr(10).join(desc)}
}};

const int {symbol}_frame_count = {n};
""")
    print("ecrit", out_c, f"({n} images, {size}x{size})")
    print("  %s : %d images, %.2f Mo de flash" % (
        titre, n, n * size * size * 2 / 1e6))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input", nargs="?", help="GIF source")
    ap.add_argument("--as", dest="kind", choices=sorted(KINDS), default="pet",
                    help="quel tableau ecrire (pet, divorce, marry, fight)")
    ap.add_argument("--demo", action="store_true", help="fabrique un GIF de demonstration")
    ap.add_argument("--size", type=int, default=SIZE)
    args = ap.parse_args()

    kind = KINDS[args.kind]
    size = args.size

    gif = kind["gif"]
    if args.demo or not args.input:
        print("GIF de demonstration ->", gif)
        demo(args.kind, gif, size)
    else:
        n = normalise(args.input, gif, size)
        print(f"{args.input} -> {gif} ({n} images, 60 ms)")

    emit_c(gif, kind["c"], size, symbol=kind["symbol"],
           header=kind["header"], titre=kind["titre"], max_frames=kind["max"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
