#!/usr/bin/env python3
"""
2pets Studio -- panneau de reglage des deux montres.

    python studio/studio.py                  (ou double-clic sur 2pets-studio.cmd)
    python studio/studio.py --port 8100 --no-browser

Le serveur n'ecoute que sur 127.0.0.1. Il ne compile ni ne flashe lui-meme :
il appelle plugin/tamagoshi.ps1, qui est le seul endroit ou vivent les
commandes ESP-IDF et esptool. Le panneau se contente de montrer, d'ecrire la
fiche de la variante, puis de lancer la tache et d'afficher son journal.

Trois idees, reprises du studio du cadran :

  * a gauche, les deux montres ;
  * au centre, l'ecran tel que la montre le dessine (meme GIF, meme icone,
    memes positions que le firmware) ;
  * a droite, ce qu'on peut changer : le nom du compagnon, son GIF, l'icone
    du lanceur, le port.
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import assets  # noqa: E402  (apres le sys.path)

ROOT = assets.ROOT
UI = os.path.join(HERE, "ui")
PS1 = os.path.join(ROOT, "plugin", "tamagoshi.ps1")
DIST = os.path.join(ROOT, "dist")
UPLOADS = assets.UPLOADS

MAX_UPLOAD = 32 * 1024 * 1024
MAX_LINES = 4000
NO_WINDOW = 0x08000000 if os.name == "nt" else 0

# Apercus des animations d'action : route -> type connu par assets.py.
OVERLAY_ROUTES = {
    "/api/divorce.gif": "divorce",
    "/api/marry.gif": "marry",
    "/api/fight.gif": "fight",
}


# ------------------------------------------------------------------ #
# tache de fond (compilation, flash, application)                    #
# ------------------------------------------------------------------ #
class Runner:
    """Une seule tache a la fois : deux idf.py en parallele se marcheraient
    dessus dans le meme dossier build/."""

    def __init__(self):
        self.lock = threading.Lock()
        self.id = 0
        self.title = ""
        self.lines = []
        self.running = False
        self.code = None
        self.started = 0.0
        self.ended = 0.0
        self.proc = None

    # -- lecture ----------------------------------------------------
    def snapshot(self, since=0):
        with self.lock:
            lines = self.lines[max(0, int(since)):]
            total = len(self.lines)
            return {
                "id": self.id,
                "title": self.title,
                "running": self.running,
                "code": self.code,
                "total": total,
                "from": max(0, int(since)),
                "lines": lines,
                "elapsed": round((self.ended or time.time()) - self.started, 1) if self.started else 0,
            }

    # -- ecriture ---------------------------------------------------
    def _push(self, text):
        with self.lock:
            self.lines.append(text)
            if len(self.lines) > MAX_LINES:
                del self.lines[:len(self.lines) - MAX_LINES]

    def start(self, title, argv, cwd=None):
        with self.lock:
            if self.running:
                return None
            self.id += 1
            self.title = title
            self.lines = []
            self.running = True
            self.code = None
            self.started = time.time()
            self.ended = 0.0
            job_id = self.id
        threading.Thread(target=self._run, args=(argv, cwd or ROOT), daemon=True).start()
        return job_id

    def _run(self, argv, cwd):
        self._push("$ " + " ".join(argv[1:]))
        try:
            self.proc = subprocess.Popen(
                argv, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                # stdin ferme, et ce n'est pas un detail : lance par le plugin,
                # le studio recoit son stdin sous forme de tube (node le garde
                # ouvert). Le powershell enfant heritait de ce tube, et
                # export.ps1 d'ESP-IDF s'y bloquait : deux lignes, puis plus
                # rien, une horloge qui tourne et aucune compilation. Avec
                # DEVNULL, la meme commande va au bout en 7 s.
                stdin=subprocess.DEVNULL,
                universal_newlines=True, encoding="utf-8", errors="replace",
                bufsize=1, creationflags=NO_WINDOW)
        except Exception as exc:                      # noqa: BLE001
            self._push("[erreur] %s" % exc)
            self._finish(-1)
            return
        try:
            for line in self.proc.stdout:
                self._push(line.rstrip("\r\n"))
        finally:
            code = self.proc.wait()
        self._finish(code)

    def _finish(self, code):
        with self.lock:
            self.running = False
            self.code = code
            self.ended = time.time()
            ok = code == 0
            verdict = "termine" if ok else "echec (code %s)" % code
        self._push("-- %s --" % verdict)


RUN = Runner()


def ps_argv(*args):
    """powershell 5.1 est toujours la ; pwsh 7 accepte les memes scripts."""
    exe = shutil.which("powershell.exe") or shutil.which("pwsh") or "powershell"
    return [exe, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", PS1, *args]


# ------------------------------------------------------------------ #
# etat                                                               #
# ------------------------------------------------------------------ #
def header_state():
    """Ce que le firmware a REELLEMENT dans le ventre (tama_variant.h)."""
    path = os.path.join(ROOT, "components", "tamagoshi", "include", "tama_variant.h")
    out = {"variant": "", "pet": ""}
    if not os.path.isfile(path):
        return out
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            for line in f:
                m = re.match(r'\s*#define\s+TAMA_VARIANT_NAME\s+"([^"]*)"', line)
                if m:
                    out["variant"] = m.group(1)
                m = re.match(r'\s*#define\s+TAMA_DEFAULT_PET_NAME\s+"([^"]*)"', line)
                if m:
                    out["pet"] = m.group(1)
    except OSError:
        pass
    return out


def _sha(path):
    """Empreinte d'un fichier, sans le charger en memoire."""
    if not path:
        return ""
    try:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        return h.hexdigest()
    except OSError:
        return "absent"


