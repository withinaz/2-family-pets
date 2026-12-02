#!/usr/bin/env python3
"""
Carte du monde pixel art pour l'application « Guerre » (page 5, v5.0).

Source des contours : Natural Earth 110m (domaine public), fichier
`tools/geo/countries.geojson`, qui porte pour chaque pays son continent.
Les cotes ne sont donc pas dessinees a la main : elles sont rasterisees.

Sortie :
  main/worldmap_war.h          -> grille de cases + couleurs (embarque)
  tools/snaps/worldmap.png     -> apercu (non embarque)

Grille : 82 x 34 cases, 5 x 6 px par case = 410 x 204 px.
Longitude : 360 deg sur 82 cases (4,39 deg/case).
Latitude  : +84 a -64 (148 deg) sur 34 cases (4,35 deg/case).
Les cases font 5 px de large et 6 px de haut : la carte est legerement
etiree verticalement (x1,22), ce qui remplit mieux un ecran presque carre
sans denaturer les continents.

Codes de case (uint8_t) : 0 = ocean, 1..6 = continent.

L'habillage (cote eclaircie, interieur assombri par dithering, ocean a deux
tons) est recalcule a l'identique par le firmware : l'apercu PNG et l'ecran
montrent exactement la meme image.

Usage :
    python tools/make_worldmap.py
"""

import json
import os

COLS = 82
ROWS = 33
CELL_X = 5
CELL_Y = 6

LAT_TOP = 88.0
LAT_BOT = -56.0

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEO = os.path.join(ROOT, "tools", "geo", "countries.geojson")
OUT_H = os.path.join(ROOT, "main", "worldmap_war.h")
OUT_PNG = os.path.join(ROOT, "tools", "snaps", "worldmap.png")

OCEAN = 0x0A1826
OCEAN_ALT = 0x0D1F31

# Un continent = un identifiant de case et une couleur.
CONTINENTS = [
    ("AMERIQUE DU NORD", 0xE8734A, "North America"),
    ("AMERIQUE DU SUD", 0xE8C15A, "South America"),
    ("EUROPE", 0x7FA6FF, "Europe"),
    ("AFRIQUE", 0x9BCB4F, "Africa"),
    ("ASIE", 0xD77BE8, "Asia"),
    ("OCEANIE", 0x4FC3D9, "Oceania"),
]

BY_NAME = {c[2]: i + 1 for i, c in enumerate(CONTINENTS)}


def rings_of(geom):
    """Rend une liste de polygones, chaque polygone etant une liste d'anneaux."""
    t = geom["type"]
    if t == "Polygon":
        return [geom["coordinates"]]
    if t == "MultiPolygon":
        return list(geom["coordinates"])
    return []


def crossings(ring, lat):
    """Abscisses ou l'anneau coupe le parallele `lat`."""
    xs = []
    n = len(ring)
    j = n - 1
    for i in range(n):
        xi, yi = ring[i][0], ring[i][1]
        xj, yj = ring[j][0], ring[j][1]
        if (yi > lat) != (yj > lat):
            xs.append(xi + (lat - yi) * (xj - xi) / (yj - yi))
        j = i
    return xs


def build_grid():
    with open(GEO, "r", encoding="utf-8") as f:
        data = json.load(f)

    grid = [[0] * COLS for _ in range(ROWS)]
    dlon = 360.0 / COLS
    dlat = (LAT_TOP - LAT_BOT) / ROWS

    lats = [LAT_TOP - (r + 0.5) * dlat for r in range(ROWS)]
    lons = [-180.0 + (c + 0.5) * dlon for c in range(COLS)]

    kept = 0
    for feat in data["features"]:
        props = feat.get("properties", {})
        cont = props.get("CONTINENT")
        code = BY_NAME.get(cont, 0)
        if code == 0:
            continue                      # Antarctique, haute mer : ignorees
        kept += 1
        for poly in rings_of(feat["geometry"]):
            for r, lat in enumerate(lats):
                xs = []
                for ring in poly:
                    xs.extend(crossings(ring, lat))
                if len(xs) < 2:
                    continue
                xs.sort()
                for k in range(0, len(xs) - 1, 2):
                    x0, x1 = xs[k], xs[k + 1]
                    if x1 - x0 > 200.0:
                        continue          # artefact de l'antimeridien (180/-180)
                    if x1 <= -180.0 or x0 >= 180.0:
                        continue
                    c0 = max(0, int((x0 + 180.0) / dlon) - 1)
                    c1 = min(COLS - 1, int((x1 + 180.0) / dlon) + 1)
                    for c in range(c0, c1 + 1):
                        if x0 <= lons[c] < x1:
                            grid[r][c] = code

    # Natural Earth classe toute la Russie en « Europe », Siberie comprise.
    # On retablit la frontiere de l'Oural, en escalier : 60 deg est au nord,
    # puis on descend vers la Caspienne et le Caucase.
    def oural(lat):
        if lat >= 58.0:
            return 60.0
        if lat >= 52.0:
            return 55.0
        if lat >= 47.0:
            return 50.0
        if lat >= 42.0:
            return 45.0
        return 999.0

    for r, lat in enumerate(lats):
        lim = oural(lat)
        for c, lon in enumerate(lons):
            if grid[r][c] == 3 and lon > lim:
                grid[r][c] = 5
    return grid, kept


