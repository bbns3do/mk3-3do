#!/usr/bin/env python3
"""v241: the ladder ("Choose your destiny") screen's pictures for its own small program (launch/ladder241.c).

  python3 tools/make_ladder241.py [--out ladder241_assets] [--preview DIR]

Everything comes from the Win95 source: the pages of attract/SELECT/MULTI.TPG (psel_reference; the ladder "loads via
select" there too), and MKPSEL.ASM (data/mkpsel.s): picture tables, palettes, the LADDERBMOD background.

LADDER.BIN (big-endian): 'LD41', count, count * {u32 offset, u16 w, u16 h, s16 0, u16 flags}, then the pictures as
uncoded 16-bit rows, each row padded to a word (0 = see-through). Picture numbers: ladder241_ids.h, written here too.
The towers shrink to a quarter from afar. The CEL engine reads every source pixel, however small it draws, so the
bricks and the portraits are stored at five sizes (1, 3/4, 1/2, 3/8, 1/4), each averaged from the full picture."""
import argparse, re, struct
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parent.parent
MUGS = 'HDKANO HDSONYA HDJAX HDINDIAN HDSUBZERO HDSWAT HDBRIDE HDKETCHUP HDMUSTARD HDLAO HDTUSKAN HDSHEGORO HDSHANG HDLIUKANG HDSMOKE HDMOTARO HDSHAO'.split()
LEVELS = (256, 192, 128, 96, 64)     # size of each stored copy, /256
SW, SH = 320, 240

def labels(path):
    lab = {}; cur = None; order = []
    for line in path.read_text(errors='replace').replace('\r', '').split('\n'):
        line = line.split(';')[0].rstrip()
        if not line: continue
        if not line[0].isspace():
            cur = line.split()[0]; order += [cur] if cur not in lab else []; lab.setdefault(cur, []); line = line[len(cur):]
        m = re.match(r'\s*(DCWU|DCDU|DCW|DCD)\s+(.*)', line)
        if m and cur: lab[cur] += [t.strip() for t in m[2].split(',')]
    for k in reversed(order[:-1]):     # two labels on the same data
        if not lab[k]: lab[k] = lab[order[order.index(k) + 1]]
    return lab

def num(t): return int(t.strip('()'), 0)

def tpg(path):
    parts = re.split(r'\n(\w+):', path.read_text(errors='replace')); out = []
    for i in range(1, len(parts), 2):
        v = re.findall(r'\b([0-9A-Fa-f]{2,3})H\b', parts[i + 1])
        if len(v) == 65536: out.append(np.array([int(x, 16) for x in v], np.uint8).reshape(256, 256))
    return out

class Art:
    def __init__(s):
        s.lab = labels(ROOT / 'data/mkpsel.s'); s.pages = tpg(ROOT / 'psel_reference/MULTI.TPG')
        t = (ROOT / 'data/mkpalrgb.s'); s.pal2 = labels(t)
        assert len(s.pages) == 5
    def pal(s, name):
        v = s.lab.get(name) or s.pal2.get(name); n = num(v[0]); c = [num(x) for x in v[1:n + 1]]
        a = np.zeros((256, 3), np.uint8)
        for i, x in enumerate(c): a[i] = ((x & 31), (x >> 5) & 31, (x >> 10) & 31)      # PlayStation: red low
        return a
    def cut(s, page, u, v, w, h, pal):
        """rgb 0..31 and the solid mask; colour 0 is see-through"""
        i = s.pages[page][v:v + h, u:u + w]; assert i.shape == (h, w), (page, u, v, w, h)
        return s.pal(pal)[i].astype(np.float32), (i != 0)
    def image(s, name, pal=None):
        v = s.lab[name]; w, h = num(v[1]), num(v[2]); t = s.lab[name + '_TPG']
        return s.cut(num(t[0]), num(t[1]), num(t[2]), w, h, pal or v[5])

