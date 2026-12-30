#!/usr/bin/env python3
"""v252: the hidden game's files (launch/hidden252.c; the kode 642-468, src/mkmark.c).

  python3 tools/make_hidden252.py [--out hidden252_assets]

HID.BIN: tools/make_vs252.py's format: the page before it (mkmain.c hidden_game_load: the green gradient, txt_space_game_intro),
its message, and MKMARKDT.ASM's pictures (attract/arcade); the sounds of hidgame.lcd. MUSHID.BIN: SPECIALM.RAW (TRK_HIDDEN,
PlayStation track 26) from five seconds in, mono SDX2, 22,050 Hz. The page's tune is skend245_assets/MUSYWIN.BIN (TRK_YOUWIN)."""
import argparse, re, sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import make_vs252 as V, make_ladder241 as L, make_end246 as E, make_cont243 as C
REF = ROOT / 'hidden_reference'
SOUNDS = (('FIRE', 421), ('BOOM1', 122), ('BOOM2', 123), ('BOOM3', 124), ('TOASTY', 340), ('OMAW', 398), ('PATHETIC', 336))

def rgb(o): return np.stack([o & 31, o >> 5 & 31, o >> 10 & 31], 2).astype(np.float32)

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=str(ROOT / 'hidden252_assets')); p.add_argument('--squashsnd', default='/home/claude/work/squashsnd215')
    p.add_argument('--sdx2enc', default='/home/claude/work/sdx2enc'); p.add_argument('--track', default='/home/claude/mk3disc_raw/Mortal Kombat 3 (USA) (Track 26).bin'); a = p.parse_args()
    o = Path(a.out); o.mkdir(exist_ok=True); names = []; pics = []
    def add(n, c, m): names.append(n); pics.append((c, m, 0, 0))
    # the page: GREENMODBMOD at (-14, -8), and the text centred on 160 from line 50 on, white with its shadow
    mod = V.tables(REF / 'GRADIENT.MOD'); blk = [V.val(x) for x in mod['blumod_BLK']]; hdr = [V.val(x) for x in mod['gradient_HDR']]; page = L.tpg(REF / 'GRADIENT.TPG')[0]; q = E.PAL['grnpiece']; pal = np.array([L.num(x) & 0x7fff for x in q[1:]] + [0] * 256)[:256]
    s = np.zeros((240, 320), int)
    for i in range(6):
        x, y, z, f, h = blk[i * 5:i * 5 + 5]; c = pal[page[hdr[2]:hdr[2] + hdr[4], hdr[1]:hdr[1] + hdr[3]]]; c = c[::-1] if f & 0x20 else c; x -= 14; y -= 8
        l, r, b = max(0, x), min(320, x + c.shape[1]), min(240, y + c.shape[0])
        if l < r and y < b: s[y:b, l:r] = c[:b - y, l - x:r - x]
    t = (ROOT / 'data/mktextdt.s').read_text(errors='replace'); t = t[t.index('\ntxt_space_game_intro'):]; t = t[:t.index('ALIGN')]
    text = ''.join(b if b else chr(int(d)) for b, d in re.findall(r'"([^"]*)"|\b(\d+)\b', t)).rstrip('\0'); E.add_font7(); font = 1
    E.print_on(s, C.Text.lay(E.T, font, 0, 160, 50, text), True); add('PAGE', rgb(s), s != 0)      # (black is the empty screen's)
    c, m, x, y = E.T.draw(E.T.lay(font, 0, 160, 0, 'YOU ARE ENTERING THE LAND OF RELLIM')); add('RELLIM', c, m)
    d = V.tables(REF / 'MKMARKDT.ASM'); img = V.images(REF / 'ARCADE.PSI')
    def colours(n): v = d.get(n) or d['_' + n]; k = [V.val(x) for x in v[1:]]; z = np.zeros((256, 3), np.uint8); z[:len(k)] = [(x & 31, x >> 5 & 31, x >> 10 & 31) for x in k]; return z
    for n, pl in [('ship%d' % i, 'shipp1') for i in range(1, 5)] + [('enemy%d' % i, 'enemyp') for i in (1, 3, 5, 9)] + [('expld%d' % i, 'expldp3') for i in range(1, 9)]:
        v = d['_' + n]; w, h = V.val(v[1]), V.val(v[2]); add(n.upper(), *V.pic(V.unpack(img[n], w, h), colours(pl)))
    V.SOUNDS = SOUNDS; import make_audio167 as A; old = A.load_match
    A.load_match = lambda *z: (A.BANKS.__setitem__(slice(None), ['hidgame']), old(*z))[1]; snd = V.sounds(a.squashsnd)
    print('HID.BIN', V.write(o / 'HID.BIN', pics, snd), names)
    x = np.fromfile(a.track, '<i2').reshape(-1, 2)[7 * 44100:7 * 44100 + 96 * 44100].astype(np.float64).mean(1); m = C.tune(x, a.sdx2enc); m += bytes(-len(m) % 32768); (o / 'MUSHID.BIN').write_bytes(m)
    y = (ROOT / 'skend245_assets/MUSYWIN.BIN').read_bytes(); (o / 'MUSPAGE.BIN').write_bytes(y + bytes(-len(y) % 2048))
    (ROOT / 'launch/hidden252_ids.h').write_text('/* tools/make_hidden252.py */\n' + ''.join('#define P_%s %d\n' % (n, i) for i, n in enumerate(names) if not re.search(r'[2-8]$', n) or n in ('ENEMY3', 'ENEMY5', 'SHIP3', 'EXPLD6')) +
        ''.join('#define S_%s %d\n' % (z[0], k) for k, z in enumerate(snd)) + '#define S_COUNT %d\n#define TUNE_BYTES %d\n#define PAGE_BYTES %d\n' % (len(snd), len(m), len(y) + (-len(y) % 2048)))
    import cv2; cv2.imwrite('/tmp/z.png', np.clip(np.vstack([pics[0][0]] + [np.pad(np.hstack([np.pad(q[0], ((0, 24 - q[0].shape[0]), (0, 2), (0, 0))) for q in pics[2:]]), ((0, 0), (0, 320 - sum(q[0].shape[1] + 2 for q in pics[2:])), (0, 0)))]) * 8, 0, 255).astype(np.uint8)[:, :, ::-1])
