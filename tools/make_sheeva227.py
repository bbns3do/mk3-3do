#!/usr/bin/env python3
"""v227: Sheeva's fight frames, from the Win95 images (tools/rawframes227.py) to 15 colours a frame.

- not from build_assets/SHEEVA: folding her 50-63 colours to 31 by RGB distance had turned 77% of her red
  costume's pixels brown.

- each frame's colours are chosen in the palettes it is drawn with: her two suits; BLUPAL_P for the frames whose
  own header names it. (The v63 bank averaged both suits, BLUPAL_P and SMLXPLD_P over every frame.)
- her fireball's nine images (SMALLXPD1-9), left as RLE in SHEEVA.BIN and decoded through the old texture path,
  become frames 199-207; SHEEVA.BIN gets stubs for them and loses their pixels.
Writes row110_assets/sheeva227/SHEEVA; then tools/make_combat225.py SHEEVA MKSG.PSX <that>/SHEEVA.BIN --src row110_assets/sheeva227
usage: make_sheeva227.py MKSG.PSX"""
import collections, re, struct, sys
import numpy as np
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from convert_fighters63 import palettes, row4
from repack_stage62 import unpack_rows
from fatcel216 import unbetter
from rawframes227 import frames
SUITS = ['FGRED_P', 'FGBLUE_P']; SET = 11

pals = palettes(R / 'data/mkpalrgb.s')
src = R / 'build_assets/SHEEVA/SHEEVA.CEL'; h = src.read_bytes(); assert h[:4] == b'CEL7'
n, nc, sid = struct.unpack_from('>III', h, 4); assert sid == SET
ch = [src.with_suffix('.C%02d' % i).read_bytes() for i in range(nc)]
b = bytearray((R / 'build_assets/SHEEVA/SHEEVA.BIN').read_bytes()); be = lambda o: struct.unpack_from('>I', b, o)[0]
stub = {}                                               # frame -> its stub's offset
for o in range(0, len(b) - 7, 4):
    if b[o:o + 4] == b'MK3C': assert be(o + 4) >> 16 == SET; stub[be(o + 4) & 0xffff] = o
assert len(stub) == n
first = min(stub.values()); subs = {}                   # a frame's part record: image, w, h, x, y[, palette]
for o in range(0, first, 4):
    if be(o) in stub.values(): subs.setdefault(be(o), []).append(o)
own = {}
for k, o in stub.items():
    for s in subs[o]:
        if be(s + 12) >> 16 == 0xfeed: own.setdefault(k, set()).add(be(s + 12) & 0xffff)
# the fireball
a = be(65 * 4 + 5 * 4); fb = []
for k in range(9):
    s = be(a + 4 * k); w, H = struct.unpack_from('>2h', b, s + 4); img = be(s)
    px = unbetter(bytes(b[img:])); st = (w + 3) & ~3; fb.append((s, img, w, H, [px[y * st:y * st + w] for y in range(H)]))
seen = [l for l in re.findall(r'^\s*DD\s+_(\w+_P)\s*$', open(sys.argv[1], errors='replace').read().replace('\r', ''), re.M)]
marks = [o for o in range(0, first, 4) if be(o) >> 16 == 0xfeed]; assert len(marks) == len(seen) == 3
name = {be(o): p for o, p in zip(marks, seen)}
print('palette markers', [(o, name[be(o)]) for o in marks])

# SHEP1 names BLUPAL_P and the slave object keeps it for SHEP2-5 (a_zap): their part records, by the file's labels
off = 0; lab = {}
for l in open(sys.argv[1], errors='replace').read().replace('\r', '').split('\n'):
    l = l.split(';')[0].rstrip(); m = re.match(r'^(\w+):', l)
    if m: lab[m[1]] = off; l = l[m.end():]
    m = re.match(r'\s*(DD|DW|DB|ALIGN)\s+(.*)', l, re.I)
    if not m: continue
    if m[1].upper() == 'ALIGN': off = (off + 3) & ~3; continue
    off += {'DD': 4, 'DW': 2, 'DB': 1}[m[1].upper()] * len([x for x in m[2].split(',') if x.strip()])
at = {be(lab['SHEP%d_SUB' % k]): k for k in range(1, 6)}; shep = {f for f, o in stub.items() if o in at}; assert len(shep) == 5, shep
out = []; npx = 0
def lab(v):
    """RGB555 -> CIELAB (D65), the hue axes at 1.5: her dark red suit must not end up as skin brown"""
    c = np.array([v & 31, v >> 5 & 31, v >> 10 & 31], float) / 31; c = np.where(c > .04045, ((c + .055) / 1.055) ** 2.4, c / 12.92)
    x = np.array([[.4124, .3576, .1805], [.2126, .7152, .0722], [.0193, .1192, .9505]]) @ c / [.9505, 1, 1.089]
    f = np.where(x > .008856, np.cbrt(x), 7.787 * x + 16 / 116); return np.array([116 * f[1] - 16, 750 * (f[0] - f[1]), 300 * (f[1] - f[2])])