def shrink(rgb, mask, f):
    """averaged copy at f/256; a pixel is solid when at least half of it is"""
    if f == 256: return rgb, mask
    h, w = mask.shape; W, H = -(-w * f // 256), -(-h * f // 256)
    def weights(n, N):
        m = np.zeros((N, n), np.float32); k = 256 / f
        for i in range(N):
            a, b = i * k, min(n, (i + 1) * k)
            for j in range(int(a), min(n, int(np.ceil(b)))): m[i, j] = max(0, min(b, j + 1) - max(a, j))
        return m
    wy, wx = weights(h, H), weights(w, W); a = mask.astype(np.float32); c = wy @ a @ wx.T; full = wy.sum(1)[:, None] * wx.sum(1)[None]
    out = np.stack([wy @ (rgb[:, :, k] * a) @ wx.T for k in range(3)], 2) / np.maximum(c, 1e-6)[:, :, None]
    return out, c >= full * 0.5

def rgb16(rgb, mask):
    q = np.clip(np.rint(rgb), 0, 31).astype(np.uint16); v = (q[:, :, 0] << 10) | (q[:, :, 1] << 5) | q[:, :, 2]
    v[(v == 0) & mask] = 1      # solid black: not the see-through value
    v[~mask] = 0
    return v

def background(art):
    """LADDERBMOD, as the screen shows it: worldtlx and worldtly 0, the picture's origin at (-8, -9)"""
    lab = art.lab; w, h, n = num(lab['LADDERBMOD'][0]), num(lab['LADDERBMOD'][1]), num(lab['LADDERBMOD'][2])
    blk, hdr, clt = [num(x) for x in lab['LADDER_BLK']], [num(x) for x in lab['mkladder_HDR']], lab['mkladder_CLT']
    can = np.zeros((h + 64, w + 64, 3), np.float32); solid = np.zeros((h + 64, w + 64), bool)
    order = sorted(range(n), key=lambda i: (blk[i * 5 + 2], blk[i * 5 + 1], -i))     # insert_object: z, then y, the newest behind
    for i in order:
        x, y, z, fl, hi = blk[i * 5:i * 5 + 5]; p, u, v, W, H = hdr[hi * 5:hi * 5 + 5]
        c, m = art.cut(p, u, v, W, H, clt[fl >> 8]); 
        if fl & 0x10: c, m = c[:, ::-1], m[:, ::-1]
        if fl & 0x20: c, m = c[::-1], m[::-1]
        can[y:y + H, x:x + W][m] = c[m]; solid[y:y + H, x:x + W] |= m
    s16 = lambda v: v - 65536 if v > 32767 else v
    ox, oy = s16(num(lab['ladder_module'][17])), s16(num(lab['ladder_module'][18]))
    return can, solid, ox, oy

def text7(string, space):
    """a line of the game's seven-point font (src/mktext.c font7_panel_info), white; mk_printf's layout"""
    import importlib.util
    sp = importlib.util.spec_from_file_location('mt', ROOT / 'tools/make_text164.py'); mt = importlib.util.module_from_spec(sp); sp.loader.exec_module(mt)
    idx = mt.font_index(); t = (ROOT / 'src/mktext.c').read_text(errors='replace'); t = t[t.index('FNTTPAGE font7_panel_info'):]; t = t[:t.index('};')]
    g = [tuple(map(int, x)) for x in re.findall(r'\{FONT7_XOFF\+(\d+),FONT7_YOFF\+(\d+),(\d+),(\d+)\}', t)]; assert len(g) == 0x5d - 0x20, len(g)
    w = sum(space if c == ' ' else g[ord(c) - 0x21][2] for c in string); im = np.zeros((12, w), np.uint8); x = 0
    for c in string:
        if c == ' ': x += space; continue
        u, v, cw, ch = g[ord(c) - 0x21]
        for j in range(ch):
            for i in range(cw): im[j, x + i] = idx(v + j, u + i)
        x += cw
    pal = np.zeros((256, 3), np.float32)
    for i, c in enumerate(mt.WHITE_P): pal[i] = (c & 31, (c >> 5) & 31, (c >> 10) & 31)
    return pal[im], im != 0

def build(out):
    art = Art(); pics = []; ids = {}
    def add(name, rgb, mask, flags=0): ids[name] = len(pics); pics.append((rgb16(rgb, mask), flags))
    can, solid, ox, oy = background(art); assert (ox, oy) == (-8, -9), (ox, oy)
    bg = can[-oy:-oy + SH, -ox:-ox + SW]; add('BACK', bg, np.ones((SH, SW), bool), 1)
    for l in LEVELS: add('BRICK%d' % l, *shrink(*art.image('MKBRICK'), l))
    for l in LEVELS:
        for m in MUGS: add('%s_%d' % (m, l), *shrink(*art.image(m), l))
    add('BASE', *art.image('MKBRICK2')); add('HILLA', *art.image('UPEVILA')); add('HILLB', *art.image('UPEVILB'))
    for i in range(1, 10): add('COIN%d' % i, *art.image('MKCOIN_%02d' % i, 'MKCOIN_P'))
    for t in ('WARRIOR', 'MASTER', 'NOVICE'): add('T_' + t, *art.image('TXT_' + t))
    # NOW LOADING, the small one (mkinit.c: 92 x 14 at u 92, v 30 of the loading page), in LOADING_P
    page = np.frombuffer((ROOT / 'build_assets/BKGDS/LOADING.BIN').read_bytes(), np.uint8).reshape(70, 256)[30:44, 92:184]
    add('LOADING', art.pal('LOADING_P')[page].astype(np.float32), page != 0)
    add('TITLE', *text7('CHOOSE YOUR DESTINY', 4))   # mk_printf: a space is half an H of this font
    return art, pics, ids, solid[-oy:-oy + SH, -ox:-ox + SW]

SOUNDS = (('END', 433), ('CHOOSE', 415), ('CURSOR', 355), ('PICKED', 357), ('ZOOM', 375), ('WARRIOR', 376), ('MASTER', 377), ('NOVICE', 378))
WIN = '/home/claude/mk3src_raw/source_windows_final_7_29_96/sound'

def sounds(encoder, src=WIN):
    """the game's own ladder bank (ladder.lcd), SDX2; the end sting from 44,100 to 22,050 Hz"""
    import sys, subprocess; from scipy.signal import resample_poly
    sys.path.insert(0, str(ROOT / 'tools')); import make_audio167 as m
    m.BANKS[:] = ['ladder']; t = m.load_match(src + '/lcd', src + '/MK3SOUND.LST'); out = []
    for name, i in SOUNDS:
        e = t[i]; x = e['pcm'].astype(np.float64); r = e['rate']
        if r == 44100: x = resample_poly(x, 1, 2); r = 22050
        f = min(64, len(x)); x[-f:] *= np.linspace(1, 0, f)      # ends on silence: no step as the voice stops
        x = np.concatenate([np.clip(np.rint(x), -32768, 32767), np.zeros(16 + (-(len(x) + 16)) % 4)]).astype('<i2')
        out.append((name, r, subprocess.run([encoder], input=x.tobytes(), capture_output=True, check=True).stdout))
    return out

def music(track, encoder):
    """ONEPLAY0.RAW, PlayStation track 3, from two seconds in as the game plays it; mono, 22,050 Hz, SDX2. The disc's track is the
    number in the comment beside TRK_LADDER_STRT in MKSOUND.H (10 is the Win95 CD's); the end sting (433) is this tune's own
    ending, at 53.0 s. The first 20 of its 58 seconds: the longest way through the screen takes 14"""
    import subprocess; from scipy.signal import resample_poly
    x = np.fromfile(track, '<i2').reshape(-1, 2)[88200:].astype(np.float64).mean(1); x = resample_poly(x, 1, 2)
    x = x[:215 * 2048 - 16]; f = 5512; x[-f:] *= np.linspace(1, 0, f)
    x = np.concatenate([np.clip(np.rint(x), -32768, 32767), np.zeros(16 + (-(len(x) + 16)) % 2048)]).astype('<i2')
    return subprocess.run([encoder, '1'], input=x.tobytes(), capture_output=True, check=True).stdout, len(x) / 22050

def write(pics, ids, snd, path):
    """'LD41', pictures, sounds, bytes needed for the view between two fights; the picture table (offset, w, h, 0, flags);
    the sound table (offset, bytes, rate); the data. What the short view needs comes first, so it reads only that much"""
    short = [ids['BACK'], ids['BRICK256']] + [ids['HDKANO_256'] + i for i in range(17)]
    short += [ids['LOADING']]; order = short + [i for i in range(len(pics)) if i not in short]
    base = 16 + 12 * len(pics) + 12 * len(snd); base = (base + 15) & ~15; body = bytearray(); at = {}; sat = {}
    def put(d):
        body.extend(bytes(-len(body) % 16)); o = base + len(body); body.extend(d); return o
    for n, i in enumerate(order):
        if n == len(short): sat[0] = put(snd[0][2]); close = base + len(body)
        a = pics[i][0]
        if a.shape[1] & 1: a = np.pad(a, ((0, 0), (0, 1)))
        at[i] = put(a.astype('>u2').tobytes())
    for k in range(1, len(snd)): sat[k] = put(snd[k][2])
    d = struct.pack('>4sIII', b'LD41', len(pics), len(snd), close)
    for i, (a, fl) in enumerate(pics): d += struct.pack('>IHHhH', at[i], a.shape[1], a.shape[0], 0, fl)
    for k, (n, r, b) in enumerate(snd): d += struct.pack('>III', sat[k], len(b), r)
    d += bytes(base - len(d)) + bytes(body); d += bytes(-len(d) % 2048); path.write_bytes(d); return len(d), close

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=str(ROOT / 'ladder241_assets'))
    p.add_argument('--track', default='/home/claude/mk3disc_raw/Mortal Kombat 3 (USA) (Track 03).bin')
    p.add_argument('--squashsnd', default='/home/claude/work/squashsnd215'); p.add_argument('--sdx2enc', default='/home/claude/work/sdx2enc'); a = p.parse_args()
    o = Path(a.out); o.mkdir(exist_ok=True); art, pics, ids, solid = build(o); snd = sounds(a.squashsnd)
    n, close = write(pics, ids, snd, o / 'LADDER.BIN'); m, secs = music(a.track, a.sdx2enc); (o / 'MUSLAD.BIN').write_bytes(m)
    first = {k: v for k, v in ids.items() if not re.search(r'_\d+$', k)}
    (ROOT / 'launch/ladder241_ids.h').write_text('/* tools/make_ladder241.py: picture and sound numbers in LADDER.BIN; bricks and portraits at 1, 3/4, 1/2, 3/8, 1/4 */\n' +
        ''.join('#define P_%s %d\n' % (k.upper(), v) for k, v in first.items()) + '#define P_MUG %d   /* + 17 * size + fighter (FT_*, 15 Motaro, 16 Shao Kahn) */\n#define P_COUNT %d\n' % (ids['HDKANO_256'], len(pics)) +
        ''.join('#define S_%s %d\n' % (x[0], k) for k, x in enumerate(snd)) + '#define S_COUNT %d\n#define MUSIC_BYTES %d\n' % (len(snd), len(m)))
    print('LADDER.BIN', n, 'bytes (%d for the short view),' % close, len(pics), 'pictures,', len(snd), 'sounds; MUSLAD.BIN', len(m), 'bytes, %.1f s' % secs)