def _clean_pet(name):
    return re.sub(r'["\\]', "", name or "").strip()


# Sources dont un changement doit rendre le binaire perime (meme liste que
# plugin/tamagoshi.ps1) : les empreintes de la fiche ne couvrent que les GIF,
# l'icone et le nom, pas le code.
SOURCE_FILES = ("tamagoshi_app.cpp", "tamagoshi_app.hpp", "tama_ble.c",
                "tama_ble.h", "tama_core.c", "tama_msg.c", "tama_codec.c",
                "tama_store.c", "CMakeLists.txt")


def _newer_source(bin_path):
    """Nom de la premiere source plus recente que le binaire, ou None."""
    try:
        when = os.path.getmtime(bin_path)
    except OSError:
        return None
    for name in SOURCE_FILES:
        try:
            if os.path.getmtime(os.path.join(assets.COMP, name)) > when:
                return name
        except OSError:
            continue
    return None


def dist_state(name, v=None):
    bin_path = os.path.join(DIST, name, "montre.bin")
    if not os.path.isfile(bin_path):
        return {"built": False}
    st = os.stat(bin_path)
    out = {
        "built": True,
        "mb": round(st.st_size / (1024 * 1024), 2),
        "when": time.strftime("%d/%m %H:%M", time.localtime(st.st_mtime)),
        "path": bin_path,
        "stale": False,
        "staleReason": "",
    }

    # Le binaire connait-il la fiche actuelle ? Sans cette comparaison, on peut
    # flasher un binaire d'hier sur une montre dont on vient de choisir le GIF :
    # la montre affiche alors l'ancien compagnon (ou celui par defaut).
    stamp_path = os.path.join(DIST, name, "build.json")
    if os.path.isfile(stamp_path):
        try:
            with open(stamp_path, "r", encoding="utf-8-sig") as f:
                stamp = json.load(f)
        except (OSError, ValueError):
            stamp = {}
        raisons = []
        if stamp.get("BinSha256") and stamp["BinSha256"] != _sha(bin_path):
            raisons.append("le binaire a été remplacé")
        newer = _newer_source(bin_path)
        if newer:
            raisons.append("le code a changé depuis la compilation (%s)" % newer)
        if v is not None:
            if stamp.get("Gif") != _sha(v.get("Gif")):
                raisons.append("le GIF a changé")
            if stamp.get("Icon") != _sha(v.get("Icon")):
                raisons.append("l'icône a changé")
            if stamp.get("Divorce") != _sha(v.get("Divorce")):
                raisons.append("l'animation de divorce a changé")
            if stamp.get("Marry") != _sha(v.get("Marry")):
                raisons.append("l'animation de mariage a changé")
            if stamp.get("Fight") != _sha(v.get("Fight")):
                raisons.append("l'animation de combat a changé")
            if (stamp.get("PetName") or "") != _clean_pet(v.get("PetName")):
                raisons.append("le nom a changé")
        out["builtAt"] = stamp.get("Built") or ""
        out["stale"] = bool(raisons)
        out["staleReason"] = ", ".join(raisons)
    return out


