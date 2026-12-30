#!/usr/bin/env python3
"""v252: the two-player VS screen's files (launch/versus252.c).

  python3 tools/make_vs252.py [--out vs252_assets] [--preview DIR]

Everything is the Win95 source's: MKVERSE.ASM (background, lights, the burning V and S, BATTLE and its digits, the kode box and
its ten symbols), attract/VS/VS*.PSI and VS/VS*.ASM (the big fighters, made of pieces), PALSRC/MKVSPAL.MAS.

VS/VS.BIN and VS/P<nn>.BIN (big-endian): 'VS52', pictures, sounds, 0; pictures * {u32 offset, u16 w, u16 h, s16 x, s16 y}; sounds *
{u32 offset, bytes, rate}; then uncoded 16-bit rows, padded to a word (0 = see-through), and mono SDX2. x, y: where the picture's
corner lies from the object's position (its animation point). P<nn>.BIN: picture 0 the fighter in one piece, 1 in his second
colours (both players picked him; mkvs.c create_1_piece)."""
import argparse, re, struct, sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import make_ladder241 as L
REF = ROOT / 'vs_reference'
WHO = 'KANO SONYA JAX INDIAN SZ SWAT LIA ROBO1 ROBO2 LAO TUSK SG ST LKANG ROBO3'.split()     # FT_KANO ... FT_SMOKE

def val(t):
    t = t.strip().strip('()'); m = re.fullmatch(r'(-?)([0-9][0-9a-fA-F]*)[hH]', t)
    if m: return (-1 if m[1] else 1) * int(m[2], 16)
    return sum(val(x) for x in t.split('+')) if '+' in t else int(t)

def tables(path):
    """label -> list of tokens, MASM"""
    lab = {}; cur = None; order = []
    for line in path.read_text(errors='replace').replace('\r', '').split('\n'):
        line = line.split(';')[0].rstrip(); m = re.match(r'(?:PUBLABEL\s+(\w+)|(\w+):)', line)
        if m: cur = m[1] or m[2]; order.append(cur); lab.setdefault(cur, [])
        m = re.match(r'\s+(D[BWD])\s+(.*)', line, re.I)
        if m and cur: lab[cur] += [t.strip() for t in m[2].rstrip(', ').split(',')]
    for k, n in zip(order[-2::-1], order[:0:-1]):
        if not lab[k]: lab[k] = lab[n]
    return lab

def images(path):
    out = {}
    for name, body in re.findall(r'^(\w+)_IMG:\s*\n(.*?)(?=^\s*ALIGN|^\w+:|\Z)', path.read_text(errors='replace').replace('\r', ''), re.S | re.M):
        out[name] = bytes(int(x[:-1], 16) for x in re.findall(r'\b([0-9A-Fa-f]{2,3}[hH])\b', body))
    return out

def unpack(b, w, h):
    """mksony.c uncompress_image: types 0 (plain), 1 (64 colours), 2 (256 colours)"""
    kind = b[3] & 63; n = b[0] | b[1] << 8 | b[2] << 16; o = bytearray(); p = 4
    if kind == 0: o = b[4:4 + (w + 3 & ~3) * h]
    elif kind == 1:
        while p + 1 < n:
            v = b[p] | b[p + 1] << 8
            if v & 0x8000: c = (v >> 9) & 63; o += bytes([c]) * (((v & 0x1ff) or 64) & ~1)
            else: o += b[p:p + 2]
            p += 2
    elif kind == 2:
        while p < n:
            i = b[p] - 256 if b[p] > 127 else b[p]
            if i < 0: o += bytes([b[p + 1]]) * (1 - i); p += 2
            else: o += b[p + 1:p + 2 + i]; p += i + 2
    elif kind == 3:
        from blood_codec import unbetter
        o = unbetter(b)
    else: raise ValueError(kind)
    W = len(o) // h
    assert len(o) >= w * h and W - w in (0, 1, 2, 3), (kind, w, h, len(o))
    return np.frombuffer(bytes(o[:W * h]), np.uint8).reshape(h, W)[:, :w]

PAL = tables(REF / 'MKVSPAL.MAS'); PAL2 = L.labels(ROOT / 'data/mkpalrgb.s')
def pal(name):
    v = PAL.get(name)
    n, c = (val(v[0]), [val(x) for x in v[1:]]) if v else (lambda q: (L.num(q[0]), [L.num(x) for x in q[1:]]))(PAL2[name.lstrip('_')])
    a = np.zeros((256, 3), np.uint8)
    for i, x in enumerate(c[:n]): a[i] = (x & 31, (x >> 5) & 31, (x >> 10) & 31)
    return a
