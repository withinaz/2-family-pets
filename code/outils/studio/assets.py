#!/usr/bin/env python3
"""
2pets Studio -- apercus et variantes.

Le studio ne redessine rien a sa facon : il appelle les MEMES outils que le
firmware (components/tamagoshi/tools/pet_gif.py et tama_icon.py). Le GIF
affiche dans le panneau est donc exactement celui que la montre joue, image
pour image, et l'icone exactement celle du lanceur.

    python studio/assets.py              # (re)genere les apercus des deux variantes
    python studio/assets.py montre2      # une seule variante

Les apercus vont dans studio/.cache/ (jetable).
"""
import importlib.util
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
COMP = os.path.join(ROOT, "components", "tamagoshi")
TOOLS = os.path.join(COMP, "tools")
CACHE = os.path.join(HERE, ".cache")
VARIANTS = os.path.join(ROOT, "plugin", "variants")
UPLOADS = os.path.join(HERE, "uploads")

PET_SIZE = 190      # impose par pet_gif.py : la taille du compagnon a l'ecran
ICON_SIZE = 150     # impose par tama_icon.py : la tuile du lanceur

DEFAULT_VARIANT = {"Name": "", "Gif": "", "Icon": "", "Divorce": "",
                   "Marry": "", "Fight": "", "PetName": "", "Port": ""}

# Animations d'action : type -> (champ de la fiche, GIF du projet).
OVERLAYS = {
    "divorce": ("Divorce", "divorce.gif"),
    "marry": ("Marry", "marry.gif"),
    "fight": ("Fight", "fight.gif"),
}


# ------------------------------------------------------------------ #
# outils du firmware                                                 #
# ------------------------------------------------------------------ #
_modules = {}


def _tool(filename):
    """Charge tools/<filename> sans passer par un import de paquet."""
    if filename in _modules:
        return _modules[filename]
    path = os.path.join(TOOLS, filename)
    if not os.path.isfile(path):
        raise RuntimeError("outil introuvable : %s" % path)
    name = "tama_" + os.path.splitext(filename)[0]
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    _modules[filename] = mod
    return mod


def pet_tool():
    return _tool("pet_gif.py")


def icon_tool():
    return _tool("tama_icon.py")


# ------------------------------------------------------------------ #
# variantes                                                          #
# ------------------------------------------------------------------ #
def variant_path(name):
    return os.path.join(VARIANTS, "%s.json" % name)


def read_variant(name):
    """Lit plugin/variants/<name>.json ; renvoie None s'il n'existe pas.

    utf-8-sig : les fichiers ecrits par PowerShell 5.1 portent un BOM.
    """
    path = variant_path(name)
    if not os.path.isfile(path):
        return None
    import json
    try:
        with open(path, "r", encoding="utf-8-sig") as f:
            data = json.load(f)
    except Exception:
        return None
    out = dict(DEFAULT_VARIANT)
    for key in out:
        if key in data and data[key] is not None:
            out[key] = data[key]
    out["Name"] = name
    return out


def write_variant(v):
    """Ecrit la fiche. BOM volontaire : PowerShell la relira sans se tromper."""
    import json
    os.makedirs(VARIANTS, exist_ok=True)
    payload = {k: (v.get(k, "") or "") for k in
               ("Name", "Gif", "Icon", "Divorce", "Marry", "Fight", "PetName", "Port")}
    payload["Name"] = v.get("Name") or "montre1"
    with open(variant_path(payload["Name"]), "w", encoding="utf-8-sig", newline="\n") as f:
        json.dump(payload, f, indent=2, ensure_ascii=False)
        f.write("\n")
    return payload


def variant_names():
    """montre1 et montre2 toujours presents : ce sont les deux montres du jeu."""
    names = ["montre1", "montre2"]
    if os.path.isdir(VARIANTS):
        for f in sorted(os.listdir(VARIANTS)):
            if f.lower().endswith(".json"):
                n = f[:-5]
                if n not in names:
                    names.append(n)
    return names


# ------------------------------------------------------------------ #
# apercus                                                            #
# ------------------------------------------------------------------ #
def _stamp(path):
    st = os.stat(path)
    return "%x-%x" % (int(st.st_mtime), st.st_size)


def _prune(prefix, keep):
    """Un seul apercu par variante : les autres sont des versions perimees."""
    if not os.path.isdir(CACHE):
        return
    for f in os.listdir(CACHE):
        full = os.path.join(CACHE, f)
        if f.startswith(prefix) and full != keep:
            try:
                os.remove(full)
            except OSError:
                pass