def variant_state(name):
    v = assets.read_variant(name) or dict(assets.DEFAULT_VARIANT, Name=name)
    gif_src = assets.pet_source(v)
    icon_src = assets.icon_source(v)
    div_src = assets.overlay_source("divorce", v)
    mar_src = assets.overlay_source("marry", v)
    fig_src = assets.overlay_source("fight", v)
    return {
        "name": name,
        "petName": v.get("PetName", ""),
        "gif": v.get("Gif", ""),
        "icon": v.get("Icon", ""),
        "divorce": v.get("Divorce", ""),
        "marry": v.get("Marry", ""),
        "fight": v.get("Fight", ""),
        "port": v.get("Port", ""),
        "gifName": os.path.basename(gif_src) if gif_src else "",
        "iconName": os.path.basename(icon_src) if icon_src else "dessin par defaut",
        "divorceName": os.path.basename(div_src) if div_src else "",
        "marryName": os.path.basename(mar_src) if mar_src else "",
        "fightName": os.path.basename(fig_src) if fig_src else "",
        "gifExists": bool(gif_src),
        "iconExists": bool(icon_src),
        "divorceExists": bool(v.get("Divorce")),
        "marryExists": bool(v.get("Marry")),
        "fightExists": bool(v.get("Fight")),
        "dist": dist_state(name, v),
    }


def state():
    names = assets.variant_names()
    return {
        "root": ROOT,
        "variants": [variant_state(n) for n in names],
        "ports": assets.serial_ports(),
        "header": header_state(),
        "job": RUN.snapshot(10 ** 9),   # juste de quoi savoir si ca tourne
        "sizes": {"pet": assets.PET_SIZE, "icon": assets.ICON_SIZE},
    }


