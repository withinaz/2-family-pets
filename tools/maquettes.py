#!/usr/bin/env python3
"""
Génère les maquettes d'écran du dépôt « 2 Family Pets ».

Les écrans ne sont pas des photomontages : chaque position, chaque couleur et
chaque taille de texte vient de `components/tamagoshi/tamagoshi_app.cpp`
(accueil, page Bébés, surcouche d'action) et les silhouettes de bébés sont
recalculées avec la même géométrie que `baby_shape_pts()`.

Sortie : un PNG par écran dans docs/img/ (rendu par Chrome headless, ×2).
Le script est conservé dans le dépôt pour que les images soient
reproductibles : `python tools/maquettes.py`.
"""

from __future__ import annotations

import base64
import math
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build" / "maquettes"
OUT = ROOT / "docs" / "img"
CHROME = Path(r"C:\Program Files\Google\Chrome\Application\chrome.exe")

# --------------------------------------------------------------------------
# palette du firmware (tamagoshi_app.cpp)
# --------------------------------------------------------------------------
BG = "#120A1E"
CARD = "#1E1230"
CARD2 = "#2A1A40"
TEXT = "#F4E9FF"
DIM = "#9A8FB0"
PINK = "#FF6FA8"
BLUE = "#4FA3FF"
CYAN = "#39E0C8"
RED = "#FF5A4A"
YELLOW = "#FFC94A"
GREEN = "#4BE08A"

PALETTE = [
    "#FF6FA8", "#4FA3FF", "#39E0C8", "#FFC94A", "#9B7BFF",
    "#4BE08A", "#FF8A3D", "#E45CFF", "#6FE3FF", "#FF5A6E",
]
SHAPE_NAMES = ["rond", "œuf", "carré", "triangle", "étoile",
               "cœur", "hexagone", "goutte", "fleur", "losange"]

# personnalités : nom, couleur (tama_perso_rgb), phrase de la fiche
PERSO = {
    0: ("", "#FFFFFF", ""),
    1: ("piranha", "#FF3B3B", "Tue un bebe toutes les 10 minutes,\npendant une demi-heure."),
    2: ("neutre", "#9AA0B5", "Ne fait rien du tout.\nC'est deja beaucoup."),
    3: ("terroriste", "#FF7A1A", "Explose : -80 % a tous les autres,\net elle y reste."),
    4: ("solaire", "#FFD24A", "Rend tous ses points de vie\na toute la collection."),
    5: ("aura", "#7CE7FF", "Protege la collection\ndes attaques pendant 30 minutes."),
}

# --------------------------------------------------------------------------
# géométrie des bébés — copie fidèle de baby_shape_pts()
# --------------------------------------------------------------------------
def poly_ellipse(cx, cy, rx, ry, segs):
    return [(cx + rx * math.cos(2 * math.pi * i / segs),
             cy + ry * math.sin(2 * math.pi * i / segs)) for i in range(segs)]


def poly_roundrect(x0, y0, x1, y1, r):
    corners = [(x0 + r, y0 + r), (x1 - r, y0 + r), (x1 - r, y1 - r), (x0 + r, y1 - r)]
    starts = [math.pi, 1.5 * math.pi, 0.0, 0.5 * math.pi]
    pts = []
    for (cx, cy), a0 in zip(corners, starts):
        for i in range(4):
            a = a0 + 0.5 * math.pi * i / 4.0
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def shape_points(shape: int, w: float, h: float):
    fw, fh = w, h
    if shape == 1:  # œuf
        pts = []
        for i in range(22):
            a = 2 * math.pi * i / 22
            k = 0.80 + 0.20 * math.sin(a)
            pts.append((fw * .5 + fw * .48 * k * math.cos(a),
                        fh * .5 + fh * .48 * math.sin(a)))
        return pts
    if shape == 2:
        return poly_roundrect(fw * .04, fh * .04, fw * .96, fh * .96, fw * .22)
    if shape == 3:
        return [(fw * .5, fh * .03), (fw * .97, fh * .92), (fw * .03, fh * .92)]
    if shape == 4:  # étoile
        pts = []
        for i in range(10):
            a = -math.pi / 2 + 2 * math.pi * i / 10
            r = 0.22 if i & 1 else 0.50
            pts.append((fw * .5 + fw * r * math.cos(a), fh * .5 + fh * r * math.sin(a)))
        return pts
    if shape == 5:  # cœur
        pts = []
        for i in range(26):
            t = 2 * math.pi * i / 26
            st = math.sin(t)
            x = 16 * st ** 3
            y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
            pts.append((fw * .5 + x * (fw * .48 / 16), fh * .5 + (-y - 2.5) * (fh * .48 / 14.5)))
        return pts
    if shape == 6:
        pts = []
        for i in range(6):
            a = -math.pi / 2 + 2 * math.pi * i / 6
            pts.append((fw * .5 + fw * .48 * math.cos(a), fh * .5 + fh * .48 * math.sin(a)))
        return pts
    if shape == 7:  # goutte
        pts = []
        for i in range(24):
            t = 2 * math.pi * i / 24
            x = math.sin(t) * abs(math.sin(t * .5)) ** 1.6
            pts.append((fw * .5 + x * (fw * .48 / .62), fh * .5 + (-math.cos(t)) * (fh * .46)))
        return pts
    if shape == 8:  # fleur
        pts = []
        for i in range(40):
            a = 2 * math.pi * i / 40
            r = 0.50 - 0.22 * abs(math.sin(2.5 * a)) ** 0.7
            pts.append((fw * .5 + fw * r * math.cos(a), fh * .5 + fh * r * math.sin(a)))
        return pts
    if shape == 9:
        return [(fw * .5, fh * .02), (fw * .98, fh * .5), (fw * .5, fh * .98), (fw * .02, fh * .5)]
    return poly_ellipse(fw * .5, fh * .5, fw * .5 - .5, fh * .5 - .5, 28)


