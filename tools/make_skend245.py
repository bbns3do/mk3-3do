#!/usr/bin/env python3
"""v245: the pictures of Shao Kahn's death outside his arena (src/mkend.c shao_kahn_death_fx): his fortress over the city
(skdie1_module: the red storm, the green funnel) and the city without it (skdie2_module), from MKSKEND.ASM and
bkgd/shao/MKSHAO1.MOD, MULTI.TPG (skend_reference). Nothing scrolls there, so the module's planes are put together here.

SKEND.BIN (big-endian): parts, each on a 2048-byte block, listed in rt/skend245_ids.h. Part 0: u16 cels, u16 colours, u32 bytes
before the PLUTs; the records; the PLUTs. Then the packed cels in parts of up to 16 KB. Then "<winner> WINS", fifteen parts like 0
with their pixels behind the PLUTs.
  record, 24 bytes: u32 pixels (part << 24 | offset), u32 PLUT (offset in part 0), s16 x, s16 y, u16 w, u16 h, u16 group, u16 bits, u32 0
groups: 0 the city, 1 the fortress (what the city leaves of it), 2-7 the storm's pictures, 8-15 the funnel's, 16-17 the last two
messages, 18 the winner's name, all where they come to rest
Colours: the storm and the funnel exact; the city in cells of 40 x 24, each its best 31 colours (15 where that is exact).
usage: make_skend245.py [--preview DIR]"""
import argparse, collections, re, struct, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
import make_ladder241 as L
import make_cont243
from repack_stage153 import optimal
from repack_stage62 import unpack_rows
from pick228 import lab as cielab
ROWS = 250                                # ten more than the screen: the ground shakes
num = L.num; WX = 17                      # the camera: worldtlx1..7 centred on planes 355 wide
s16 = lambda v: v - 65536 if v > 32767 else v


class Src:
    def __init__(s):
        s.lab = L.labels(R / 'skend_reference/MKSKEND.s'); s.pages = L.tpg(R / 'skend_reference/MULTI.TPG'); assert len(s.pages) == 5
        s.hdr = [num(x) for x in s.lab['MKSHAO1_HDR']]; s.clt = s.lab['MKSHAO1_CLT']
    def pal(s, n):
        v = s.lab[n]; k = num(v[0]); return np.array([num(x) & 0x7fff for x in v[1:k + 1]] + [0] * 256)[:256]
    def plane(s, mod, oy, ox=-11):
        m = s.lab[mod]; b = [num(x) for x in s.lab[m[3]]]; o = np.full((ROWS, 320), -1, np.int32)
        for i in sorted(range(num(m[2])), key=lambda i: (b[i * 5 + 2], b[i * 5 + 1], -i)):
            x, y, z, f, h = b[i * 5:i * 5 + 5]; p, u, v, w, hh = s.hdr[h * 5:h * 5 + 5]; c = s.pages[p][v:v + hh, u:u + w]
            if f & 0x10: c = c[:, ::-1]
            if f & 0x20: c = c[::-1]
            X, Y = x + ox - WX, y + oy; a, b2, e, g = max(0, X), max(0, Y), min(320, X + w), min(ROWS, Y + hh)
            if a >= e or b2 >= g: continue
            c = c[b2 - Y:g - Y, a - X:e - X]; q = c != 0; o[b2:g, a:e][q] = s.pal(s.clt[f >> 8])[c][q]
        return o
    def img(s, n, pal):
        v = s.lab[n]; w, h = num(v[1]), num(v[2]); t = [num(x) for x in s.lab[n + '_TPG']]; c = s.pages[t[0]][t[2]:t[2] + h, t[1]:t[1] + w]
        return np.where(c > 0, s.pal(pal)[c], -1), s16(eval(v[3])), s16(eval(v[4]))


