#!/usr/bin/env python3
"""v248: launch/menu248_font.h, the game's small font (FONT7) at four bits a pixel, for the pause menu's own drawing (launch/pause248.c):
0 nothing, 1 the letter's shadow, 2-8 its shades from dark to white."""
import sys
import numpy as np
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
import make_end246 as E
E.add_font7(); C = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+'; w = []; H = max(E.T.pix(1, c).shape[0] for c in C); assert H <= 11, H; out = []
for c in C:
    p = np.array(E.T.pix(1, c)) if c != '+' else np.pad(((np.arange(49).reshape(7, 7) % 7 == 3) | (np.arange(49).reshape(7, 7) // 7 == 3)) * 15, ((2, 0), (1, 1)))      # (the font has none)
    assert p.shape[1] <= 16; w.append(p.shape[1]); v = np.where(p == 0, 0, np.where(p <= 2, 1, 2 + (np.maximum(p, 3) - 3) * 6 // 12)); v = np.pad(v, ((0, H - p.shape[0]), (0, 16 - p.shape[1])))
    out.append('{%s}' % ','.join('0x%x%s' % (0, '') if not r.any() else '0x' + ''.join('%x' % q for q in r[8 * k:8 * k + 8]) for r in v for k in range(2 if max(E.T.pix(1, x).shape[1] for x in C if x != '+') > 8 else 1)))
(R / 'launch/menu248_font.h').write_text('/* tools/make_menu248.py */\n#define F248_H %d\nstatic const char f248_c[] = "%s";\nstatic const u8 f248_w[%d] = {%s};\nstatic const u32 f248_p[%d][%d] = {%s};\n' % (H, C, len(C), ','.join(map(str, w)), len(C), 2 * H, ',\n'.join(out)))
print(len(C), 'letters', H, 'rows', w)