# boîte du visage, pour mille de la taille (k_baby_face)
FACE = [
    (220, 240, 560, 580), (270, 300, 460, 580), (230, 260, 540, 560),
    (300, 540, 400, 330), (330, 440, 340, 330), (280, 280, 440, 380),
    (250, 290, 500, 520), (290, 500, 420, 340), (270, 320, 460, 460),
    (300, 330, 400, 440),
]


def svg_baby(shape: int, d: int, color: str) -> str:
    """Silhouette + visage, comme draw_baby_face()."""
    pts = shape_points(shape, 1000, 1000)
    poly = " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)
    fx, fy, fw, fh = FACE[shape]
    eye = max(3, fh * 26 // 100)
    ey = fy + fh * 26 // 100
    ch = max(2, fh * 20 // 100)
    cy = fy + fh * 58 // 100
    mh = max(2, fh * 13 // 100)
    mw = fw * 30 // 100
    mx = fx + (fw - mw) // 2
    my = fy + fh * 70 // 100
    return f"""<svg width="{d}" height="{d}" viewBox="0 0 1000 1000">
  <polygon points="{poly}" fill="{color}"/>
  <rect x="{fx + fw * 34 // 100 - eye // 2}" y="{ey}" width="{eye}" height="{eye}" rx="{eye / 2:.1f}" fill="{CARD2}"/>
  <rect x="{fx + fw * 66 // 100 - eye // 2}" y="{ey}" width="{eye}" height="{eye}" rx="{eye / 2:.1f}" fill="{CARD2}"/>
  <circle cx="{fx + fw * 10 // 100 + ch / 2:.1f}" cy="{cy + ch / 2:.1f}" r="{ch / 2:.1f}" fill="{TEXT}" opacity="0.4"/>
  <circle cx="{fx + fw * 90 // 100 - ch / 2:.1f}" cy="{cy + ch / 2:.1f}" r="{ch / 2:.1f}" fill="{TEXT}" opacity="0.4"/>
  <rect x="{mx}" y="{my}" width="{mw}" height="{mh}" rx="{mh / 2:.1f}" fill="{CARD2}"/>
</svg>"""


def perso_glyph(kind: int, d: int) -> str:
    """Les cinq signes de draw_perso_glyph(), dans une boîte 14 × 14."""
    _, col, _ = PERSO.get(kind, PERSO[0])
    if kind == 1:      # piranha : mâchoire ouverte + œil
        return (f'<svg width="{d}" height="{d}" viewBox="0 0 14 14">'
                f'<path d="M11.2 10.6 A5.6 5.6 0 1 1 11.2 3.4" fill="none" '
                f'stroke="{col}" stroke-width="2.2" stroke-linecap="round"/>'
                f'<circle cx="8.4" cy="5.4" r="1.15" fill="{col}"/></svg>')
    if kind == 2:      # neutre : trois points
        return (f'<svg width="{d}" height="{d}" viewBox="0 0 14 14">'
                f'<rect x="1" y="6" width="2" height="2" rx="1" fill="{col}"/>'
                f'<rect x="6" y="6" width="2" height="2" rx="1" fill="{col}"/>'
                f'<rect x="11" y="6" width="2" height="2" rx="1" fill="{col}"/></svg>')
    if kind == 3:      # terroriste : cœur et quatre éclats
        return (f'<svg width="{d}" height="{d}" viewBox="0 0 14 14">'
                f'<rect x="3.5" y="3.5" width="7" height="7" rx="3.5" fill="{col}"/>'
                f'<rect x="6" y="0.5" width="2" height="3" rx="1" fill="{col}"/>'
                f'<rect x="6" y="10.5" width="2" height="3" rx="1" fill="{col}"/>'
                f'<rect x="0.5" y="6" width="3" height="2" rx="1" fill="{col}"/>'
                f'<rect x="10.5" y="6" width="3" height="2" rx="1" fill="{col}"/></svg>')
    if kind == 4:      # solaire : disque et rayons
        return (f'<svg width="{d}" height="{d}" viewBox="0 0 14 14">'
                f'<circle cx="7" cy="7" r="4.5" fill="none" stroke="{col}" stroke-width="2"/>'
                f'<rect x="6" y="0" width="2" height="3" rx="1" fill="{col}"/>'
                f'<rect x="6" y="11" width="2" height="3" rx="1" fill="{col}"/>'
                f'<rect x="0" y="6" width="3" height="2" rx="1" fill="{col}"/>'
                f'<rect x="11" y="6" width="3" height="2" rx="1" fill="{col}"/></svg>')
    if kind == 5:      # aura : deux anneaux
        return (f'<svg width="{d}" height="{d}" viewBox="0 0 14 14">'
                f'<circle cx="7" cy="7" r="6" fill="none" stroke="{col}" stroke-width="2"/>'
                f'<circle cx="7" cy="7" r="3.5" fill="none" stroke="{col}" stroke-width="1"/></svg>')
    return ""


def burst_svg(d: int, color: str = "#FF7A1A") -> str:
    """Une image representative de l'explosion du terroriste."""
    import math as _m
    c = d / 2
    outer, inner = [], []
    for i in range(20):
        a = 2 * _m.pi * i / 20
        r = 48 if i % 2 == 0 else 26 + (i % 3) * 3
        outer.append(f"{c + r*_m.cos(a):.1f},{c + r*_m.sin(a):.1f}")
    for i in range(12):
        a = 2 * _m.pi * i / 12
        r = 30 if i % 2 == 0 else 17
        inner.append(f"{c + r*_m.cos(a):.1f},{c + r*_m.sin(a):.1f}")
    debris = ""
    for k in range(10):
        a = 2 * _m.pi * k / 10 + 0.25
        dist = 56 + (k % 3) * 4
        sz = 3 if k % 2 == 0 else 2
        debris += (f'<rect x="{c + dist*_m.cos(a):.1f}" y="{c + dist*_m.sin(a):.1f}" '
                   f'width="{sz}" height="{sz}" rx="0.5" fill="{color}" opacity="0.9"/>')
    return (f'<svg width="{d}" height="{d}" viewBox="0 0 {d} {d}">'
            f'<polygon points="{" ".join(outer)}" fill="{color}"/>'
            f'<polygon points="{" ".join(inner)}" fill="#FFC94A"/>'
            f'<circle cx="{c}" cy="{c}" r="9" fill="#FFF3C4"/>'
            f'{debris}</svg>')


def egg_svg(w: int, h: int, color: str) -> str:
    """draw_egg : halo, coquille, craquelure, reflet."""
    crack = [(26, 30), (34, 38), (28, 46), (36, 54)]
    pts = " ".join(f"{x * w / 52:.1f},{y * h / 62:.1f}" for x, y in crack)
    return f"""<svg width="{w + 6}" height="{h + 6}" viewBox="-3 -3 {w + 6} {h + 6}">
  <ellipse cx="{w / 2}" cy="{h / 2}" rx="{(w + 6) / 2}" ry="{(h + 6) / 2}" fill="{CARD2}"/>
  <ellipse cx="{w / 2}" cy="{h / 2}" rx="{w / 2}" ry="{h / 2}" fill="{color}"/>
  <polyline points="{pts}" fill="none" stroke="{CARD2}" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
  <ellipse cx="{w * 22 / 100 + w / 10:.1f}" cy="{h * 16 / 100 + h / 14:.1f}" rx="{w / 10}" ry="{h / 14}" fill="{TEXT}" opacity="0.5"/>
</svg>"""


# --------------------------------------------------------------------------
# pictogrammes de l'accueil — draw_glyph()
# --------------------------------------------------------------------------
def glyph(kind: int, color: str) -> str:
    if kind == 1:  # loupe
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<circle cx="20" cy="20" r="12" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<line x1="27" y1="27" x2="36" y2="36" stroke="{color}" stroke-width="4" stroke-linecap="round"/></svg>')
    if kind == 2:  # deux anneaux
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<circle cx="15" cy="23" r="11" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<circle cx="29" cy="23" r="11" fill="none" stroke="{color}" stroke-width="3"/></svg>')
    if kind == 3:  # deux lames
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<line x1="9" y1="35" x2="33" y2="9" stroke="{color}" stroke-width="4" stroke-linecap="round"/>'
                f'<line x1="11" y1="9" x2="35" y2="35" stroke="{color}" stroke-width="4" stroke-linecap="round"/></svg>')
    if kind == 4:  # anneaux séparés + trait
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<circle cx="11" cy="23" r="9" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<circle cx="33" cy="23" r="9" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<line x1="13" y1="31" x2="31" y2="13" stroke="{color}" stroke-width="3" stroke-linecap="round"/></svg>')
    if kind == 5:  # bébé
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<circle cx="22" cy="20" r="14" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<rect x="15" y="17" width="4" height="4" rx="2" fill="{color}"/>'
                f'<rect x="25" y="17" width="4" height="4" rx="2" fill="{color}"/>'
                f'<rect x="18" y="25" width="8" height="3" rx="1.5" fill="{color}"/></svg>')
    if kind == 8:  # cache-cache : deux yeux derriere un mur
        return (f'<svg width="44" height="44" viewBox="0 0 40 40">'
                f'<circle cx="13" cy="11" r="7" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<circle cx="27" cy="11" r="7" fill="none" stroke="{color}" stroke-width="3"/>'
                f'<rect x="10" y="9" width="4" height="4" rx="2" fill="{color}"/>'
                f'<rect x="24" y="9" width="4" height="4" rx="2" fill="{color}"/>'
                f'<rect x="4" y="24" width="32" height="15" rx="7" fill="{color}"/></svg>')
    if kind == 6:  # retour
        return (f'<svg width="44" height="44" viewBox="0 0 44 44">'
                f'<polyline points="27,12 16,22 27,32" fill="none" stroke="{color}" stroke-width="4" '
                f'stroke-linecap="round" stroke-linejoin="round"/></svg>')
    return ""


# --------------------------------------------------------------------------
# briques HTML
# --------------------------------------------------------------------------
def text(x, y, s, size, color, weight=400, width=None, align="left", opacity=1.0):
    w = f"width:{width}px;" if width else ""
    return (f'<div class="t" style="left:{x}px;top:{y}px;font-size:{size}px;color:{color};'
            f'font-weight:{weight};{w}text-align:{align};opacity:{opacity}">{s}</div>')


def box(x, y, w, h, bg, r=0, border=None, bw=1, bopa=0.5):
    b = ""
    if border:
        b = f"border:{bw}px solid {rgba(border, bopa)};"
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;'
            f'background:{bg};border-radius:{r}px;{b}"></div>')


