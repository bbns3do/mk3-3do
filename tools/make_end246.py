#!/usr/bin/env python3
"""v246: the ending's files (launch/end246.c): each fighter's story, the page of the gods, the cast, the two team pages, the
thanks, GAME OVER and the arcade kode; from the Win95 source (src/mkend.c says what goes where).

  python3 tools/make_end246.py [--preview DIR]

end246_assets/ (big-endian):
  STORY00.BIN ... STORY14.BIN   two whole screens as the display stores them (320 x 240, 16 bits, pairs of rows woven): the
                 fighter's picture with the first text, and with the second. Every colour is the source's
  PAGES.BIN      five more: the gods; the Rooftop and the Balcony, their planes put together at the camera the scenes keep;
                 GAME OVER (tools/make_cont243.py's picture); the arcade kode's page without its symbols
  END.BIN        what stays in memory: 'EN46', cels, pictures, words of script, sounds, bytes; cel records (24 bytes, as
                 tools/make_skend245.py's); pictures (u16 first cel, u16 cels); scripts; sounds (u32 at, bytes, rate); PLUTs; pixels
launch/end246_ids.h   the numbers of all these, and the scenes' tables
Script, 16-bit words: 0xFE00 | sound: play it; 0xFFFF: the end, the last picture stays; 0xFFFE, n: go on at word n of this script;
else picture, then the ticks it stays"""
import argparse, collections, re, struct, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
import make_ladder241 as L, make_cont243, make_fighter228 as F
from repack_stage153 import optimal
from repack_stage62 import unpack_rows
from fatcel216 import unbetter
from pick228 import pick
from convert_fighters63 import palettes
ASM = Path('/home/claude/mk3src_raw/source_windows_final_7_29_96/ASM'); num = L.num
s16 = lambda v: v - 65536 if v > 32767 else v
SCX = lambda v: int(np.float32(0.8) * np.float32(v)); SCY = lambda v: int(np.float32(0.85) * np.float32(v))
PAL = L.labels(R / 'data/mkpalrgb.s'); T = make_cont243.Text()


def add_font7():                                         # FONT7 (number 1), the small one of pds_centered
    t = (R / 'src/mktext.c').read_text(errors='replace'); b = t[t.index('FNTTPAGE font7_panel_info'):]; b = b[:b.index('};')]
    T.f[1] = [tuple(map(int, x)) for x in re.findall(r'\{FONT7_XOFF\+(\d+),FONT7_YOFF\+(\d+),(\d+),(\d+)\}', b)]; assert len(T.f[1]) == 0x5d - 0x20


