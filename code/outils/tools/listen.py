"""
Ecoute le port serie sans toucher aux lignes de controle.

    python tools/listen.py COM5 sortie.log 30
    python tools/listen.py COM5 - 20          # affiche a l'ecran (panneau)

Contrairement a tools/capture.py, on force DTR et RTS a l'etat bas des
l'ouverture : sur cette carte (USB Serial/JTAG), les laisser actifs remet
la montre en mode telechargement et le firmware ne demarre pas.
"""
import sys
import time

import serial


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1

    port = sys.argv[1]
    out = sys.argv[2]
    duration = float(sys.argv[3]) if len(sys.argv) > 3 else 30.0

    ser = None
    deadline = time.time() + 10.0
    while ser is None and time.time() < deadline:
        try:
            ser = serial.Serial(port, 115200, timeout=0.5)
            # Des l'ouverture : DTR et RTS au repos, sinon la carte reste
            # en mode telechargement.
            ser.dtr = False
            ser.rts = False
            time.sleep(0.05)
            ser.reset_input_buffer()
        except Exception:
            ser = None
            time.sleep(0.2)

    if ser is None:
        print("port %s indisponible" % port)
        return 3

    print("ecoute de %s pendant %.0f s..." % (port, duration))
    t0 = time.time()
    if out == "-":
        # Affichage direct : le panneau lit la sortie du processus.
        while time.time() - t0 < duration:
            data = ser.read(4096)
            if data:
                sys.stdout.write(data.decode("utf-8", "replace"))
                sys.stdout.flush()
        ser.close()
        print("\n-- fin de l'ecoute --")
        return 0

    with open(out, "w", encoding="utf-8", errors="replace", newline="\n") as f:
        while time.time() - t0 < duration:
            data = ser.read(65536)
            if data:
                f.write(data.decode("utf-8", "replace"))
                f.flush()
    ser.close()
    print("ecrit %s" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