def pic(im, p): return p[im].astype(np.float32), im != 0

def fighter(k, alt):
    n = WHO[k]; t = tables(REF / 'asm' / ('VS%s.ASM' % n)); img = images(REF / ('VS%s.PSI' % n)); top = next(x for x in t if x.endswith('_pieces')); ks = list(t); v = sum((t[x] for x in ks[ks.index(top):ks.index(top) + 3]), []) if '0' not in t[top][4:] or len(t[top]) < 6 else t[top]
    parts = []; i = 4
    while v[i] != '0':
        q = t[t[t[v[i].split('-')[0]][0].split('-')[0]][0].split('-')[0]]; w, h, ax, ay = [val(x) for x in q[1:5]]; name = q[0].split('_IMG')[0]
        p = v[i + 1] if alt and v[i + 1] != '0' else q[5]
        parts.append((*pic(unpack(img[name], w, h), pal(p)), -ax, -ay)); i += 2
    x0 = min(p[2] for p in parts); y0 = min(p[3] for p in parts); W = max(p[2] + p[1].shape[1] for p in parts) - x0; H = max(p[3] + p[1].shape[0] for p in parts) - y0
    rgb = np.zeros((H, W, 3), np.float32); m = np.zeros((H, W), bool)
    for c, q, x, y in reversed(parts):          # insert_object: at the same depth and height the newest goes behind
        a = slice(y - y0, y - y0 + q.shape[0]); b = slice(x - x0, x - x0 + q.shape[1]); rgb[a, b][q] = c[q]; m[a, b] |= q
    return rgb, m, x0, y0, [val(x) for x in v[:4]]

def back():
    """STEELMODBMOD at the module's (-2, 7), colour 0 see-through"""
    mod = tables(REF / 'STEELVS.MOD'); blk = [val(x) for x in mod['STEELMOD_BLK']]; hdr = [val(x) for x in mod['steelvsx_HDR']]; p = pal('_BRMET_P'); page = tpg(REF / 'STEELVS.TPG')
    can = np.zeros((300, 400, 3), np.float32)
    for i in (3, 2, 1, 0):
        x, y, z, fl, hi = blk[i * 5:i * 5 + 5]; g, u, v, w, h = hdr[hi * 5:hi * 5 + 5]; c = page[v:v + h, u:u + w]
        if fl & 0x10: c = c[:, ::-1]
        q = c != 0; can[y + 7:y + 7 + h, x + 6:x + 6 + w][q] = p[c][q]
    return can[:240, 8:328]

def small():
    """the module's own pictures: name, rgb, mask, how far the corner moves from the first picture of its row (animate())"""
    t = tables(REF / 'MKVERSE.ASM'); img = images(REF / 'MKBGVS.PSI'); out = []
    def one(name, label, first, p=None):
        q = t[label] if label in t else t['_' + label]; f = t[first] if first in t else t['_' + first]; w, h, ax, ay = [val(x) for x in q[1:5]]; b = q[0].split('_IMG')[0]
        out.append((name, *pic(unpack(img[b], w, h), pal(p or q[5])), val(f[3]) - ax, val(f[4]) - ay))
    for i in range(1, 21): one('LIGHT%d' % i, 'MKLIGHT%d' % i, 'MKLIGHT1', '_mKlIGHT_p' if '_mKlIGHT_p' in PAL else t['_MKLIGHT1'][5])
    for i in range(1, 14): one('V%d' % i, 'BURNV%d' % i, 'BURNV1', '_BURNVS_P')
    for i in range(1, 16): one('S%d' % i, 'BURNS%d' % i, 'BURNS1', '_BURNVS_P')
    one('BATTLE', 'BATTLE', 'BATTLE')
    for i in range(10): one('D%d' % i, 'BATTLE%d' % i, 'BATTLE%d' % i, '_BATTLE_P')
    one('BOX', 'BOX2', 'BOX2')
    for n in 'DRAGON MK YINYANG THREE QUESTION LIGHTNING GORO RAIDEN SHOKAHN SKULL'.split(): one('I_' + n, 'I_' + n, 'I_' + n)
    return out