# ---------------------------------------------------------------- whole screens
class Scene:
    def __init__(s, asm, pages):
        s.lab = L.labels(R / asm); s.pages = L.tpg(pages)
    def col(s, n):
        v = s.lab.get(n) or PAL[n]; k = num(v[0]); return np.array([num(x) & 0x7fff for x in v[1:k + 1]] + [0] * 256)[:256]
    def plane(s, o, name, ox, oy, world=0):
        m = s.lab[name]; b = [num(x) for x in s.lab[m[3]]]; hdr = [num(x) for x in s.lab[m[4]]]; clt = PAL.get(m[5]) or s.lab[m[5]]
        for i in sorted(range(num(m[2])), key=lambda i: (b[i * 5 + 2], b[i * 5 + 1], -i)):
            x, y, z, f, h = b[i * 5:i * 5 + 5]; p, u, v, w, hh = hdr[h * 5:h * 5 + 5]; c = s.pages[p][v:v + hh, u:u + w]
            if f & 0x10: c = c[:, ::-1]
            if f & 0x20: c = c[::-1]
            X, Y = x + ox - world, y + oy; a, b2, e, g = max(0, X), max(0, Y), min(320, X + w), min(240, Y + hh)
            if a >= e or b2 >= g: continue
            c = c[b2 - Y:g - Y, a - X:e - X]; q = c != 0; o[b2:g, a:e][q] = s.col(clt[f >> 8])[c][q]
    def middle(s, name): return (num(s.lab[name][0]) - 320) // 2
    def floor(s, o, raw, pal, h):                        # mkbkgd.c setup_floor_info: the middle third, its foot at 230 + 12
        a = np.fromfile(R / raw, np.uint8); a = a[:len(a) // 960 * 960].reshape(-1, 960); y = 230 - h; p = s.col(pal)
        for j in range(min(h + 12, len(a), 240 - y)): o[y + j] = p[a[j, 320:640]]
    def image(s, n, pal=None):
        v = s.lab[n]; w, h = num(v[1]), num(v[2]); t = [num(x) for x in s.lab[n + '_TPG']]; c = s.pages[t[0]][t[2]:t[2] + h, t[1]:t[1] + w]
        return np.where(c > 0, s.col(pal or v[5])[c], -1), s16(eval(v[3]) & 0xffff), s16(eval(v[4]) & 0xffff)

def tint(rgb): c = np.rint(rgb).astype(int); return c[..., 0] | c[..., 1] << 5 | c[..., 2] << 10
def print_on(o, letters, shadow):
    rgb, m, x, y = T.draw(letters, shadow); h, w = m.shape; o[y:y + h, x:x + w][m] = tint(rgb)[m]
def screen(o):
    """RGB555 (red low) -> the display's words: rows 0 and 1 woven, then 2 and 3 ..."""
    o = np.maximum(o, 0); v = (o & 31) << 10 | o & 0x3e0 | o >> 10 & 31; d = np.empty((120, 640), '>u2'); d[:, 0::2] = v[0::2]; d[:, 1::2] = v[1::2]; return d.tobytes()

STORY = 'KANO/KANOEND SONYA/SONYAEND JAX/JAXEND INDIAN/INDYEND SUBZERO/SUBEND STRYKER/COPEND SINDEL/SINEND SEKTOR/SEKEND CYRAX/CYRAXEND KUNG/KUNGEND KABAL/KABALEND SHEEVA/SHEVAEND SHANG/SHANGEND KANG/KANGEND SMOKE/SMOKEEND'.split()
MODS = 'kano sonya jax indian subzero swat lia robo1 robo2 lao tusk sheeva shang lkang smoke gods'.split()
def modules(lab, n):
    v = lab[n + 'end_module']; return [(t, s16(eval(v[i + 1]) & 0xffff), s16(eval(v[i + 2]) & 0xffff)) for i, t in enumerate(v) if t.endswith('BMOD')]
def strings():
    """data/mktextdt.s: the texts, carriage return between lines"""
    out = {}; cur = None
    for l in (R / 'data/mktextdt.s').read_text(errors='replace').splitlines():
        if l and not l[0].isspace(): cur = l.split()[0]; continue
        m = re.match(r'\s+DCB\s+(.*)', l)
        if m and cur:
            for a, b in re.findall(r'"([^"]*)"|(\d+)', m[1]):
                if out.get(cur, '').endswith('\0'): break
                out[cur] = out.get(cur, '') + (a if not b else chr(int(b)))
    return {k: v.rstrip('\0') for k, v in out.items()}

def pages(txt):
    s = Scene('end_reference/MKENDDT.s', ASM / 'attract/GODS/GODS.TPG'); g = np.zeros((240, 320), int)
    for m in modules(s.lab, 'gods'): s.plane(g, *m)
    print_on(g, T.lay(1, 0, SCX(0xc7), SCY(0xa6), txt['txt_gods'].rstrip('\r')), False)
    c = Scene('city_reference/MKCITY.s', R / 'city_reference/MULTI.TPG'); roof = np.zeros((240, 320), int)       # dlists_roof, the world 64 down
    far = [(n, x, y - 64) for n, x, y in ((5, -2, 0x6d), (4, 4, 0x38), (3, -40, 0x8d), (2, 0, 0xb4))]
    for n, x, y in far: c.plane(roof, 'mkcity%dBMOD' % n, x, y, c.middle('mkcity%dBMOD' % n))
    c.floor(roof, 'city_reference/ruuf.raw', 'CITYFLR_P', 43); c.plane(roof, 'mkcity1BMOD', 0, 0x29 - 64, c.middle('mkcity1BMOD'))
    c.over = {}                                            # what stands before the storm (baklst7) and before the fire (baklst4)
    for key, first in (('storm', 0), ('burn', 2)):
        m = np.full((240, 320), -1)
        for n, x, y in far[first:]: c.plane(m, 'mkcity%dBMOD' % n, x, y, c.middle('mkcity%dBMOD' % n))
        c.plane(m, 'mkcity1BMOD', 0, 0x29 - 64, c.middle('mkcity1BMOD')); m[187:] = 0; c.over[key] = m >= 0
    t = Scene('soul_reference/MKSOUL.s', R / 'soul_reference/MULTI.TPG'); balc = np.zeros((240, 320), int)       # dlists_tower
    for n, x, y in ((5, 0, 0x30), (4, 0, -8), (3, 6, 0x60), (2, 8, -32)): t.plane(balc, 'BALCONY%dBMOD' % n, x, y, t.middle('BALCONY%dBMOD' % n))
    t.floor(balc, 'soul_reference/balcflr.raw', 'BALCO_P', 64); t.plane(balc, 'BALCONY1BMOD', -40, -18 - 44, t.middle('BALCONY1BMOD'))
    over = tint(make_cont243.pit(T))
    k = Scene('end_reference/MKGRAD.s', ASM / 'attract/GRADIENT/GRADIENT.TPG'); kode = np.zeros((240, 320), int)
    k.plane(kode, 'redmodBMOD', -14, -8)
    print_on(kode, T.lay(0, -1, 160, 0xd0, 'ULTIMATE MK3 ARCADE KODE'), True); print_on(kode, T.lay(1, 0, 160, SCY(0x10) + 16, 'GAME OVER'), True)
    kode[100:100 + SCY(0x15) + 1, 102:102 + 116] = 0x1c                       # arcade_page: make_solid_object, centred
    return s, c, t, k, [g, roof, balc, over, kode]

# ---------------------------------------------------------------- what stays in memory
class Pack:
    def __init__(s): s.cel = []; s.pic = []; s.pix = bytearray(); s.pix_at = {}; s.plut = []; s.script = []; s.snd = []; s.by = collections.Counter()
    def coded(s, rows, bits):
        d = bytes(optimal(rows, bits)); assert unpack_rows(d, 0, len(rows[0]), len(rows), bits)[0] == rows
        if d not in s.pix_at: s.pix_at[d] = len(s.pix); s.pix += d + bytes(-len(d) % 4)
        return s.pix_at[d], len(d)
    def index(s, ix, cols, x, y, group):
        """ix: 0 see-through, n: cols[n - 1]. Trimmed. -> its record's number"""
        r = np.flatnonzero(ix.any(1)); c = np.flatnonzero(ix.any(0)); y += int(r[0]); x += int(c[0]); ix = ix[r[0]:r[-1] + 1, c[0]:c[-1] + 1]
        bits = 4 if len(cols) <= 15 else 6; assert len(cols) <= 31; k = tuple(cols) + (0,) * ((15 if bits == 4 else 31) - len(cols))
        if k not in s.plut: s.plut.append(k)
        o, n = s.coded([[int(v) for v in q] for q in ix], bits); s.by[group] += n
        s.cel.append((o, s.plut.index(k), x, y, ix.shape[1], ix.shape[0], bits)); return len(s.cel) - 1
    def flat(s, im, x, y, group):
        """im: RGB555, -1 see-through; every colour kept, 31 to a cel. -> its cels"""
        a = sorted(int(v) for v in np.unique(im[im >= 0])); out = []
        for j in range(0, len(a), 31):
            c = a[j:j + 31]; ix = np.zeros(im.shape, int)
            for i, v in enumerate(c): ix[im == v] = i + 1
            out.append(s.index(ix, c, x, y, group))
        return out
    def picture(s, cels):
        s.pic.append((cels[0], len(cels))); assert cels == list(range(cels[0], cels[0] + len(cels))); return len(s.pic) - 1
    def text(s, font, spacing, x, y, string, shadow, group):
        """one cel a line, so that long texts only draw the lines in sight"""
        H = T.glyph(font, 'H'); sy = 16 if font == 0 else H[3] + (H[3] >> 1); cels = []
        for k, line in enumerate(string.split('\r')):
            if not line.strip(): continue
            rgb, m, X, Y = T.draw(T.lay(font, spacing, x, y + k * sy, line), shadow); cels += s.flat(np.where(m, tint(rgb), -1), X, Y, group)
        return s.picture(cels)
    def write(s, path):
        head = 24; at_pic = head + 24 * len(s.cel); at_scr = at_pic + 4 * len(s.pic); at_snd = (at_scr + 2 * len(s.script) + 3) & ~3; at_plut = at_snd + 12 * len(s.snd)
        pl = b''; pat = []
        for k in s.plut: pat.append(at_plut + len(pl)); pl += struct.pack('>%dH' % (len(k) + 1), 0, *[((v & 31) << 10 | v & 0x3e0 | v >> 10) or 1 for v in k])
        base = at_plut + len(pl); d = b''; snd = bytearray(); sat = []
        for b, r in s.snd: sat.append(base + len(s.pix) + len(snd)); snd += b + bytes(-len(b) % 4)
        for o, p, x, y, w, h, bits in s.cel: d += struct.pack('>IIhhHHHHI', base + o, pat[p], x, y, w, h, 0, bits, 0)
        d += b''.join(struct.pack('>HH', *p) for p in s.pic) + struct.pack('>%dH' % len(s.script), *s.script); d += bytes(at_snd - head - len(d))
        d += b''.join(struct.pack('>III', a, len(b), r) for a, (b, r) in zip(sat, s.snd)) + pl + bytes(s.pix) + bytes(snd)
        d = struct.pack('>4s5I', b'EN46', len(s.cel), len(s.pic), len(s.script), len(s.snd), head + len(d)) + d; path.write_bytes(d + bytes(-len(d) % 2048)); return len(d)

# ---------------------------------------------------------------- the cast
SRC = dict(kano='KANO/KANO', subzero='SUBZERO/SUBZERO', lao='LAO/LAO', sheeva='SHEEVA/SHEEVA', **{k: v[1] for k, v in F.WHO.items()})
CHARS = 'kano sonya jax indian subzero swat lia robo1 robo2 lao tusk sheeva shang liukang smoke - shaokahn'.split()
SUIT = dict(kano='KANORED_P', subzero='SZBLU_P', lao='KUNG_P', sheeva='FGRED_P', **{k: v[3][0] for k, v in F.WHO.items()})
OWN = {}                                                  # ochar_sound(n): the two the game-over bank has
ANIM_VICTORY, ANIM_JUMPUP, ANIM_RUN = 0x0d, 0x16, 0x3e; FEET, STEP, BANG, AXE = 134, (132, 133, 134, 135), 211, 218
SND = [132, 133, 134, 135, 211, 218, 352]

class Guy:
    """one fighter's overlay and the animation commands of src/mkani.c do_next_a9_frame, played tick by tick"""
    def __init__(s, who, pack, step):
        s.who = who; s.p = pack; s.step = step; f = F.W / ('chr_%s.s' % SRC[who].split('/')[1]); s.L, s.order = F.tokens(f); s.made = {}
        if not f.exists(): raise SystemExit('no ' + str(f))
        t = [n for n in s.order if 'anitab1' in n.lower()][0]; s.tab = [F.ref(x) for op, v in s.L[t] for x in v]
        s.flat = []; s.at = {}; seen = set()
        for n in s.order:
            s.at[n] = len(s.flat)
            if id(s.L[n]) in seen: s.at[n] = next(s.at[m] for m in s.order if s.L[m] is s.L[n]); continue
            seen.add(id(s.L[n])); s.flat += [F.ref(x) if op == 'DCDU' else None for op, v in s.L[n] for x in v]
        for i in range(len(s.order) - 2, -1, -1):          # two names of one place
            if s.L[s.order[i]] is s.L[s.order[i + 1]]: s.at[s.order[i]] = s.at[s.order[i + 1]]
        s.pal = palettes(R / 'data/mkpalrgb.s'); s.low = {k.lower(): k for k in s.pal}; s.pos = (0, 0)
    def part(s, n, own):
        v = s.L[n]; w, h, ax, ay = [s16(eval(x) & 0xffff) for x in v[1][1][:4]]; b = bytes(int(x, 0) & 255 for op, q in s.L[F.ref(v[0][1][0])] for x in q if op == 'DCB'); px = unbetter(b); st = (w + 3) & ~3
        px += [0] * (st * h - len(px)); a = np.array(px[:st * h]).reshape(h, st)[:, :w]; q = v[2][1][0].lower() if len(v) > 2 and v[2][0] == 'DCDU' else ''
        return a, ax, ay, s.pal[s.low[q]] if own and q in s.low else s.pal[SUIT[s.who]]
    def cels(s, n, own, dx, dy):
        """a frame (its parts put together) or a flame; 15 colours by perceived difference, as the fights' pictures"""
        parts = [n] if s.L[n][0][0] == 'DCDU' and F.ref(s.L[n][0][1][0]).endswith('_IMG') else [F.ref(x) for op, v in s.L[n] if op == 'DCDU' for x in v if F.ref(x) not in ('0',)]
        P = [s.part(q, own) for q in parts]; pal = P[0][3]; x0 = min(-p[1] for p in P); y0 = min(-p[2] for p in P); W = max(p[0].shape[1] - p[1] for p in P) - x0; H = max(p[0].shape[0] - p[2] for p in P) - y0
        ix = np.zeros((H, W), int)
        for a, ax, ay, _ in P: q = a != 0; ix[-ay - y0:-ay - y0 + a.shape[0], -ax - x0:-ax - x0 + a.shape[1]][q] = a[q]
        c = collections.Counter(int(v) for v in ix[ix > 0]); sel, m = pick(c, list(range(256)), [pal]); lut = np.zeros(256, int)
        for v in c: lut[v] = sel.index(m[v]) + 1
        return s.p.index(lut[ix], [pal[v] if v < len(pal) else 0 for v in sel], x0 + dx, y0 + dy, 'cast')
    def show(s, frame, slave):
        k = (frame, slave, s.pos)
        if k not in s.made:
            c = [s.cels(frame, False, *s.pos)] + ([s.cels(slave, True, *s.pos)] if slave else []); s.made[k] = s.p.picture(c)       # the slave in front (FRONT_Z + 1)
        return s.made[k]
    def next(s):
        """do_next_a9_frame -> 'end', 'go on', 'sleep'"""
        while True:
            v = s.flat[s.pc]; s.pc += 1
            if v == '0': return 'end'
            c = int(v) if v.isdigit() else -1; arg = lambda: s.flat[s.pc]
            if c == 1: s.pc = s.at[arg()]
            elif c == 5: s.frame = arg(); s.pc += 1; return 'go on'
            elif c == 6:
                assert arg() == '8', (s.who, 'calla', arg()); s.pc += 1; s.sound('step')
            elif c in (11, 12, 14):
                s.slave = arg(); s.pc += 1
                if c == 14: return 'sleep'
            elif c == 15: assert (s.who, arg()) == ('swat', '5'), s.who; s.pc += 1; s.sound(BANG)
            elif c > 0: raise SystemExit('%s: command %d' % (s.who, c))
            else: s.frame = v; return 'sleep'
    def sound(s, n): s.ev.append(('s', n))
    def sleep(s, n):
        now = s.show(s.frame, s.slave)
        if s.ev and s.ev[-1][0] == 'p' and s.ev[-1][1] == now: s.ev[-1] = ('p', now, s.ev[-1][2] + n)
        else: s.ev.append(('p', now, n))
        s.t += n
    def begin(s, anim=None):
        if anim is not None: s.ev = []; s.t = 0; s.frame = s.slave = None; s.pc = s.at[s.tab[anim]]
    def through(s, speed, limit=260):                      # mframew
        while s.t < limit:
            r = s.next()
            if r == 'end': return
            if r == 'sleep': s.sleep(speed)
    def script(s):
        """-> its first word in the pack"""
        at = len(s.p.script); o = []
        for e in s.ev:
            if e[0] == 's': o += [0xFE00 | (0x80 if e[1] == 'step' else SND.index(e[1]))]
            else:
                n = e[2]
                while n > 0: o += [e[1], min(n, 200)]; n -= 200
        s.p.script += o + [0xFFFF]; return at

def bow(who, p, step=0):
    """take_a_bow, ending_victory_animation, run_away: three scripts"""
    g = Guy(who, p, step); out = []
    g.begin(ANIM_JUMPUP)                                   # its second picture on the way up; then next_anirate, three ticks each, stopping on the last
    g.pc += 1; g.next(); g.sleep(20)
    while g.flat[g.pc] != '0' and g.t < 60: r = g.next(); g.sleep(3)
    out.append(g.script()); g.begin(ANIM_VICTORY)
    if who == 'sonya': g.through(5); g.sleep(12); g.through(4)
    elif who == 'indian': g.through(5); g.sleep(8); g.sound(AXE); g.next(); g.sleep(9); g.through(6)
    elif who == 'swat':
        g.through(6); top = g.at[g.tab[ANIM_VICTORY]]
        for k in range(3):
            g.sleep(6); g.pc = top
            while g.flat[g.pc] != '0': g.pc += 1
            g.pc += 1; g.through(2)
        g.slave = None; g.through(6)
    elif who == 'shang': g.through(5)                 # (his flames go on until he runs)
    else: g.through({'kano': 4, 'jax': 6, 'lia': 4, 'tusk': 7, 'sheeva': 7, 'shaokahn': 7}.get(who, 5))
    if g.t == 0 or g.ev[-1][0] != 'p': g.sleep(1)
    g.sleep(1); out.append(g.script()); vt = g.t
    if who == 'shaokahn': out.append(0)                    # the scene ends before he would
    else: g.begin(ANIM_RUN); g.through(3, 66); out.append(g.script())
    return out, vt

CAST = [(('txt_rich', 160),), (0, 90), (10, 230)], [(('txt_kerri', 80), ('txt_johnp', 240)), (1, 86), (2, 238)], [(('txt_tony', 80), ('txt_mike', 240)), (9, 86), (5, 236)], \
    [(('txt_sal1', 160),), (3, 86), (7, 246)], [(('txt_turk', 160),), (4, 86), (12, 230)], [(('txt_lia', 80), ('txt_wong', 240)), (6, 70), (13, 234)], [(('txt_sal2', 160),), (8, 74), (14, 230)], [(('txt_brian', 160),), (16, 160)]
TX, TY = SCX(0x6a) - 76, SCY(0x66) - 80; NY = SCY(0xdd) + 20
ARCADE = [([('txt_ed', SCX(0x90)), ('txt_johnt', SCX(0x108))], [('T_ED', TX, TY), ('T_TOBIAS', TX + SCX(101), TY + SCY(9))]), ([('txt_steve', SCX(0xc8))], [('T_BERAN', TX + SCX(46), TY - SCY(19))]),
          ([('txt_dan', SCX(0xc8))], [('T_DFORDEN', TX - SCX(50), TY - SCY(34))]), ([('txt_tonyg', SCX(0x90) - 10), ('txt_dave', SCX(0x108) + 10)], [('T_GOSKIE', TX + SCX(16), TY - SCY(59)), ('T_MICHIC', TX + SCX(79), TY - SCY(61))]),
          ([('txt_johnv', SCX(0xc8))], [('T_JOHNV', TX + SCX(154), TY - SCY(42))])]
SONY = [([('txt_markm', 160)], [('a_MARK', 0, 0)]), ([('txt_greg', 160)], [('a_GREG', 100, -6)]), ([('txt_david', 160)], [('a_DAVE', 48, -22)]), ([('txt_markg', 160)], [('a_GUIDO', -57, -29)]),
        ([('txt_scott', 160)], [('a_SCOTT', 79, -60)]), ([('txt_rob', 160)], [('a_ROB', 4, -70)])]

def unpackbits(b, n):                                    # the photographs: four bytes, then runs of bytes
    k = 4; o = []
    while len(o) < n:
        c = b[k]; k += 1
        if c < 128: o += b[k:k + c + 1]; k += c + 1
        elif c > 128: o += [b[k]] * (257 - c); k += 1
    return o

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--preview'); ap.add_argument('--squashsnd', default='/home/claude/work/squashsnd215'); a = ap.parse_args()
    O = R / 'end246_assets'; O.mkdir(exist_ok=True); add_font7(); txt = strings(); shots = []
    lab = L.labels(R / 'end_reference/MKENDDT.s')
    for k, t in enumerate(STORY):
        s = Scene('end_reference/MKENDDT.s', ASM / ('attract/END/%s.TPG' % t)); m = modules(s.lab, MODS[k]); d = b''; assert len(m) == 3
        for w in (1, 2):
            # v271: in the middle of the screen. The source has the stone frame's middle at column 153 and the texts between 145 and 158
            o = np.zeros((240, 320), int); s.plane(o, m[0][0], m[0][1] + 7, m[0][2]); o[232:] = o[178:186]      # v262: the stone ends at row 232; it repeats every 54
            n = 4; o[:, :n] = o[:, 306:306 + n]; o[33:71, :n] = o[33:71, n:2 * n][:, ::-1]      # it begins at column 4 now; it repeats every 51; the grooves on the left are at other rows
            z = np.zeros((240, 320), int); s.plane(z, *m[w]); x = np.where(z.any(0))[0]; dx = (320 - int(x[0]) - int(x[-1])) // 2; assert x[0] + dx >= 0 and x[-1] + dx < 320
            s.plane(o, m[w][0], m[w][1] + dx, m[w][2]); d += screen(o); shots.append(o)
        (O / ('STORY%02d.BIN' % k)).write_bytes(d)
    gods, city, tower, grad, pg = pages(txt); (O / 'PAGES.BIN').write_bytes(b''.join(screen(o) for o in pg)); shots += pg
    p = Pack(); H = []; D = lambda n, v: H.append('#define %s %d' % (n, v))
    # the Rooftop's fires and storm, the Balcony's torches: each picture where its first one's place puts it
    def loop(sc, names, x, y, world, over=None):
        _, ax, ay = sc.image(names[0]); out = []
        for n in names: 
            im, bx, by = sc.image(n, sc.lab[names[0]][5]); X, Y = x + ax - bx - world, y + ay - by
            if over is not None:
                for j in range(im.shape[0]):
                    for i in range(im.shape[1]):
                        if not (0 <= Y + j < 240 and 0 <= X + i < 320) or over[Y + j, X + i]: im[j, i] = -1
            out.append(p.picture(p.flat(im, X, Y, 'scenery')))
        return out
    st = loop(city, ['CSTORM%02d' % n for n in (1, 3, 5, 7, 9, 11)], SCX(0xa8) + 34, SCY(0x30) + 20 - 64, city.middle('mkcity4BMOD'), city.over['storm']); bu = loop(city, ['BURNING%d' % n for n in range(1, 9)], SCX(0x43) + 28, SCY(0x96) + 33 - 64, city.middle('mkcity4BMOD'), city.over['burn'])
    to = loop(tower, ['BALFIRE%d' % n for n in range(1, 7)], 0xc9, 0x51, tower.middle('BALCONY1BMOD')); D('P_STORM', st[0]); D('P_BURN', bu[0]); D('P_TORCH', to[0])
    D('P_CASTTITLE', p.text(0, -1, SCX(0xc8), SCY(0x30), 'MK3 CAST OF CHARACTERS', True, 'text'))
    rows = []; info = []
    for (names, *guys) in CAST:
        t = [p.text(1, 0, x, 0x20, txt[n], True, 'text') for n, x in names]; assert t == list(range(t[0], t[0] + len(t))); g = []
        for c, x in guys:
            s, vt = bow(CHARS[c], p); g.append((x, c, *s)); info.append((CHARS[c], vt))
        g += [(0, 0, 0, 0, 0)] * (2 - len(g)); rows.append('{%d,%d,{%s}}' % (t[0], len(t), ','.join('{%d,%d,%d,%d,%d}' % q for q in g)))
    ofs = re.search(r'short ochar_ground_offsets\[\] = \{(.*?)\};', (R / 'src/mkguys.c').read_text(errors='replace'), re.S)[1]; ofs = [eval(x.replace('SCY', 'SCY_')) for x in re.findall(r'^\s*(SCY\(0x[0-9a-f]+\)(?:-\d+)?)', ofs, re.M)] if 0 else [SCY(int(x, 16)) - int(y or 0) for x, y in re.findall(r'SCY\((0x[0-9a-f]+)\)(?:-(\d+))?', ofs)]; assert len(ofs) == 18
    H.append('typedef struct { short x, who; unsigned short up, win, run; } Guy;\nstatic const struct { short names, n; Guy g[2]; } cast[8] = {%s};' % ','.join(rows))
    H.append('static const short feet[18] = {%s};   /* mkguys.c ochar_ground_offsets */' % ','.join(map(str, ofs)))
    # the two team pages
    tl = L.labels(R / 'end_reference/MKDTEAM.s'); fl, _ = F.tokens(R / 'end_reference/MKDTEAM.s')
    def face(n, x, y):
        v = tl[n]; w, h = num(v[1]), num(v[2]); im = [int(q, 0) & 255 for op, l in fl[F.ref(v[0])] for q in l if op == 'DCB']; q = tl[v[5]]; k = num(q[0]); pal = [num(c) for c in q[1:k + 1]] + [0] * 256; st = (w + 3) & ~3
        ix = np.array((unpackbits(im, st * h) if n[0] == 'a' else unbetter(bytes(im)) + [0] * st * h)[:st * h]).reshape(h, st)[:, :w]; o = np.array([(c & 0x7fff) if c else -1 for c in pal[:256]])[ix]
        return p.picture(p.flat(o, 64 + x, 104 + y - 8, 'faces'))
    team = []
    for title, tab in (('MORTAL KOMBAT 3 DESIGN TEAM', ARCADE), ('MK3 SONY DEVELOPMENT TEAM', SONY)):
        ti = p.text(1, 0, SCX(0xc8), SCY(0x18), title, False, 'text'); e = []
        for names, faces in tab:
            t = [p.text(1, 0, x, NY - 8, txt[n], False, 'text') for n, x in names]; f = [face(*q) for q in faces]; e.append('{%d,%d,%d,%d}' % (t[0], len(t), f[0], len(f)))
        team.append('{%d,%d,{%s}}' % (ti, len(e), ','.join(e + ['{0,0,0,0}'] * (6 - len(e)))))
    H.append('static const struct { short title, n; struct { short names, nn, face, nf; } e[6]; } team[2] = {%s};' % ','.join(team))
    # the thanks: y counts from where each text starts (255)
    th = [(p.text(1, 0, SCX(0xc8), 0, txt[n], False, 'text'), t) for n, t in (('txt_execs', 0xd8), ('txt_ssr', 0x60), ('txt_voices', 0x160), ('txt_testers', 0x170), ('txt_scea', 0x60), ('txt_thanx_alot', 0x120))]
    H.append('static const struct { short text, ticks; } thanks[6] = {%s};' % ','.join('{%d,%d}' % q for q in th))
    # the arcade kode's symbols
    im = []; fk, _ = F.tokens(R / 'end_reference/MKGRAD.s')
    for n in [F.ref(x) for x in grad.lab['smoke_symbol_table'] if F.ref(x) != '0'][:10]:
        v = grad.lab[n]; w, h = num(v[1]), num(v[2]); b = bytes(int(q, 0) & 255 for op, l in fk[F.ref(v[0])] for q in l if op == 'DCB'); q = grad.lab[v[5]]; k = num(q[0]); pal = [num(c) for c in q[1:k + 1]] + [0] * 256; st = (w + 3) & ~3
        ix = np.array((unbetter(b) + [0] * st * h)[:st * h]).reshape(h, st)[:, :w]; cnt = collections.Counter(int(v) for v in ix[ix > 0]); sel, m = pick(cnt, list(range(256)), [pal], 31); lut = np.zeros(256, int)
        for v2 in cnt: lut[v2] = sel.index(m[v2]) + 1
        im.append((p.picture([p.index(lut[ix], [pal[c] & 0x7fff for c in sel], 0, 0, 'kode')]), w))
    D('P_SYMBOL', im[0][0]); D('SYMBOLS', len(im)); H.append('static const unsigned char symbol_w[%d] = {%s};' % (len(im), ','.join(str(w) for _, w in im)))
    make_cont243.A.BANKS[:] = ['gameover']; bank = make_cont243.A.load_match(make_cont243.WIN + '/lcd', make_cont243.WIN + '/MK3SOUND.LST')
    for n in SND:
        e = bank[n]; x = e['pcm'].astype(np.float64); f = min(64, len(x)); x[-f:] *= np.linspace(1, 0, f); x = np.concatenate([np.clip(np.rint(x), -32768, 32767), np.zeros(16 + (-(len(x) + 16)) % 4)]).astype('<i2')
        p.snd.append((subprocess.run([a.squashsnd], input=x.tobytes(), capture_output=True, check=True).stdout, e['rate']))
    D('S_STEP', 0); D('S_BELL', 6); D('S_COUNT', 7); size = p.write(O / 'END.BIN'); big = max(len(p.script), 1)
    (R / 'launch/end246_ids.h').write_text('/* tools/make_end246.py: the pictures, sounds and scripts of END.BIN, and the scenes\' tables */\n' + '\n'.join(H) + '\n')
    print('END.BIN %d bytes: %d cels, %d pictures, %d PLUTs, pixels %s, sounds %d; scripts %d words; victory ticks %s' % (size, len(p.cel), len(p.pic), len(p.plut), dict(p.by), sum(len(b) for b, _ in p.snd), big, info))
    if a.preview:
        import cv2, pickle
        rgb = lambda o: (np.stack([o >> 10 & 31, o >> 5 & 31, o & 31], -1) * 8 * (o >= 0)[..., None]).astype(np.uint8)
        cv2.imwrite(a.preview + '/pages.png', np.hstack([rgb(o) for o in pg])); pickle.dump((p.cel, p.pic, p.plut, bytes(p.pix), p.script, H), open(a.preview + '/pack.pkl', 'wb'))

if __name__ == '__main__': main()
