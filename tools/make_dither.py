#!/usr/bin/env python3
"""Ecrit Dither.h : trame de bruit bleu 64 x 64 (void and cluster), pour poser les degrades du fond sans paliers visibles."""
import numpy as np, sys
N = 64; rng = np.random.default_rng(36)
d = np.minimum(np.arange(N), N - np.arange(N)); G = np.exp(-(d[:, None] ** 2 + d[None, :] ** 2) / (2 * 1.9 ** 2))
roll = lambda p: np.roll(np.roll(G, p // N, 0), p % N, 1)
def energy(b): return sum((roll(p) for p in np.flatnonzero(b)), np.zeros((N, N)))
b = np.zeros(N * N, bool); b[rng.choice(N * N, N * N // 10, replace=False)] = True; e = energy(b)
while True:                                                     # motif de depart regulier
    c = np.where(b, e.ravel(), -1e9).argmax(); b[c] = False; e = e - roll(c)
    v = np.where(b, 1e9, e.ravel()).argmin(); b[v] = True; e = e + roll(v)
    if v == c: break
rank = np.zeros(N * N, int); n0 = int(b.sum()); b2, e2 = b.copy(), e.copy()
for r in range(n0 - 1, -1, -1):
    c = np.where(b2, e2.ravel(), -1e9).argmax(); b2[c] = False; e2 = e2 - roll(c); rank[c] = r
for r in range(n0, N * N):
    v = np.where(b, 1e9, e.ravel()).argmin(); b[v] = True; e = e + roll(v); rank[v] = r
t = (rank * 256 // (N * N)).reshape(N, N)
with open(sys.argv[1] if len(sys.argv) > 1 else 'Dither.h', 'w') as f:
    f.write('#pragma once\n// trame de bruit bleu 64 x 64, ecrite par tools/make_dither.py\nnamespace facade\n{\n    inline const unsigned char ditherTile[64][64] = {\n')
    for r in t: f.write('        { ' + ','.join(map(str, r)) + ' },\n')
    f.write('    };\n}\n')