def rgba(hex_color: str, a: float) -> str:
    h = hex_color.lstrip("#")
    r, g, b = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
    return f"rgba({r},{g},{b},{a})"


def tile(cx: int, y: int, kind: int, tint: str, cap: str) -> str:
    """Tuile 78 × 66 : pictogramme + légende dans la même cible."""
    x = cx - 39
    return (box(x + 17, y + 4, 44, 44, CARD2, 22, tint, 1, 0.5)
            + f'<div style="position:absolute;left:{x + 17}px;top:{y + 4}px;width:44px;height:44px">{glyph(kind, tint)}</div>'
            + text(x, y + 50, cap, 10, DIM, 400, 78, "center"))


def back_button() -> str:
    """Cible 62 × 62 à 14,8 ; rond de 44 px à +9,+9."""
    return (box(23, 17, 44, 44, CARD2, 22, DIM, 1, 0.5)
            + f'<div style="position:absolute;left:23px;top:17px;width:44px;height:44px">{glyph(6, DIM)}</div>')


def page(body: str, w=410, h=502, bg=BG) -> str:
    return f"""<!doctype html><html lang="fr"><head><meta charset="utf-8">
<style>
@font-face {{ font-family:'M'; src:url(data:font/ttf;base64,{FONT_B64}) format('truetype'); font-weight:100 900; }}
* {{ margin:0; padding:0; box-sizing:border-box; }}
html,body {{ width:{w}px; height:{h}px; background:{bg}; overflow:hidden; }}
body {{ font-family:'M', 'Segoe UI', sans-serif; -webkit-font-smoothing:antialiased; }}
.t {{ position:absolute; line-height:1; white-space:pre; letter-spacing:0; }}
img {{ display:block; }}
</style></head><body>{body}</body></html>"""