def shade(rgb, f):
    r = min(255, max(0, int(((rgb >> 16) & 0xFF) * f)))
    g = min(255, max(0, int(((rgb >> 8) & 0xFF) * f)))
    b = min(255, max(0, int((rgb & 0xFF) * f)))
    return (r << 16) | (g << 8) | b


def ocean_of(r, c):
    return OCEAN if (((r // 2) + (c // 2)) & 1) == 0 else OCEAN_ALT


def land_colour(grid, r, c):
    code = grid[r][c]
    base = CONTINENTS[code - 1][1]
    coast = False
    for dr, dc in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        rr, cc = r + dr, c + dc
        if rr < 0 or cc < 0 or rr >= ROWS or cc >= COLS or grid[rr][cc] != code:
            coast = True
            break
    if coast:
        return shade(base, 1.22)
    if ((r * 3 + c * 5) % 7) == 0:
        return shade(base, 0.90)
    return base


def render(grid):
    w = COLS * CELL_X
    h = ROWS * CELL_Y
    rows = [[0] * w for _ in range(h)]
    for r in range(ROWS):
        for c in range(COLS):
            col = ocean_of(r, c) if grid[r][c] == 0 else land_colour(grid, r, c)
            for y in range(r * CELL_Y, r * CELL_Y + CELL_Y):
                line = rows[y]
                for x in range(c * CELL_X, c * CELL_X + CELL_X):
                    line[x] = col
    return rows


def write_png(path, rows):
    import struct
    import zlib

    h = len(rows)
    w = len(rows[0])
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            v = rows[y][x]
            raw += bytes(((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF))

    def chunk(tag, payload):
        out = struct.pack(">I", len(payload)) + tag + payload
        return out + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)


def write_header(grid, path):
    pal = [OCEAN] + [c[1] for c in CONTINENTS]
    out = []
    out.append("/* Genere par tools/make_worldmap.py - NE PAS EDITER A LA MAIN. */")
    out.append("/* Cotes : Natural Earth 110m (domaine public). */")
    out.append("#pragma once")
    out.append("#include <stdint.h>")
    out.append("")
    out.append("#define WAR_MAP_COLS %d" % COLS)
    out.append("#define WAR_MAP_ROWS %d" % ROWS)
    out.append("#define WAR_MAP_CX   %d" % CELL_X)
    out.append("#define WAR_MAP_CY   %d" % CELL_Y)
    out.append("#define WAR_MAP_W    (WAR_MAP_COLS * WAR_MAP_CX)")
    out.append("#define WAR_MAP_H    (WAR_MAP_ROWS * WAR_MAP_CY)")
    out.append("#define WAR_NCONT    6")
    out.append("")
    out.append("/* Couleurs 0xRRGGBB : indice 0 = ocean, 1..6 = continents. */")
    out.append("static const uint32_t war_palette[7] = {")
    out.append("    " + ", ".join("0x%06X" % v for v in pal))
    out.append("};")
    out.append("")
    out.append("/* 0 = ocean, 1..6 = continent, en caracteres pour rester lisible.")
    out.append("   Une case de plus par ligne : le terminateur des chaines C.")
    out.append("   Toujours passer par WAR_AT() : la case vaut '1' (49), pas 1. */")
    out.append("#define WAR_AT(R, C) ((uint8_t)(war_map[(R)][(C)] == '.' ? 0 : (war_map[(R)][(C)] - '0')))")
    out.append("static const char war_map[WAR_MAP_ROWS][WAR_MAP_COLS + 1] = {")
    for r in range(ROWS):
        out.append('    "%s",' % "".join(str(v) if v else "." for v in grid[r]))
    out.append("};")
    out.append("")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))


def show(grid):
    sym = ".NSEAIO"
    print("    " + "".join(str((c // 10) % 10) for c in range(COLS)))
    for r in range(ROWS):
        print("%2d  " % r + "".join(sym[v] for v in grid[r]))


def main():
    grid, kept = build_grid()
    show(grid)
    counts = [sum(row.count(i) for row in grid) for i in range(7)]
    print("\npays rasterises : %d" % kept)
    print("cases : ocean %d, " % counts[0]
          + ", ".join("%s %d" % (CONTINENTS[i][0].split()[-1].lower(), counts[i + 1])
                      for i in range(6)))
    write_header(grid, OUT_H)
    print("ecrit :", OUT_H)
    write_png(OUT_PNG, render(grid))
    print("ecrit :", OUT_PNG)


if __name__ == "__main__":
    main()
