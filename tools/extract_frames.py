#!/usr/bin/env python3
"""
Extrait les images du compagnon depuis les GIF du firmware.

Les maquettes (`tools/maquettes.py`) ont besoin de deux PNG :
  - pet0.png  : première image du compagnon, fond du thème ;
  - marry.png : une image de l'animation de mariage.

Usage :
  python tools/extract_frames.py [--project C:\\chemin\\2pets]
"""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageSequence

BG = (0x12, 0x0A, 0x1E, 255)
HERE = Path(__file__).resolve().parents[1]
OUT = HERE / "build" / "maquettes"


def frame(gif: Path, index: int, out: Path, size: int) -> None:
    im = Image.open(gif)
    frames = list(ImageSequence.Iterator(im))
    if not frames:
        raise SystemExit(f"aucune image dans {gif}")
    fr = frames[min(index, len(frames) - 1)].convert("RGBA")
    canvas = Image.new("RGBA", fr.size, BG)
    canvas.alpha_composite(fr)
    canvas.convert("RGB").resize((size, size), Image.LANCZOS).save(out)
    print(f"  {out.name}  ({len(frames)} images dans {gif.name}, taille {size})")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--project", default=r"C:\Herve\Download\esp32\2pets")
    args = ap.parse_args()
    src = Path(args.project) / "components" / "tamagoshi"
    if not (src / "pet.gif").exists():
        raise SystemExit(f"GIF introuvable : {src / 'pet.gif'}")
    OUT.mkdir(parents=True, exist_ok=True)
    frame(src / "pet.gif", 0, OUT / "pet0.png", 190)
    if (src / "marry.gif").exists():
        frame(src / "marry.gif", 8, OUT / "marry.png", 380)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