# --------------------------------------------------------------------------
# écrans
# --------------------------------------------------------------------------
def ecran_accueil(name="Maki", status="Marie avec Sushi", mem="4 bebes · dernier : Kiki",
                  pet="pet0.png") -> str:
    b = []
    b.append(tile(68, 14, 8, GREEN, "Cache-cache"))
    b.append(tile(205, 14, 1, CYAN, "Partenaire"))
    b.append(tile(342, 14, 2, PINK, "Marier"))
    b.append(f'<img src="{pet}" style="position:absolute;left:110px;top:92px;width:190px;height:190px">')
    b.append(text(15, 290, name, 24, TEXT, 600, 380, "center"))
    b.append(text(15, 322, status, 16, PINK, 400, 380, "center"))
    b.append(text(15, 348, mem, 12, YELLOW, 400, 380, "center"))
    b.append(tile(68, 400, 3, RED, "Battre"))
    b.append(tile(205, 400, 4, DIM, "Divorcer"))
    b.append(tile(342, 400, 5, YELLOW, "Bebes"))
    return page("".join(b))


def baby_cell(x, y, baby):
    """Vignette de la collection : nom, caractère, génération, points de vie."""
    tint = baby["color"]
    perso_col = PERSO[baby["perso"]][1]
    s = box(x, y, 186, 80, CARD, 14)
    s += box(x, y, 5, 80, tint, 2)
    s += f'<div style="position:absolute;left:{x + 14}px;top:{y + 16}px">{svg_baby(baby["shape"], 48, tint)}</div>'
    s += text(x + 70, y + 8, baby["name"], 16, tint, 400, 110)
    op = 0.4 if baby.get("used") else 1.0
    s += (f'<div style="position:absolute;left:{x + 70}px;top:{y + 30}px;opacity:{op}">'
          f'{perso_glyph(baby["perso"], 14)}</div>')
    s += text(x + 88, y + 31, baby["gen"], 10, DIM)
    hp = baby["hp"]
    hp_col = GREEN if hp > 20 else (YELLOW if hp > 10 else RED)
    s += box(x + 70, y + 52, 108, 7, CARD2, 3)
    s += box(x + 70, y + 52, 108 * hp / 30, 7, hp_col, 3)
    return s


def ecran_cache(trouve=False) -> str:
    """La page Cache-cache : distance, etat, barre, signal, consignes."""
    if trouve:
        dist, dcol = "TROUVE !", GREEN
        state, scol = "l'autre montre est la", GREEN
        pct, bcol = 100, GREEN
    else:
        dist, dcol = "~ 3,4 m", TEXT
        state, scol = "chaud", YELLOW
        pct, bcol = 62, YELLOW
    b = [back_button(), text(88, 20, "Cache-cache", 22, TEXT, 500)]
    b.append(text(0, 96, dist, 48, dcol, 600, 410, "center"))
    b.append(text(0, 164, state, 26, scol, 500, 410, "center"))
    b.append(box(35, 216, 340, 30, CARD2, 15))
    b.append(box(35, 216, 340 * pct / 100, 30, bcol, 15))
    b.append(text(0, 256, "signal -63 dBm - il y a 120 ms", 12, DIM, 400, 410, "center"))
    b.append(text(15, 300, "Approche-toi : plus le bip est rapide,\nplus l'autre montre est proche.",
                  14, TEXT, 400, 380, "center"))
    b.append(text(15, 430, "Jeu facultatif : ton couple ne change pas.", 12, DIM, 400, 380, "center"))
    return page("".join(b))