# ------------------------------------------------------------------ #
# HTTP                                                               #
# ------------------------------------------------------------------ #
class Handler(BaseHTTPRequestHandler):
    server_version = "2pets-studio"
    protocol_version = "HTTP/1.1"

    # -- bas niveau -------------------------------------------------
    def log_message(self, fmt, *args):        # silence : le journal du studio suffit
        pass

    def _send(self, code, body=b"", ctype="application/json; charset=utf-8", extra=None):
        if isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def _json(self, obj, code=200):
        self._send(code, json.dumps(obj, ensure_ascii=False), "application/json; charset=utf-8")

    def _err(self, code, message):
        self._json({"ok": False, "error": message}, code)

    def _file(self, path, ctype):
        try:
            with open(path, "rb") as f:
                data = f.read()
        except OSError:
            self._err(404, "fichier introuvable")
            return
        self._send(200, data, ctype)

    def _body(self):
        try:
            length = int(self.headers.get("Content-Length") or 0)
        except ValueError:
            length = 0
        if length <= 0:
            return b""
        if length > MAX_UPLOAD:
            raise ValueError("fichier trop gros (max %d Mo)" % (MAX_UPLOAD // (1024 * 1024)))
        return self.rfile.read(length)

    def _json_body(self):
        raw = self._body()
        if not raw:
            return {}
        try:
            data = json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise ValueError("corps JSON invalide : %s" % exc)
        return data if isinstance(data, dict) else {}

    # -- routage ----------------------------------------------------
    def do_GET(self):
        url = urlparse(self.path)
        q = parse_qs(url.query)
        path = url.path

        if path in ("/", "/index.html"):
            self._file(os.path.join(UI, "index.html"), "text/html; charset=utf-8")
            return
        if path.startswith("/ui/"):
            name = os.path.basename(path[4:])
            ext = os.path.splitext(name)[1].lower()
            ctype = {".css": "text/css; charset=utf-8",
                     ".js": "application/javascript; charset=utf-8",
                     ".svg": "image/svg+xml",
                     ".png": "image/png",
                     ".ico": "image/x-icon"}.get(ext, "application/octet-stream")
            self._file(os.path.join(UI, name), ctype)
            return

        if path == "/api/state":
            self._json(state())
            return

        if path == "/api/job":
            since = int((q.get("since") or ["0"])[0] or 0)
            self._json(RUN.snapshot(since))
            return

        if path in OVERLAY_ROUTES or path in ("/api/pet.gif", "/api/icon.png"):
            name = (q.get("variant") or ["montre1"])[0]
            v = assets.read_variant(name) or dict(assets.DEFAULT_VARIANT, Name=name)
            try:
                if path in OVERLAY_ROUTES:
                    file_path, _ = assets.overlay_preview(OVERLAY_ROUTES[path], name, v)
                    ctype = "image/gif"
                elif path.endswith(".gif"):
                    file_path, _ = assets.pet_preview(name, v)
                    ctype = "image/gif"
                else:
                    file_path = assets.icon_preview(name, v)
                    ctype = "image/png"
            except Exception as exc:              # noqa: BLE001
                self._err(500, str(exc))
                return
            if not file_path:
                self._err(404, "aucun apercu")
                return
            self._file(file_path, ctype)
            return

        self._err(404, "route inconnue : %s" % path)

    def do_POST(self):
        url = urlparse(self.path)
        q = parse_qs(url.query)
        path = url.path
        try:
            if path == "/api/upload":
                self._upload(q)
                return

            data = self._json_body()

            if path == "/api/save":
                self._save(data)
                return
            if path == "/api/apply":
                self._apply(data)
                return
            if path == "/api/build":
                self._build(data)
                return
            if path == "/api/flash":
                self._flash(data)
                return
            if path == "/api/reset":
                self._reset(data)
                return
            if path == "/api/open":
                self._open(data)
                return
            if path == "/api/journal":
                self._journal(data)
                return
        except ValueError as exc:
            self._err(400, str(exc))
            return
        except Exception as exc:                  # noqa: BLE001
            self._err(500, str(exc))
            return

        self._err(404, "route inconnue : %s" % path)

    do_HEAD = do_GET

    # -- actions ----------------------------------------------------
    def _variant_name(self, data):
        name = str(data.get("variant") or "montre1").strip()
        if not re.match(r"^[A-Za-z0-9_-]{1,32}$", name):
            raise ValueError("nom de variante invalide : %s" % name)
        return name

    def _check_file(self, p, label):
        p = (p or "").strip().strip('"')
        if not p:
            return ""
        if not os.path.isfile(p):
            raise ValueError("%s introuvable : %s" % (label, p))
        return os.path.abspath(p)

    def _save_variant(self, data):
        name = self._variant_name(data)
        v = assets.read_variant(name) or dict(assets.DEFAULT_VARIANT, Name=name)
        v["Name"] = name
        if "petName" in data:
            v["PetName"] = str(data.get("petName") or "").strip()[:24]
        if "gif" in data:
            v["Gif"] = self._check_file(data.get("gif"), "GIF")
        if "icon" in data:
            v["Icon"] = self._check_file(data.get("icon"), "icone")
        if "divorce" in data:
            v["Divorce"] = self._check_file(data.get("divorce"), "GIF de divorce")
        if "marry" in data:
            v["Marry"] = self._check_file(data.get("marry"), "GIF de mariage")
        if "fight" in data:
            v["Fight"] = self._check_file(data.get("fight"), "GIF de combat")
        if "port" in data:
            v["Port"] = str(data.get("port") or "").strip()
        assets.write_variant(v)
        return v

    def _save(self, data):
        """Fiche seule : rien n'est encore ecrit dans le firmware."""
        v = self._save_variant(data)
        self._json({"ok": True, "variant": variant_state(v["Name"])})

    def _apply(self, data):
        v = self._save_variant(data)
        job = RUN.start("appliquer %s" % v["Name"],
                        ps_argv("-Action", "apply", "-Variant", v["Name"]))
        self._json({"ok": True, "job": job, "variant": v["Name"]})

    def _build(self, data):
        clefs = ("gif", "icon", "divorce", "marry", "fight", "petName", "port")
        v = self._save_variant(data) if any(k in data for k in clefs) else None
        name = self._variant_name(data)
        job = RUN.start("compiler %s" % name,
                        ps_argv("-Action", "build", "-Variant", name))
        if job is None:
            self._err(409, "une tache est deja en cours")
            return
        self._json({"ok": True, "job": job, "variant": name,
                    "saved": bool(v)})

    def _flash(self, data):
        name = self._variant_name(data)
        port = str(data.get("port") or "").strip()
        if not port:
            raise ValueError("choisis un port serie")
        if not dist_state(name)["built"]:
            raise ValueError("compile d'abord %s" % name)
        self._save_variant({"variant": name, "port": port})
        job = RUN.start("flasher %s sur %s" % (name, port),
                        ps_argv("-Action", "flash", "-Variant", name, "-Port", port))
        if job is None:
            self._err(409, "une tache est deja en cours")
            return
        self._json({"ok": True, "job": job, "variant": name, "port": port})

    def _reset(self, data):
        port = str(data.get("port") or "").strip()
        if not port:
            raise ValueError("choisis un port serie")
        if not data.get("confirm"):
            raise ValueError("effacement non confirme")
        job = RUN.start("effacer la memoire sur %s" % port,
                        ps_argv("-Action", "reset", "-Port", port))
        if job is None:
            self._err(409, "une tache est deja en cours")
            return
        self._json({"ok": True, "job": job, "port": port})

    def _open(self, data):
        name = self._variant_name(data)
        target = os.path.join(DIST, name)
        if not os.path.isdir(target):
            target = ROOT
        if os.name == "nt":
            os.startfile(target)                   # noqa: S606
        self._json({"ok": True, "path": target})

    def _journal(self, data):
        """Lit le port serie 25 s et l'affiche dans le journal du panneau.

        C'est ce que la montre raconte pendant un mariage ou un combat :
        « recu MARRY_REQ », « envoi MARRY_ACK », « on renoue »... Le seul moyen
        de savoir de quel cote une reponse se perd.
        """
        name = self._variant_name(data)
        v = assets.read_variant(name) or dict(assets.DEFAULT_VARIANT, Name=name)
        port = str(data.get("port") or v.get("Port") or "").strip()
        ports = assets.serial_ports()
        if not port:
            raise ValueError("aucun port pour %s" % name)
        if ports and port not in ports:
            raise ValueError("%s n'est pas branche (ports : %s)" % (port, ", ".join(ports)))
        listener = os.path.join(ROOT, "tools", "listen.py")
        if not os.path.isfile(listener):
            raise ValueError("tools/listen.py introuvable")
        job = RUN.start("journal %s" % port,
                        [sys.executable, listener, port, "-", "25"])
        if job is None:
            self._err(409, "une tache est deja en cours")
            return
        self._json({"ok": True, "job": job, "port": port})

    def _upload(self, q):
        kind = (q.get("kind") or ["gif"])[0]
        name = (q.get("name") or ["fichier"])[0]
        name = re.sub(r"[^A-Za-z0-9._-]", "_", os.path.basename(name))[:80] or "fichier"
        ext = os.path.splitext(name)[1].lower()
        allowed = {".gif", ".png", ".jpg", ".jpeg", ".webp", ".bmp"} if kind == "icon" \
            else {".gif", ".png", ".jpg", ".jpeg", ".webp", ".bmp"}
        if ext not in allowed:
            raise ValueError("format refuse : %s" % (ext or "sans extension"))
        raw = self._body()
        if not raw:
            raise ValueError("fichier vide")
        os.makedirs(UPLOADS, exist_ok=True)
        stamp = time.strftime("%Y%m%d-%H%M%S")
        dest = os.path.join(UPLOADS, "%s-%s" % (stamp, name))
        with open(dest, "wb") as f:
            f.write(raw)

        # Le fichier choisi entre tout de suite dans la fiche : l'apercu se met
        # a jour sans compiler, et « Ecrire dans le firmware » n'a plus qu'a
        # regenerer les sources C.
        patch = {"variant": (q.get("variant") or ["montre1"])[0]}
        # « gif » = compagnon, « icon » = tuile du lanceur, le reste = une
        # animation d'action (divorce, mariage, combat).
        patch[{"icon": "icon", "divorce": "divorce", "marry": "marry",
               "fight": "fight"}.get(kind, "gif")] = os.path.abspath(dest)
        saved = self._save_variant(patch)

        self._json({"ok": True, "path": os.path.abspath(dest), "name": name,
                    "bytes": len(raw), "variant": saved["Name"]})


# ------------------------------------------------------------------ #
# demarrage                                                          #
# ------------------------------------------------------------------ #
def main(argv):
    port = 8099
    open_browser = True
    watch_stdin = False
    for i, a in enumerate(argv):
        if a == "--port" and i + 1 < len(argv):
            port = int(argv[i + 1])
        elif a == "--no-browser":
            open_browser = False
        elif a == "--watch-stdin":
            watch_stdin = True

    if not os.path.isfile(PS1):
        print("attention : %s est absent" % PS1, file=sys.stderr)
    if not os.path.isdir(UI):
        print("attention : %s est absent" % UI, file=sys.stderr)

    if watch_stdin:
        # Lance par le harnais : si le parent meurt (fermeture, plantage), le
        # tube se ferme et ce processus s'arrete avec lui. Sans cela, un
        # studio orphelin garde son port et personne ne le voit.
        def _reap():
            try:
                sys.stdin.buffer.read(1)
            except Exception:            # noqa: BLE001
                pass
            os._exit(0)

        threading.Thread(target=_reap, daemon=True).start()

    httpd = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    httpd.daemon_threads = True
    url = "http://127.0.0.1:%d/" % port
    print("2pets studio : %s" % url)
    print("projet       : %s" % ROOT)
    print("Ctrl+C pour arreter.")
    if open_browser:
        threading.Timer(0.4, lambda: webbrowser.open(url)).start()
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\narrete.")
    finally:
        httpd.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
