from PIL import Image
from pathlib import Path

root = Path(r"C:\Herve\Download\esp32\2pets\snaps-v3")
for src, dst in [("snap-T1", "apercu-maki"), ("snap-PAGE1", "apercu-accueil")]:
    im = Image.open(root / (src + ".png")).convert("RGB")
    im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(root / (dst + ".png"))
    print(dst, im.width * 3, im.height * 3)