def pick(cnt, rep, P):
    """the 15 of the frame's colours (or all) with the least sum of count x distance^3 over the palettes, and
    each colour's stand-in: medoids by greedy start and best swaps. The cube keeps small but distinct areas."""
    used = sorted(cnt)
    if len(used) <= 15: return used, {i: i for i in used}
    L = [np.array([lab(p[rep[i]] if rep[i] < len(p) else 0) for i in used]) for p in P]
    D = sum((((l[:, None] - l[None]) ** 2).sum(2)) ** 1.5 for l in L); W = np.array([cnt[i] for i in used], float)[:, None] * D
    zero = np.array([[(p[rep[i]] if rep[i] < len(p) else 0) == 0 for p in P] for i in used])
    W[(zero[:, None] != zero[None]).any(2)] = 1e15
    sel = []; best = np.full(len(used), 1e18)
    for _ in range(15):
        j = int(np.minimum(best[:, None], W).sum(0).argmin()); sel.append(j); best = np.minimum(best, W[:, j])
    while True:
        cur = W[:, sel].min(1).sum(); g = (cur - 1e-6, None)
        for a in range(15):
            rest = W[:, sel[:a] + sel[a + 1:]].min(1); c = np.minimum(rest[:, None], W).sum(0); j = int(c.argmin())
            if c[j] < g[0]: g = (c[j], (a, j))
        if g[1] is None: break
        sel[g[1][0]] = g[1][1]
    m = {i: used[sel[int(W[k, sel].argmin())]] for k, i in enumerate(used)}
    return sorted((used[j] for j in sel), key=lambda i: (-cnt[i], i)), m
def add(rows, rep, use):
    global npx
    cnt = collections.Counter(v for r in rows for v in r if v); P = [pals[p] for p in use]
    sel, mp = pick(cnt, rep, P); slot = {c: i + 1 for i, c in enumerate(sel)}
    red = [[slot[mp[v]] if v else 0 for v in r] for r in rows]; enc = b''.join(row4(r) for r in red)
    assert unpack_rows(enc, 0, len(rows[0]), len(rows), 4)[0] == red
    npx += sum(cnt.values())
    out.append((len(rows[0]), len(rows), [0] + [rep[i] for i in sel] + [0] * (31 - len(sel)), enc))
raw = frames('FEMGORO', 'MKSG', R / 'build_assets/SHEEVA/SHEEVA.BIN', ('SGB.PSI',)); assert sorted(raw) == list(range(n))
for f in range(n):
    nm, w, H, rows = raw[f]; rep = list(range(256)); assert (w, H) == struct.unpack_from('>HH', h, 20 + 40 * f)
    mine = [name[0xfeed0000 | m] for m in own.get(f, ())]; add(rows, rep, ['BLUPAL_P'] if f in shep else SUITS)
for s, img, w, H, rows in fb: add(rows, list(range(256)), ['SMLXPLD_P'])
print('%d frames, %d pixels' % (len(out), npx))

# SHEEVA.BIN: the pixels go, the stubs follow the part records, all aligned
new = bytearray(b[:first])
for k in range(n + 9):
    at = len(new); new += b'MK3C' + struct.pack('>I', SET << 16 | k)
    for s in (subs[stub[k]] if k < n else [fb[k - n][0]]): struct.pack_into('>I', new, s, at)
d = R / 'row110_assets/sheeva227/SHEEVA'; d.mkdir(parents=True, exist_ok=True)
for f in d.iterdir(): f.unlink()
(d / 'SHEEVA.BIN').write_bytes(new); chunks = [bytearray()]; rec = b''
for w, H, rep, enc in out:
    if len(chunks[-1]) + len(enc) > 16384: chunks.append(bytearray())
    rec += struct.pack('>IHH', (len(chunks) - 1) << 24 | len(chunks[-1]), w, H) + bytes(rep); chunks[-1] += enc
(d / 'SHEEVA.CEL').write_bytes(b'CEL4' + struct.pack('>III', len(out), len(chunks), SET) + rec)
for i, c in enumerate(chunks): (d / ('SHEEVA.C%02d' % i)).write_bytes(c)
print('SHEEVA.BIN %d -> %d bytes; bank %d bytes' % (len(b), len(new), sum(map(len, chunks))))
