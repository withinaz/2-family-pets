"""Lecture brute d'un port serie : sniff.py <port> <secondes> [reset]

Sans « reset », le port est ouvert sans toucher DTR/RTS : on voit ce que la
montre imprime dans son etat courant. Avec « reset », on tire DTR/RTS avec la
sequence qui remet l'ESP32 en marche, pour lire le demarrage complet.
"""
import sys
import time

import serial

port = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 8.0
do_reset = len(sys.argv) > 3 and sys.argv[3] == "reset"

s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.2
if not do_reset:
    s.dtr = False
    s.rts = False
s.open()

if do_reset:
    s.dtr = False
    s.rts = True
    time.sleep(0.12)
    s.rts = False
    time.sleep(0.12)

t0 = time.time()
buf = b""
while time.time() - t0 < secs:
    chunk = s.read(4096)
    if chunk:
        buf += chunk
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            print("%6.2f %s" % (time.time() - t0, line.decode("utf-8", "replace").rstrip()),
                  flush=True)
s.close()
if buf:
    print("%6.2f %s" % (time.time() - t0, buf.decode("utf-8", "replace").rstrip()))
