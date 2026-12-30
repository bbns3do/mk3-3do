"""v228: the 15 colours a 4-bit frame keeps, chosen by perceived difference (first written for Sheeva, v227)."""
import numpy as np
_c = {}


def lab(v):
    """RGB555 -> CIELAB (D65), the hue axes at 1.5: small areas of a hue of their own must not end up as skin or cloth"""
    if v in _c: return _c[v]
    c = np.array([v & 31, v >> 5 & 31, v >> 10 & 31], float) / 31; c = np.where(c > .04045, ((c + .055) / 1.055) ** 2.4, c / 12.92)
    x = np.array([[.4124, .3576, .1805], [.2126, .7152, .0722], [.0193, .1192, .9505]]) @ c / [.9505, 1, 1.089]
    f = np.where(x > .008856, np.cbrt(x), 7.787 * x + 16 / 116); _c[v] = np.array([116 * f[1] - 16, 750 * (f[0] - f[1]), 300 * (f[1] - f[2])]); return _c[v]


def pick(cnt, rep, P, keep=15):
    """the `keep` of the frame's colours (or all) with the least sum of count x distance^3 over the palettes, and each
    colour's stand-in: medoids by greedy start and best swaps. The cube keeps small but distinct areas."""
    used = sorted(cnt)
    if len(used) <= keep: return used, {i: i for i in used}
    L = [np.array([lab(p[rep[i]] if rep[i] < len(p) else 0) for i in used]) for p in P]
    D = sum((((l[:, None] - l[None]) ** 2).sum(2)) ** 1.5 for l in L); W = np.array([cnt[i] for i in used], float)[:, None] * D
    zero = np.array([[(p[rep[i]] if rep[i] < len(p) else 0) == 0 for p in P] for i in used])
    W[(zero[:, None] != zero[None]).any(2)] = 1e15
    sel = []; best = np.full(len(used), 1e18)
    for _ in range(keep):
        j = int(np.minimum(best[:, None], W).sum(0).argmin()); sel.append(j); best = np.minimum(best, W[:, j])
    while True:
        cur = W[:, sel].min(1).sum(); g = (cur - 1e-6, None)
        for a in range(keep):
            rest = W[:, sel[:a] + sel[a + 1:]].min(1); c = np.minimum(rest[:, None], W).sum(0); j = int(c.argmin())
            if c[j] < g[0]: g = (c[j], (a, j))
        if g[1] is None: break
        sel[g[1][0]] = g[1][1]
    m = {i: used[sel[int(W[k, sel].argmin())]] for k, i in enumerate(used)}
    return sorted((used[j] for j in sel), key=lambda i: (-cnt[i], i)), m