def tpg(path, ctp=None):
    v = re.findall(r'\b([0-9A-Fa-f]{2,3})H\b', path.read_text(errors='replace').split('steelvsx_TXT_0:')[1])
    a = np.array([int(x, 16) for x in v], np.uint8); return a.reshape(256, 256)

SOUNDS = (('ZOOM', 375), ('TUNE', 437))
def sounds(enc, src='/home/claude/mk3src_raw/source_windows_final_7_29_96/sound'):
    import subprocess, make_audio167 as m; from scipy.signal import resample_poly
    m.BANKS[:] = ['vs']; t = m.load_match(src + '/lcd', src + '/MK3SOUND.LST'); out = []
    for name, i in SOUNDS:
        x = t[i]['pcm'].astype(np.float64); r = t[i]['rate']
        if r == 44100: x = resample_poly(x, 1, 2); r = 22050
        f = min(64, len(x)); x[-f:] *= np.linspace(1, 0, f)
        x = np.concatenate([np.clip(np.rint(x), -32768, 32767), np.zeros(16 + (-(len(x) + 16)) % 4)]).astype('<i2')
        out.append((name, r, subprocess.run([enc], input=x.tobytes(), capture_output=True, check=True).stdout))
    return out

def write(path, pics, snd):
    base = 16 + 12 * len(pics) + 12 * len(snd); base = (base + 15) & ~15; body = bytearray(); d = struct.pack('>4sIII', b'VS52', len(pics), len(snd), 0)
    def put(b): body.extend(bytes(-len(body) % 16)); o = base + len(body); body.extend(b); return o
    for rgb, m, x, y in pics:
        a = L.rgb16(rgb, m); h, w = a.shape; a = np.pad(a, ((0, 0), (0, w & 1))); d += struct.pack('>IHHhh', put(a.astype('>u2').tobytes()), w, h, x, y)
    for n, r, b in snd: d += struct.pack('>III', put(b), len(b), r)
    d += bytes(base - len(d)) + bytes(body); d += bytes(-len(d) % 2048); path.write_bytes(d); return len(d)

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=str(ROOT / 'vs252_assets')); p.add_argument('--squashsnd', default='/home/claude/work/squashsnd215'); a = p.parse_args()
    o = Path(a.out); o.mkdir(exist_ok=True); art = L.Art(); names = ['BACK']; bg = back(); pics = [(bg, bg.any(2), 0, 0)]
    for n, c, m, x, y in small(): names.append(n); pics.append((c, m, x, y))
    page = np.frombuffer((ROOT / 'build_assets/BKGDS/LOADING.BIN').read_bytes(), np.uint8).reshape(70, 256)[30:44, 92:184]
    names.append('LOADING'); pics.append((art.pal('LOADING_P')[page].astype(np.float32), page != 0, 0, 0))
    page = np.frombuffer((ROOT / 'build_assets/BKGDS/LOADING.BIN').read_bytes(), np.uint8).reshape(70, 256)[:23, 92:245]; write(o / 'LOAD.BIN', [(art.pal('LOADING_P')[page].astype(np.float32), page != 0, 0, 0)], [])
    snd = sounds(a.squashsnd); print('VS.BIN', write(o / 'VS.BIN', pics, snd), len(pics), 'pictures'); at = []; total = 0
    for k in range(15):
        two = [fighter(k, alt) for alt in (0, 1)]; at.append(two[0][4]); total += write(o / ('P%02d.BIN' % k), [t[:4] for t in two], [])
    print('P00-P14.BIN', total)
    first = [n for n in names if not re.search(r'[0-9]$', n) or n in ('LIGHT1', 'V1', 'S1', 'D0')]
    (ROOT / 'launch/versus252_ids.h').write_text('/* tools/make_vs252.py: picture and sound numbers in VS.BIN, and each big fighter\'s place (VPIECE: player 1 x, y, player 2 x, y) */\n' +
        ''.join('#define P_%s %d\n' % (n, names.index(n)) for n in first if not n.startswith('I_')) + '#define P_ICON %d\n' % names.index('I_DRAGON') +
        ''.join('#define S_%s %d\n' % (x[0], k) for k, x in enumerate(snd)) + '#define S_COUNT %d\nstatic const short vs_at[15][4] = {%s};\n' % (len(snd), ', '.join('{%d, %d, %d, %d}' % tuple(v) for v in at)))
