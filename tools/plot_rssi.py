#!/usr/bin/env python3
"""Gráfica de RSSI (raw + filtrado) con los umbrales del detector.

    pip install matplotlib
    python tools/plot_rssi.py pasadas.csv --enter 1500 --exit 1350 -o docs/images/rssi-pass.png
"""
import argparse
import csv

import matplotlib.pyplot as plt


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv")
    ap.add_argument("--enter", type=int)
    ap.add_argument("--exit", type=int)
    ap.add_argument("-o", "--out", help="guardar PNG en vez de mostrar")
    args = ap.parse_args()

    t, raw, filt = [], [], []
    with open(args.csv) as f:
        for row in csv.DictReader(f):
            t.append(int(row["ms"]) / 1000)
            raw.append(int(row["raw"]))
            filt.append(int(row["filtered"]))
    t0 = t[0]
    t = [x - t0 for x in t]

    fig, ax = plt.subplots(figsize=(10, 4))
    ax.plot(t, raw, color="#94a3b8", linewidth=0.6, alpha=0.6, label="RSSI raw (ADC)")
    ax.plot(t, filt, color="#0284c7", linewidth=1.8, label="Media móvil")
    if args.enter:
        ax.axhline(args.enter, color="#059669", linestyle="--", label=f"Entrada ({args.enter})")
    if args.exit:
        ax.axhline(args.exit, color="#dc2626", linestyle="--", label=f"Salida ({args.exit})")
    ax.set_xlabel("Tiempo (s)")
    ax.set_ylabel("ADC (0–4095)")
    ax.legend(loc="upper right")
    ax.grid(alpha=0.3)
    fig.tight_layout()
    if args.out:
        fig.savefig(args.out, dpi=150)
    else:
        plt.show()


if __name__ == "__main__":
    main()
