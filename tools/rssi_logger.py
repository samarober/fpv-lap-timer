#!/usr/bin/env python3
"""Graba el RSSI que vuelca el firmware por puerto serie a un CSV.

Flashea el entorno de log:   pio run -e standalone_rssilog -t upload
Graba unas pasadas:          python tools/rssi_logger.py /dev/ttyUSB0 -o pasadas.csv
Grafica:                     python tools/plot_rssi.py pasadas.csv --enter 1500 --exit 1350

    pip install pyserial
"""
import argparse
import sys

import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", help="p.ej. /dev/ttyUSB0 o COM5")
    ap.add_argument("-o", "--out", default="rssi_log.csv")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    args = ap.parse_args()

    n = 0
    with serial.Serial(args.port, args.baud, timeout=1) as ser, open(args.out, "w") as f:
        f.write("ms,raw,filtered\n")
        print(f"Grabando en {args.out}… Ctrl+C para parar")
        try:
            while True:
                line = ser.readline().decode(errors="ignore").strip()
                parts = line.split(",")
                # Sólo líneas "ms,raw,filtrado"; los eventos JSON de vuelta se muestran
                if len(parts) == 3 and all(p.isdigit() for p in parts):
                    f.write(line + "\n")
                    n += 1
                elif line:
                    print(line)
        except KeyboardInterrupt:
            pass
    print(f"\n{n} muestras guardadas", file=sys.stderr)


if __name__ == "__main__":
    main()
