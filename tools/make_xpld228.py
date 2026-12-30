#!/usr/bin/env python3
"""v228: the big explosion of the fight data (data/mkexplod.s BIGXPLOD*, XPLODZ_P: rockets, Kabal's and Shang Tsung's
fireballs, ...) as a native bank, FXDATA/XPLD (set 21, 4-bit, 15 colours). Through the old texture path it took a 32 KB
decoding buffer and a cache of decoded images the first time it showed. Replaces its pixels in data/mkexplod.s by stubs."""
import collections, re, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from convert_fighters63 import palettes
from fatcel216 import parse, unbetter
from repack_stage62 import unpack_rows
from repack_stage153 import optimal
from pick228 import pick
SET = 21; F = R / 'data/mkexplod.s'; t = F.read_text(); L = parse(F); pal = palettes(R / 'data/mkpalrgb.s')['XPLODZ_P']
names = sorted((n[:-4] for n in L if re.fullmatch(r'BIGXPLOD\d+_IMG', n) and L[n][0][0] == 'DCB'), key=lambda n: int(n[8:])); assert len(names) == 8
rec = b''; data = b''
for k, n in enumerate(names):
    w, h = [int(x, 0) for x in L[n + '_SUB'][1][1][:2]]; b = bytes(int(x, 0) & 255 for op, v in L[n + '_IMG'] for x in v); px = unbetter(b); st = (w + 3) & ~3; px += [0] * (st * h - len(px))
    rows = [px[y * st:y * st + w] for y in range(h)]; cnt = collections.Counter(v for r in rows for v in r if v); sel, mp = pick(cnt, list(range(256)), [pal]); slot = {c: i + 1 for i, c in enumerate(sel)}
    red = [[slot[mp[v]] if v else 0 for v in r] for r in rows]; e = optimal(red, 4); assert unpack_rows(e, 0, w, h, 4)[0] == red
    rec += struct.pack('>IHH', len(data), w, h) + bytes([0] + sel + [0] * (31 - len(sel))); data += e
    m = re.search(r'^%s_IMG\n((?:\tDCB\t[^\n]*\n)+)' % n, t, re.M); t = t[:m.start(1)] + '\tDCD\t0x4D4B3343, %d\t; v228: 3DO: cel %d of FXDATA\\XPLD.CEL (tools/make_xpld228.py)\n' % (SET << 16 | k, k) + t[m.end(1):]
    print(n, w, h, len(cnt), 'colours', len(e), 'B')
assert len(data) <= 16384 + 8192
half = data
d = R / 'finish216_assets/FXDATA'; (d / 'XPLD.CEL').write_bytes(b'CEL4' + struct.pack('>III', 8, 1, SET) + rec); (d / 'XPLD.C00').write_bytes(half); F.write_text(t); print(len(data), 'bytes')