def pet_source(v):
    """GIF de reference : celui de la fiche, sinon celui du projet."""
    for cand in (v.get("Gif"), os.path.join(COMP, "pet.gif")):
        if cand and os.path.isfile(cand):
            return cand
    return None


def icon_source(v):
    """Image de reference : celle de la fiche, sinon le dessin par defaut."""
    cand = v.get("Icon")
    if cand and os.path.isfile(cand):
        return cand
    return None


def overlay_source(kind, v):
    """GIF d'une animation d'action : celui de la fiche, sinon celui du projet."""
    field, default = OVERLAYS[kind]
    for cand in (v.get(field), os.path.join(COMP, default)):
        if cand and os.path.isfile(cand):
            return cand
    return None


def overlay_preview(kind, name, v):
    """Comme le compagnon : 190x190, 60 ms, aplati sur le fond du theme."""
    src = overlay_source(kind, v)
    if not src:
        return None, 0
    os.makedirs(CACHE, exist_ok=True)
    dst = os.path.join(CACHE, "%s-%s-%s.gif" % (name, kind, _stamp(src)))
    frames = 0
    if not os.path.isfile(dst):
        frames = pet_tool().normalise(src, dst, PET_SIZE)
        _prune("%s-%s-" % (name, kind), dst)
    else:
        frames = _gif_frames(dst)
    return dst, frames


def divorce_source(v):
    """GIF de divorce : celui de la fiche, sinon l'animation du projet."""
    return overlay_source("divorce", v)


def divorce_preview(name, v):
    return overlay_preview("divorce", name, v)


def pet_preview(name, v):
    """Normalise le GIF (190x190, 60 ms, aplati sur le fond) et le met en cache."""
    src = pet_source(v)
    if not src:
        return None, 0
    os.makedirs(CACHE, exist_ok=True)
    dst = os.path.join(CACHE, "%s-pet-%s.gif" % (name, _stamp(src)))
    frames = 0
    if not os.path.isfile(dst):
        frames = pet_tool().normalise(src, dst, PET_SIZE)
        _prune("%s-pet-" % name, dst)
    else:
        frames = _gif_frames(dst)
    return dst, frames


def _gif_frames(path):
    try:
        im = Image.open(path)
        return getattr(im, "n_frames", 1)
    except Exception:
        return 0


def icon_preview(name, v):
    """Fabrique l'icone 150x150 (celle du lanceur) et la met en cache."""
    src = icon_source(v)
    key = _stamp(src) if src else "defaut"
    os.makedirs(CACHE, exist_ok=True)
    dst = os.path.join(CACHE, "%s-icon-%s.png" % (name, key))
    if not os.path.isfile(dst):
        tool = icon_tool()
        img = tool.load_icon(src) if src else tool.build()
        img.save(dst)
        _prune("%s-icon-" % name, dst)
    return dst


# ------------------------------------------------------------------ #
# ports serie                                                        #
# ------------------------------------------------------------------ #
def serial_ports():
    """Ports COM presents, sans lancer de sous-processus (registre Windows)."""
    if os.name != "nt":
        return []
    try:
        import winreg
        key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                             r"HARDWARE\DEVICEMAP\SERIALCOMM")
    except OSError:
        return []
    out = []
    try:
        i = 0
        while True:
            try:
                _, value, _ = winreg.EnumValue(key, i)
            except OSError:
                break
            out.append(value)
            i += 1
    finally:
        key.Close()
    return sorted(set(out))


# ------------------------------------------------------------------ #
# ligne de commande                                                  #
# ------------------------------------------------------------------ #
def main(argv):
    names = [argv[1]] if len(argv) > 1 else variant_names()
    for name in names:
        v = read_variant(name) or dict(DEFAULT_VARIANT, Name=name)
        gif, frames = pet_preview(name, v)
        icon = icon_preview(name, v)
        print("%-8s compagnon : %s (%d images)" % (
            name, os.path.basename(gif) if gif else "aucun", frames))
        print("%-8s icone     : %s" % ("", os.path.basename(icon) if icon else "aucune"))
        for kind in ("divorce", "marry", "fight"):
            g, n = overlay_preview(kind, name, v)
            print("%-8s %-9s: %s (%d images)" % (
                "", kind, os.path.basename(g) if g else "aucune", n))
    print("cache :", CACHE)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