def cel(a, x, y, group, out, err):
    """a: colours, -1 see-through. Trimmed; index 0 see-through"""
    q = a >= 0
    if not q.any(): return
    r = np.flatnonzero(q.any(1)); c = np.flatnonzero(q.any(0)); y += r[0]; x += c[0]; a = a[r[0]:r[-1] + 1, c[0]:c[-1] + 1]
    n = collections.Counter(int(v) for v in a[a >= 0]); cols = sorted(n); keep = cols
    if len(cols) > 31:           # merge the pair that costs least until 31 are left
        P = {v: LAB[v] for v in cols}; m = {v: v for v in cols}; w = dict(n)
        live = list(cols)
        while len(live) > 31:
            best = min(((float(((P[i] - P[j]) ** 2).sum()) * w[i] * w[j] / (w[i] + w[j]), i, j) for k, i in enumerate(live) for j in live[k + 1:]))
            _, i, j = best; i, j = (i, j) if w[i] >= w[j] else (j, i); w[i] += w[j]; live.remove(j)
            for v in m: m[v] = i if m[v] == j else m[v]
        keep = sorted(live)
        for v in cols: err[0] += n[v] * float(sum((((v >> s) & 31) - ((m[v] >> s) & 31)) ** 2 for s in (0, 5, 10)))
    else: m = {v: v for v in cols}
    err[1] += sum(n.values()); bits = 4 if len(keep) <= 15 else 6; ix = {v: i + 1 for i, v in enumerate(keep)}
    rows = [[0 if v < 0 else ix[m[int(v)]] for v in r] for r in a]; d = optimal(rows, bits); h, w_ = a.shape
    assert unpack_rows(d, 0, w_, h, bits)[0] == rows
    out.append((group, int(x), int(y), w_, h, bits, keep, bytes(d)))