def ecran_bebes(pregnant=True, babies=None) -> str:
    if babies is None:
        babies = [
            {"name": "Nougat", "shape": 1, "gen": "gen. 1", "color": PINK, "perso": 1, "hp": 18},
            {"name": "Grain", "shape": 0, "gen": "gen. 2", "color": BLUE, "perso": 2, "hp": 30, "used": True},
            {"name": "Bulle", "shape": 2, "gen": "gen. 2", "color": CYAN, "perso": 3, "hp": 9},
            {"name": "Kiki", "shape": 4, "gen": "gen. 2", "color": "#9B7BFF", "perso": 4, "hp": 27},
        ]
    b = [back_button(), text(88, 20, "Bebes", 22, TEXT, 500),
         text(300, 26, f"{len(babies)} / 10", 14, DIM, 400, 90, "right")]
    y = 78
    if pregnant:
        b.append(box(12, y, 386, 96, CARD, 16, YELLOW, 1, 0.5))
        b.append(f'<div style="position:absolute;left:36px;top:{y + 18}px">{egg_svg(52, 62, "#E45CFF")}</div>')
        b.append(text(108, y + 16, "Bebe dans 42 min", 18, YELLOW))
        b.append(text(108, y + 42, "il naitra tout seul", 12, DIM))
        b.append(box(108, y + 70, 268, 8, CARD2, 4))
        b.append(box(108, y + 70, 268 * 0.30, 8, YELLOW, 4))
        y += 104
    else:
        b.append(box(12, y, 386, 54, CARD2, 16, PINK, 1, 0.5))
        b.append(text(12, y + 19, "Faire un bebe", 16, TEXT, 400, 386, "center"))
        y += 62
    for i, baby in enumerate(babies):
        cx = 12 + (i % 2) * 194
        cy = y + (i // 2) * 88
        b.append(baby_cell(cx, cy, baby))
    return page("".join(b))


def ecran_mariage() -> str:
    card_x, card_y = 35, 55
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, PINK, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Mariage", 20, PINK, 500, 340, "center"))
    b.append(f'<img src="marry.png" style="position:absolute;left:{card_x + 75}px;top:{card_y + 40}px;width:190px;height:190px">')
    b.append(text(card_x + 20, card_y + 238, "Sushi veut t'epouser.\nTu acceptes ?", 12, DIM, 400, 300, "center"))
    b.append(box(card_x + 16, card_y + 326, 148, 44, "#2E7D5B", 12))
    b.append(text(card_x + 16, card_y + 340, "J'accepte", 16, TEXT, 400, 148, "center"))
    b.append(box(card_x + 176, card_y + 326, 148, 44, "#5A2740", 12))
    b.append(text(card_x + 176, card_y + 340, "Refuser", 16, TEXT, 400, 148, "center"))
    return page("".join(b))


def ecran_naissance() -> str:
    card_x, card_y = 35, 55
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, RED, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Naissance !", 20, RED, 500, 340, "center"))
    b.append(f'<div style="position:absolute;left:{card_x + 95}px;top:{card_y + 44}px">{svg_baby(9, 150, RED)}</div>')
    b.append(text(card_x + 20, card_y + 236, "Radis", 26, RED, 600, 300, "center"))
    b.append(text(card_x + 20, card_y + 266, "terroriste - 30 / 30 PV", 12, "#FF7A1A", 400, 300, "center"))
    b.append(text(card_x + 20, card_y + 292, "generation 1 - 10 / 10 bebes", 12, DIM, 400, 300, "center"))
    b.append(box(card_x + 90, card_y + 326, 160, 44, "#2E7D5B", 12))
    b.append(text(card_x + 90, card_y + 340, "Fermer", 16, TEXT, 400, 160, "center"))
    return page("".join(b))


def ecran_bebe() -> str:
    """La fiche d'un bebe : caractere, points de vie, bouton Activer."""
    card_x, card_y = 35, 55
    tint = PINK
    name, col, hint = PERSO[1]
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, tint, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Bebe", 20, tint, 500, 340, "center"))
    b.append(f'<div style="position:absolute;left:{card_x + 95}px;top:{card_y + 44}px">{svg_baby(1, 150, tint)}</div>')
    b.append(text(card_x + 20, card_y + 236, "Nougat", 26, tint, 600, 300, "center"))
    b.append(text(card_x + 20, card_y + 266, f"{name} - 18 / 30 PV", 12, col, 400, 300, "center"))
    b.append(text(card_x + 20, card_y + 292, hint, 12, DIM, 400, 300, "center"))
    b.append(box(card_x + 16, card_y + 326, 148, 44, "#2E7D5B", 12))
    b.append(text(card_x + 16, card_y + 340, "Activer", 16, TEXT, 400, 148, "center"))
    b.append(box(card_x + 176, card_y + 326, 148, 44, "#5A2740", 12))
    b.append(text(card_x + 176, card_y + 340, "Fermer", 16, TEXT, 400, 148, "center"))
    return page("".join(b))


def ecran_pouvoir() -> str:
    """Le resultat d'un pouvoir : l'explosion du terroriste."""
    card_x, card_y = 35, 55
    col = "#FF7A1A"
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, col, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Pouvoir", 20, col, 500, 340, "center"))
    b.append(f'<div style="position:absolute;left:{card_x + 95}px;top:{card_y + 44}px">{burst_svg(150)}</div>')
    b.append(text(card_x + 20, card_y + 238,
                  "Boom ! -80 % a tous les autres,\net elle a explose.", 12, DIM, 400, 300, "center"))
    b.append(box(card_x + 90, card_y + 326, 160, 44, "#2E7D5B", 12))
    b.append(text(card_x + 90, card_y + 340, "Fermer", 16, TEXT, 400, 160, "center"))
    return page("".join(b))


def feuille_persos() -> str:
    W, H = 1200, 400
    b = [text(0, 18, "Cinq caractères, cinq pouvoirs", 26, TEXT, 600, W, "center"),
         text(0, 58, "tirés du génome, révélés à la naissance, un seul usage",
              14, DIM, 400, W, "center")]
    for i, kind in enumerate(range(1, 6)):
        name, col, hint = PERSO[kind]
        x = 40 + i * 228
        y = 108
        b.append(box(x, y, 208, 246, CARD, 16, col, 1, 0.35))
        b.append(box(x, y, 208, 4, col, 2))
        b.append(f'<div style="position:absolute;left:{x + 72}px;top:{y + 30}px">{perso_glyph(kind, 64)}</div>')
        b.append(text(x, y + 112, name, 20, col, 600, 208, "center"))
        b.append(text(x + 14, y + 148, hint.replace("\\n", "\n"), 11, DIM, 400, 180, "center"))
        b.append(text(x, y + 208, "30 PV", 11, col, 500, 208, "center"))
    return page("".join(b), W, H, BG)


def aura_fx(d: int, color: str = "#7CE7FF") -> str:
    """Une image de l'animation d'aura : deux anneaux et un halo."""
    c = d / 2
    return (f'<svg width="{d}" height="{d}" viewBox="0 0 {d} {d}">'
            f'<circle cx="{c}" cy="{c}" r="{d*0.44:.1f}" fill="{color}" opacity="0.10"/>'
            f'<circle cx="{c}" cy="{c}" r="{d*0.30:.1f}" fill="none" stroke="{color}" stroke-width="4" opacity="0.9"/>'
            f'<circle cx="{c}" cy="{c}" r="{d*0.20:.1f}" fill="none" stroke="{color}" stroke-width="2" opacity="0.7"/>'
            f'<circle cx="{c}" cy="{c}" r="{d*0.06:.1f}" fill="{color}"/></svg>')


def jaw_fx(d: int, color: str = "#FF3B3B") -> str:
    """Une image de l'animation de la piranha : la mâchoire ouverte."""
    import math as _m
    c = d / 2
    teeth = ""
    for i in range(5):
        x = d * (0.20 + i * 0.15)
        teeth += (f'<polygon points="{x-7:.1f},{c-26:.1f} {x+7:.1f},{c-26:.1f} {x:.1f},{c-12:.1f}" fill="#F4E9FF"/>')
        teeth += (f'<polygon points="{x-7:.1f},{c+26:.1f} {x+7:.1f},{c+26:.1f} {x:.1f},{c+12:.1f}" fill="#F4E9FF"/>')
    return (f'<svg width="{d}" height="{d}" viewBox="0 0 {d} {d}">'
            f'<path d="M{d*0.10:.1f},{c-4:.1f} A{d*0.40:.1f},{d*0.30:.1f} 0 0 1 {d*0.90:.1f},{c-4:.1f}" '
            f'fill="none" stroke="{color}" stroke-width="12" stroke-linecap="round"/>'
            f'<path d="M{d*0.10:.1f},{c+4:.1f} A{d*0.40:.1f},{d*0.30:.1f} 0 0 0 {d*0.90:.1f},{c+4:.1f}" '
            f'fill="none" stroke="{color}" stroke-width="12" stroke-linecap="round"/>'
            f'{teeth}</svg>')


def ecran_miroir() -> str:
    """Le pouvoir de l'autre montre : carte miroir, rien n'est applique ici."""
    card_x, card_y = 35, 55
    col = "#7CE7FF"
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, col, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Pouvoir", 20, col, 500, 340, "center"))
    b.append(f'<div style="position:absolute;left:{card_x + 95}px;top:{card_y + 44}px">{aura_fx(150)}</div>')
    b.append(text(card_x + 20, card_y + 236, "Sushi", 26, col, 600, 300, "center"))
    b.append(text(card_x + 20, card_y + 292,
                  "Chez Sushi, une aura se leve :\nsa collection est protegee 30 minutes.",
                  12, DIM, 400, 300, "center"))
    b.append(box(card_x + 90, card_y + 326, 160, 44, "#2E7D5B", 12))
    b.append(text(card_x + 90, card_y + 340, "Fermer", 16, TEXT, 400, 160, "center"))
    return page("".join(b))


def ecran_pouvoir_duree() -> str:
    """Un pouvoir long, avec son compte a rebours vivant."""
    card_x, card_y = 35, 55
    col = "#FF3B3B"
    b = [f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.7)"></div>']
    b.append(box(card_x, card_y, 340, 392, CARD, 18, col, 1, 0.5))
    b.append(text(card_x, card_y + 8, "Pouvoir", 20, col, 500, 340, "center"))
    b.append(f'<div style="position:absolute;left:{card_x + 95}px;top:{card_y + 44}px">{jaw_fx(150)}</div>')
    b.append(text(card_x + 20, card_y + 238,
                  "Elle mord : -3 PV par minute,\nun bebe tous les dix minutes.",
                  12, DIM, 400, 300, "center"))
    b.append(text(card_x + 20, card_y + 266, "piranha - 17 min 32 s", 12, col, 500, 300, "center"))
    b.append(box(card_x + 90, card_y + 326, 160, 44, "#2E7D5B", 12))
    b.append(text(card_x + 90, card_y + 340, "Fermer", 16, TEXT, 400, 160, "center"))
    return page("".join(b))


def feuille_bebes() -> str:
    W, H = 1180, 520
    b = []
    b.append(text(0, 18, "Dix silhouettes · dix teintes", 26, TEXT, 600, W, "center"))
    b.append(text(0, 58, "une collection pleine montre les dix formes et les dix couleurs, chacune une seule fois",
                  14, DIM, 400, W, "center"))
    for i in range(10):
        cx = 118 + (i % 5) * 236
        cy = 130 + (i // 5) * 190
        b.append(f'<div style="position:absolute;left:{cx - 65}px;top:{cy}px">{svg_baby(i, 130, PALETTE[i])}</div>')
        b.append(text(cx - 100, cy + 140, SHAPE_NAMES[i], 15, TEXT, 500, 200, "center"))
        b.append(text(cx - 100, cy + 162, PALETTE[i].lower(), 10, DIM, 400, 200, "center"))
    return page("".join(b), W, H, BG)


def protocole() -> str:
    """Règle d'octets de la trame de 72 octets (tama_msg.c)."""
    W, H = 1300, 300
    fields = [
        (0, 2, "TP", PINK), (2, 1, "ver", DIM), (3, 1, "type", CYAN),
        (4, 1, "acc", DIM), (5, 1, "flags", DIM),
        (6, 4, "src", BLUE), (10, 4, "seq", BLUE), (14, 4, "net_hash", BLUE),
        (18, 4, "pet_id", "#9B7BFF"), (22, 4, "partner_id", "#9B7BFF"),
        (26, 4, "baby_id", "#9B7BFF"), (30, 4, "baby_owner", "#9B7BFF"),
        (34, 4, "nonce", "#9B7BFF"),
        (38, 8, "genome[8]", "#4BE08A"),
        (46, 2, "hp", YELLOW), (48, 2, "atk", YELLOW), (50, 2, "def", YELLOW),
        (52, 2, "spd", YELLOW),
        (54, 1, "gen", DIM), (55, 1, "stage", DIM), (56, 1, "hunger", DIM), (57, 1, "joy", DIM),
        (58, 12, "name[12]", "#E45CFF"),
        (70, 2, "CRC16", RED),
    ]
    cell_w = 1300 / 72
    b = [text(0, 16, "Une trame de 72 octets, une seule écriture GATT", 24, TEXT, 600, W, "center"),
         text(0, 50, "petit-boutiste · CRC16-CCITT sur les 70 premiers octets", 13, DIM, 400, W, "center")]
    for start, n, label, color in fields:
        x = start * cell_w
        w = n * cell_w
        b.append(f'<div style="position:absolute;left:{x:.2f}px;top:110px;width:{w - 1:.2f}px;height:46px;'
                 f'background:{rgba(color, .18)};border:1px solid {rgba(color, .75)};border-radius:4px"></div>')
        if n >= 3:
            b.append(text(x, 124, label, 11, color, 500, w, "center"))
        b.append(f'<div style="position:absolute;left:{x:.2f}px;top:162px;width:{w:.2f}px;height:8px;'
                 f'background:{rgba(color, .45)}"></div>')
        b.append(text(x, 178, str(start), 8, DIM, 400, w, "center"))
    b.append(text(0, 210, "en-tête 0–5 · identités 6–17 · couple 18–37 · génome 38–45 · "
                           "caractéristiques 46–53 · vie 54–57 · nom 58–69 · CRC 70–71",
                  11, DIM, 400, W, "center"))
    b.append(text(0, 258, "14 types : HELLO · MARRY_REQ/ACK · FIGHT_REQ/ACK · DIVORCE/ACK · BABY_REQ/ACK · STEAL/ACK · STATE · POWER/ACK",
                  12, DIM, 400, W, "center"))
    return page("".join(b), W, H, "#0E0718")


def duo() -> str:
    W, H = 1600, 780
    def watch(x, y, scale, img, cap):
        w, h = 410 * scale, 502 * scale
        bezel = 14
        s = (f'<div style="position:absolute;left:{x - bezel}px;top:{y - bezel}px;width:{w + 2 * bezel}px;'
             f'height:{h + 2 * bezel}px;background:#05030a;border-radius:{34 * scale}px;'
             f'box-shadow:0 30px 80px rgba(0,0,0,.55), inset 0 0 0 1px rgba(244,233,255,.10)"></div>')
        s += (f'<img src="{img}" style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;'
              f'border-radius:{24 * scale}px">')
        s += text(x - 40, y + h + 26, cap, 15, DIM, 500, w + 80, "center")
        return s
    b = []
    b.append(f'<div style="position:absolute;inset:0;background:'
             f'radial-gradient(900px 600px at 22% 30%, rgba(255,111,168,.18), transparent 60%),'
             f'radial-gradient(900px 600px at 78% 65%, rgba(79,163,255,.16), transparent 60%),'
             f'linear-gradient(160deg,#0E0718 0%,{BG} 60%,#0B0514 100%)"></div>')
    b.append(text(96, 190, "2 Family Pets", 64, TEXT, 700))
    b.append(text(96, 268, "Deux montres. Deux compagnons.\nUne histoire qui se souvient.", 24, "#D9C9EE", 400))
    b.append(text(96, 356, "Sans cloud · sans compte · en Bluetooth, de montre à montre", 15, DIM, 400))
    for i, (label, color) in enumerate([("Mémoire persistante", YELLOW), ("10 bébés, 5 caractères", PINK),
                                        ("Personnalisable", CYAN),
                                       ("Cache-cache à deux", GREEN)]):
        y = 408 + i * 46
        b.append(f'<div style="position:absolute;left:96px;top:{y + 7}px;width:8px;height:8px;border-radius:4px;background:{color}"></div>')
        b.append(text(120, y, label, 17, TEXT, 500))
    b.append(watch(760, 150, 0.90, "../../docs/img/ecran-accueil.png", "montre 1 — Maki"))
    b.append(watch(1160, 150, 0.90, "../../docs/img/ecran-accueil-sushi.png", "montre 2 — Sushi"))
    b.append(text(96, 620, "Prototype fonctionnel · ESP32-S3 · 1 576 vérifications automatiques", 13, DIM, 400))
    return page("".join(b), W, H, BG)


# --------------------------------------------------------------------------
# rendu
# --------------------------------------------------------------------------
def render(html_name: str, out_name: str, w: int, h: int, scale: float = 2.0):
    src = BUILD / html_name
    dst = OUT / out_name
    profile = BUILD / f"chrome-{Path(out_name).stem}"
    profile.mkdir(parents=True, exist_ok=True)
    args = [
        str(CHROME), "--headless", "--disable-gpu", "--hide-scrollbars",
        "--no-first-run", "--no-default-browser-check",
        f"--user-data-dir={profile}",
        "--allow-file-access-from-files", "--run-all-compositor-stages-before-draw",
        f"--force-device-scale-factor={scale}", f"--window-size={w},{h}",
        "--virtual-time-budget=1500", f"--screenshot={dst}", src.as_uri(),
    ]
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(40):
        if dst.exists():
            break
        time.sleep(0.1)
    if not dst.exists():
        raise RuntimeError(f"Chrome n'a pas écrit {dst}")
    print(f"  {out_name}  {dst.stat().st_size / 1024:.0f} Ko")


def main() -> int:
    global FONT_B64
    font_path = ROOT / "build" / "Montserrat.ttf"
    if not font_path.exists():
        print("police absente : build/Montserrat.ttf", file=sys.stderr)
        return 1
    FONT_B64 = base64.b64encode(font_path.read_bytes()).decode("ascii")

    BUILD.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)

    # images du compagnon (extraites des GIF du firmware par extract_frames.py)
    for p in ("pet0.png", "marry.png"):
        if not (BUILD / p).exists():
            print(f"image absente : {p}", file=sys.stderr)
            return 1

    jobs = [
        ("accueil.html", ecran_accueil(), 410, 502, "ecran-accueil.png", 2.0),
        ("accueil-sushi.html", ecran_accueil("Sushi", "Marie avec Maki", "4 bebes · dernier : Kiki"),
         410, 502, "ecran-accueil-sushi.png", 2.0),
        ("bebes.html", ecran_bebes(True), 410, 502, "ecran-bebes-grossesse.png", 2.0),
        ("bebes2.html", ecran_bebes(False), 410, 502, "ecran-bebes.png", 2.0),
        ("mariage.html", ecran_mariage(), 410, 502, "ecran-mariage.png", 2.0),
        ("naissance.html", ecran_naissance(), 410, 502, "ecran-naissance.png", 2.0),
        ("bebe.html", ecran_bebe(), 410, 502, "ecran-bebe.png", 2.0),
        ("pouvoir.html", ecran_pouvoir(), 410, 502, "ecran-pouvoir.png", 2.0),
        ("persos.html", feuille_persos(), 1200, 440, "personnalites.png", 2.0),
        ("miroir.html", ecran_miroir(), 410, 502, "ecran-miroir.png", 2.0),
        ("pouvoir-duree.html", ecran_pouvoir_duree(), 410, 502, "ecran-pouvoir-duree.png", 2.0),
        ("bebes-dix.html", feuille_bebes(), 1180, 520, "bebes-dix.png", 2.0),
        ("cache.html", ecran_cache(False), 410, 502, "ecran-cache-cache.png", 2.0),
        ("cache-trouve.html", ecran_cache(True), 410, 502, "ecran-cache-cache-trouve.png", 2.0),
        ("protocole.html", protocole(), 1300, 300, "protocole.png", 2.0),
        ("duo.html", duo(), 1600, 780, "duo.png", 1.5),
    ]
    for name, html, w, h, out, scale in jobs:
        (BUILD / name).write_text(html, encoding="utf-8")
        render(name, out, w, h, scale)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
