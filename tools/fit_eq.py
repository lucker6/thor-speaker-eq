#!/usr/bin/env python3
"""Fit a small cascade of RBJ biquads to a JamesDSP GraphicEQ curve.

JamesDSP (ArbFIRGen.c, gainAtLogGrid) interpolates the GraphicEQ nodes linearly
in dB over ln(frequency) and holds the first/last node gain outside the node
range. It then builds an 8192-tap minimum-phase FIR. This script reproduces the
target magnitude and fits peaking/shelf biquads to it (magnitude in dB).
"""
import json
import sys

import numpy as np
from scipy.optimize import least_squares

FS = 48000.0
GEQ = ("70 -32; 110 -4.5; 120 -4; 200 -4; 300 -5; 444 -9; 600 -13.5; 700 -17; "
       "850 -17; 1200 -18.5; 1860 -20; 2800 -19.5; 3800 -21.5; 5000 -13; 7000 -6; "
       "9050 -0.5; 11000 0.5; 12000 -0.5; 16000 -3")


def parse(s):
    pts = [tuple(map(float, p.split())) for p in s.split(";") if p.strip()]
    pts.sort()
    return np.array([p[0] for p in pts]), np.array([p[1] for p in pts])


def target_db(f, nf, ng):
    out = np.empty_like(f)
    for i, x in enumerate(f):
        if x <= nf[0]:
            out[i] = ng[0]
        elif x > nf[-1]:
            out[i] = ng[-1]
        else:
            k = np.searchsorted(nf, x)          # nf[k-1] < x <= nf[k]
            t = (np.log(x) - np.log(nf[k - 1])) / (np.log(nf[k]) - np.log(nf[k - 1]))
            out[i] = ng[k - 1] + t * (ng[k] - ng[k - 1])
    return out


def rbj(kind, f0, q, gdb, fs=FS):
    a = 10 ** (gdb / 40)
    w = 2 * np.pi * f0 / fs
    cw, sw = np.cos(w), np.sin(w)
    al = sw / (2 * q)
    if kind == "peak":
        b = [1 + al * a, -2 * cw, 1 - al * a]
        aa = [1 + al / a, -2 * cw, 1 - al / a]
    elif kind == "lowshelf":
        sa = 2 * np.sqrt(a) * al
        b = [a * ((a + 1) - (a - 1) * cw + sa), 2 * a * ((a - 1) - (a + 1) * cw),
             a * ((a + 1) - (a - 1) * cw - sa)]
        aa = [(a + 1) + (a - 1) * cw + sa, -2 * ((a - 1) + (a + 1) * cw),
              (a + 1) + (a - 1) * cw - sa]
    elif kind == "highshelf":
        sa = 2 * np.sqrt(a) * al
        b = [a * ((a + 1) + (a - 1) * cw + sa), -2 * a * ((a - 1) + (a + 1) * cw),
             a * ((a + 1) + (a - 1) * cw - sa)]
        aa = [(a + 1) - (a - 1) * cw + sa, 2 * ((a - 1) - (a + 1) * cw),
              (a + 1) - (a - 1) * cw - sa]
    else:
        raise ValueError(kind)
    b, aa = np.array(b), np.array(aa)
    return b / aa[0], aa / aa[0]


def resp_db(sections, f, fs=FS):
    z = np.exp(-1j * 2 * np.pi * f / fs)
    h = np.ones_like(z)
    for kind, f0, q, g in sections:
        b, a = rbj(kind, f0, q, g, fs)
        h *= (b[0] + b[1] * z + b[2] * z * z) / (a[0] + a[1] * z + a[2] * z * z)
    return 20 * np.log10(np.abs(h))


def fit(kinds, init, f, tgt, w):
    # parameters per section: log(f0), log(q), gain
    x0 = []
    for f0, q, g in init:
        x0 += [np.log(f0), np.log(q), g]
    lo, hi = [], []
    for _ in kinds:
        lo += [np.log(20), np.log(0.3), -36]
        hi += [np.log(21000), np.log(8), 24]

    def unpack(x):
        return [(k, np.exp(x[3 * i]), np.exp(x[3 * i + 1]), x[3 * i + 2])
                for i, k in enumerate(kinds)]

    # small penalty on section gains keeps the cascade free of large opposing
    # boost/cut pairs (better float32 behaviour, no internal headroom issues)
    def res(x):
        return np.concatenate([w * (resp_db(unpack(x), f) - tgt), 0.15 * x[2::3]])

    r = least_squares(res, x0, bounds=(lo, hi), max_nfev=20000)
    return unpack(r.x)


def main():
    nf, ng = parse(GEQ)
    f = np.geomspace(20, 20000, 600)
    tgt = target_db(f, nf, ng)
    # weight: audible speaker range counts most; < 90 Hz only loosely (speaker
    # produces almost nothing there, target is a deep cut anyway)
    w = np.where(f < 90, 0.3, 1.0)
    kinds = ["lowshelf", "peak", "peak", "peak", "peak", "peak", "peak", "highshelf"]
    init = [(90, 0.7, -25), (250, 1.0, 3), (600, 1.0, -6), (1000, 0.8, -8),
            (2500, 0.8, -8), (4000, 1.5, -3), (11000, 1.5, 3), (12000, 0.7, 10)]
    best = None
    for n_extra in range(0, 4):
        k = kinds + ["peak"] * n_extra
        i0 = init + [(150 * (n_extra + 1), 1.0, 0.0)] * n_extra
        sec = fit(k, i0, f, tgt, w)
        err = resp_db(sec, f) - tgt
        band = (f >= 100) & (f <= 16000)
        stats = {"sections": len(sec), "max_abs_db_100_16k": float(np.max(np.abs(err[band]))),
                 "rms_db_100_16k": float(np.sqrt(np.mean(err[band] ** 2))),
                 "max_abs_db_20_20k": float(np.max(np.abs(err)))}
        print(json.dumps(stats))
        # smallest cascade within +-1.5 dB (100 Hz-16 kHz) and +-2 dB (20 Hz-20 kHz)
        if best is None or (best[1]["max_abs_db_20_20k"] > 2.0 or best[1]["max_abs_db_100_16k"] > 1.5):
            best = (sec, stats)
    sec, stats = best
    print("chosen:", json.dumps(stats))
    for k, f0, q, g in sec:
        print(f"  {k:9s} f0={f0:8.1f} Hz  Q={q:5.2f}  gain={g:+6.2f} dB")
    print("check points (target / fit):")
    pf = np.array([50, 70, 90, 110, 200, 444, 700, 1200, 1860, 3800, 5000, 7000, 9050, 11000, 16000, 19000.0])
    for x, t, y in zip(pf, target_db(pf, nf, ng), resp_db(sec, pf)):
        print(f"  {x:7.0f} Hz  {t:+6.1f}  {y:+6.1f}  ({y - t:+.1f})")
    json.dump([{"type": k, "f0": round(f0, 2), "q": round(q, 4), "gain_db": round(g, 3)}
               for k, f0, q, g in sec], open(sys.argv[1] if len(sys.argv) > 1 else "eq_fit.json", "w"), indent=1)


if __name__ == "__main__":
    main()