def main():
    global LAB
    ap = argparse.ArgumentParser(); ap.add_argument('--preview'); ap.add_argument('--track', default='/home/claude/mk3disc_raw/Mortal Kombat 3 (USA) (Track 09).bin'); ap.add_argument('--sdx2enc', default='/home/claude/work/sdx2enc'); a = ap.parse_args(); s = Src()
    city, fort, back = s.plane('citymodBMOD', 0x55), s.plane('towermodBMOD', 0x68), s.plane('bgcityBMOD', 0x7a)
    base = np.where(city >= 0, city, back); tower = np.where(city >= 0, -1, fort)
    LAB = {int(v): cielab(int(v)) for v in np.unique(np.concatenate([base.ravel(), tower.ravel()])) if v >= 0}
    out = []; err = [0, 0]
    for g, im in ((0, base), (1, tower)):
        r = np.flatnonzero((im >= 0).any(1)); c = np.flatnonzero((im >= 0).any(0)); H, W = (24, 40) if g == 0 else (24, 48)
        for y in range(r[0], r[-1] + 1, H):
            for x in range(c[0], c[-1] + 1, W): cel(im[y:min(ROWS, y + H), x:x + W], x, y, g, out, err)
    A1, ax, ay = s.img('SSTORM01', 'NUSTORM_P')
    for k, n in enumerate((1, 3, 5, 7, 9, 11)): im, x, y = s.img('SSTORM%02d' % n, 'NUSTORM_P'); cel(im, 95 + ax - x, 8 + ay - y, 2 + k, out, err)       # shao_storm_proc's place
    _, ax, ay = s.img('SKNADO1', 'SKNADO_P')
    for k in range(8): im, x, y = s.img('SKNADO%d' % (k + 1), 'SKNADO_P'); cel(im, 162 + ax - x, 57 + ay - y, 8 + k, out, err)                       # skdie_ani_table's
    text = []                                      # victory_message: "<winner> WINS", then two more, each rising to its place
    T = make_cont243.Text(); wins = re.findall(r'char (txt_\w+)\[\]="([^"]*)"', (R / 'src/mkbonus.c').read_text(errors='replace')); wins = dict(wins)
    order = re.search(r'ochar_winner_text\[\]\s*=\s*\{(.*?)\}', (R / 'src/mkbonus.c').read_text(errors='replace'), re.S)[1]; order = re.findall(r'txt_\w+', order)[:15]; assert len(order) == 15
    for msg, rise in [('SHAO KAHN IS NO MORE', 0x13), ('YOU ARE THE MK3\rCHAMPION', 0xe)] + [(wins[n], 0x19) for n in order]:
        rgb, m, x, y = T.draw(T.lay(0, -1, 160, 240 - 8 * rise, msg)); c = rgb.astype(int); q = np.where(m, c[..., 0] | c[..., 1] << 5 | c[..., 2] << 10, -1)
        for v in np.unique(q[q >= 0]): LAB.setdefault(int(v), cielab(int(v)))
        k = len(text); t = []; [cel(q[:, i:i + 128], x + i, y, 16 + k, t, err) for i in range(0, q.shape[1], 128)]; text.append(t)
    out += text[0] + text[1]; names = text[2:]
    pluts = lambda cs: [tuple(c[6]) + (0,) * ((16 if c[5] == 4 else 32) - 1 - len(c[6])) for c in cs]
    enc = lambda k: struct.pack('>%dH' % (len(k) + 1), 0, *[((v & 31) << 10 | v & 0x3e0 | v >> 10) or 1 for v in k])      # (black as good as: 0 is see-through)
    # parts: 0 the records and the colours; then pixels, up to 16 KB each; then a part for each winner's line, in the same form as 0 with its pixels
    parts = [None, bytearray()]; at = []
    for c in out:
        if len(parts[-1]) + len(c[7]) + 3 > 16384: parts.append(bytearray())
        at.append((len(parts) - 1) << 24 | len(parts[-1])); parts[-1] += c[7] + bytes(-len(c[7]) % 4)
    def table(cs, at, own):
        head = 8 + 24 * len(cs); pl = {}; plb = b''; rec = b''; ks = pluts(cs)
        for k in ks:
            if k not in pl: pl[k] = head + len(plb); plb += enc(k)
        end = head + len(plb); off = 0; px = b''
        for c, k, o in zip(cs, ks, at or [0] * len(cs)):
            if own: o = end + len(px); px += c[7] + bytes(-len(c[7]) % 4)
            rec += struct.pack('>IIhhHHHHI', o, pl[k], c[1], c[2], c[3], c[4], 18 if own else c[0], c[5], 0)
        return struct.pack('>HHI', len(cs), len(plb) // 2, head) + rec + plb + px
    parts[0] = table(out, at, False); parts += [table(t, None, True) for t in names]; n0 = len(parts) - 15; b = b''; offs = []
    for d in parts: offs.append(len(b)); b += bytes(d) + bytes(-len(d) % 2048)
    big = max(len(d) for d in parts[-15:]); plb = parts[0][8 + 24 * len(out):]
    (R / 'skend245_assets').mkdir(exist_ok=True); (R / 'skend245_assets/SKEND.BIN').write_bytes(b)
    (R / 'rt/skend245_ids.h').write_text('/* tools/make_skend245.py: SKEND.BIN: the parts\' blocks (2048 B) and lengths; the last fifteen are the winners\' lines */\n#define SK245_PARTS %d\nstatic const struct {u16 at,n;} sk245_file[SK245_PARTS+15]={%s};\n' %
        (n0, ','.join('{%d,%d}' % (o // 2048, (len(d) + 2047) // 2048) for o, d in zip(offs, parts))))
    by = collections.Counter()
    for c in out: by['city' if c[0] == 0 else 'fortress' if c[0] == 1 else 'storm' if c[0] < 8 else 'funnel' if c[0] < 16 else 'text'] += len(c[7])
    print('SKEND.BIN %d bytes in %d + 15 parts, %d in memory; %d cels, %d bytes of colours, pixels %s; longest winner part %d; city colour error %.2f/px (squared, 5-bit)' % (len(b), n0, sum((len(d) + 2047) // 2048 * 2048 for d in parts[:n0]), len(out), len(plb), dict(by), big, err[0] / err[1]))
    if not (R / 'skend245_assets/MUSYWIN.BIN').exists():       # TRK_YOUWIN: PlayStation track 9, YOUWIN.RAW, after its 2 s of pregap
        x = np.fromfile(a.track, '<i2').reshape(-1, 2)[88200:].astype(np.float64).mean(1); t = make_cont243.tune(x, a.sdx2enc); (R / 'skend245_assets/MUSYWIN.BIN').write_bytes(t); print('MUSYWIN.BIN %d bytes, %.1f s' % (len(t), len(t) / 22050))
    if a.preview:
        import cv2
        def draw(groups):
            o = np.zeros((ROWS, 320, 3), np.uint8)
            for g in groups:
                for c in out:
                    if c[0] != g: continue
                    rows = np.array(unpack_rows(c[7], 0, c[3], c[4], c[5])[0]); p = np.array([[0, 0, 0]] + [[(v >> 10 & 31) * 8, (v >> 5 & 31) * 8, (v & 31) * 8] for v in c[6]])
                    q = rows > 0; sub = o[c[2]:c[2] + c[4], c[1]:c[1] + c[3]]; sub[q[:sub.shape[0], :sub.shape[1]]] = p[rows][:sub.shape[0], :sub.shape[1]][q[:sub.shape[0], :sub.shape[1]]]
            return o
        cv2.imwrite(a.preview + '/skend.png', cv2.resize(np.hstack([draw((2, 8, 0, 1)), draw((5, 12, 0, 1)), draw((0,))]), None, fx=2, fy=2, interpolation=0))


if __name__ == '__main__': main()
