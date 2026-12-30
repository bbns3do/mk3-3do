#!/usr/bin/env python3
"""v267: new colours, in place, for the banks made before tools/pick228.py: the fight frames of Kung Lao, Sub-Zero and Kano
(15 colours a frame) and Kung Lao's spin and friendship (31); and in every bank the frames that make_fighter228.py and
make_finisher228.py took for player 1's alone: the first stance frame's header names his suit, but player 2 stands in them too.

Their colours were picked by RGB distance (convert_fighters63.py), or in player 1's suit alone (fatcel216.py): blue dots on the
skin of the blue Kung Lao. Here each frame is taken from the Win95 image again and its colours are picked as for the other
fighters: by perceived difference, in all the palettes it is drawn with. Frame numbers, sizes, outlines and chunks stay.
Win95 frames are found by size and outline; every frame must be found.
The select screen's figures likewise.
usage: make sure /home/claude/work/f228 has the overlays (make_fighter228.py, make_finisher228.py); recolor267.py"""
import collections, re, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from convert_fighters63 import palettes
from fatcel216 import unbetter
from make_fighter228 import tokens, ref
from pick228 import pick
from repack_stage62 import unpack_rows
from repack_stage153 import optimal
from who228 import WHO
W = Path('/home/claude/work/f228')
ALL = {'combat112_assets/LAO/LAO.CEL', 'combat112_assets/SUBZERO/SUBZERO.CEL', 'combat112_assets/KANO/KANO.CEL', 'finish216_assets/LAO/LAOF.CEL', 'finish216_assets/LAO/LAOS.CEL'}
PAIR = {p: set(w.suits) for w in WHO.values() for p in w.suits}


def jobs():
    """every bank: (fighter, bank, Win95 source, every frame or only those whose palettes were wrong)"""
    from make_finisher228 import files
    for k, w in WHO.items():
        c = next((R / 'combat112_assets' / w.dir).glob('*.CEL')); yield k, str(c.relative_to(R)), 'chr_%s.s' % c.stem
    for n, (k, d, _, _) in files().items():
        if (R / 'finish216_assets' / d / (n + '.CEL')).exists(): yield k, 'finish216_assets/%s/%s.CEL' % (d, n), 'fin/chr_%s.s' % n.lower()
    for k, c in PSEL.items(): yield k, 'drone202_assets/PSEL%s.CEL' % c, None


def uses(L, order, P, suits):
    """image -> (w, h, palettes it is drawn with), as make_fighter228.build finds them: the part's own, its family's, its script's, the suits"""
    part = {}
    for n in order:
        v = L[n]
        if len(v) > 1 and v[0][0] == 'DCDU' and ref(v[0][1][0]).endswith('_IMG') and v[1][0] == 'DCWU':
            w, h = [int(x, 0) for x in v[1][1][:2]]; p = v[2][1][0] if len(v) > 2 and v[2][0] == 'DCDU' and v[2][1][0].lower() in P else None
            part[n] = (ref(v[0][1][0]), w, h, P[p.lower()] if p else None)
    frame = {n: [ref(x) for op, v in L[n] if op == 'DCDU' for x in v if ref(x) in part] for n in order if n not in part}
    frame = {n: v for n, v in frame.items() if v and not n.startswith(('a_', 'j_'))}
    for n in part: frame.setdefault(n, [n])
    fam = lambda n: re.sub(r'\d+$', '', n[:-4] if n.endswith('_SUB') else n); famp = {}
    for n, q in part.items():
        if q[3]: famp.setdefault(fam(n), q[3])
    swp = collections.defaultdict(set)
    for n in order:
        if n in frame or n in part or 'anitab' in n.lower(): continue
        it = [ref(x) for op, v in L[n] if op == 'DCDU' for x in v]; cur = None; sure = False
        for k, x in enumerate(it):
            if x == '13' and k + 1 < len(it) and it[k + 1].lower() in P: cur = P[it[k + 1].lower()]; sure = True
            for q in frame.get(x, ()):
                if part[q][3]: cur = part[q][3]; sure = False
                if cur: swp[q].add(cur)
                if not cur or not sure: swp[q].add(None)
    r = {}
    for n, (i, w, h, p) in part.items():
        o = {p} if p else {famp[fam(n)]} if fam(n) in famp else set()
        if not o:
            for x in swp.get(n, {None}): o |= {x} if x else set(suits)
        r.setdefault(i, (w, h, set()))[2].update(o)
    both = {i: (w, h, set().union(*[PAIR.get(x, {x}) for x in o])) for i, (w, h, o) in r.items()}
    return both, {i for i in r if both[i][2] != r[i][2]}


CHARS = Path('/home/claude/mk3src_raw/source_windows_final_7_29_96/ASM/CHARS')
PSEL = dict(kano='KANO', sonya='SB', jax='JX', indian='IN', subzero='SZ', swat='SW', lia='LI', robo1='R1', robo2='R2', lao='LAO', tusk='TR', sheeva='SG', shang='ST', liukang='LK')


def psel(who):
    """the select screen's stance and victory pose (make_drones202.py): image -> bytes, (w, h, palettes), the frames to do: those that named one
    suit; every one of the first three fighters' (picked by RGB distance)"""
    from make_drones202 import parse, num
    d = CHARS / ('FEMGORO' if who == 'sheeva' else WHO[who].dir) / 'PSELECT'; img = {}; cur = None; L = {}; own = {}; U = {}
    for op, v in parse([next(d.glob('*.PSI'))]):
        if op == 'label': cur = v; img[cur] = bytearray()
        elif op == 'DB': img[cur] += bytes(num(x) & 255 for x in v)
    fam = lambda n: re.sub(r'\d+_SUB$', '', n); sub = {}
    for op, v in parse([next(d.glob('*.PSX'))]):
        if op == 'label': cur = v
        elif cur and cur.endswith('_SUB'):
            x = v[0].split('-')[0].strip() if op == 'DD' else ''
            if x in img and cur not in sub: sub[cur] = [x]
            elif x.endswith('_P'): own[fam(cur)] = x.lstrip('_')
            elif op == 'DW' and cur in sub and len(sub[cur]) == 1: sub[cur] += [num(v[0]), num(v[1])]
    wrong = set()
    for n, (i, w, h) in sub.items():
        p = own.get(fam(n)); U.setdefault(i, (w, h, set()))[2].update(PAIR.get(p, {p}) if p else WHO[who].suits)
        if p in PAIR or who in ('kano', 'subzero', 'lao') and not p: wrong.add(i)
    return {i: bytes(b) for i, b in img.items()}, U, wrong


def recolor(who, cel, src):
    pals = palettes(R / 'data/mkpalrgb.s'); every = cel in ALL
    if src: L, order = tokens(W / src); U, wrong = uses(L, order, {k.lower(): k for k in pals}, WHO[who].suits); data = lambda i: bytes(int(x, 0) & 255 for op, v in L.get(i, ()) for x in v if op == 'DCB')
    else: img, U, wrong = psel(who); data = lambda i: img.get(i, b'')
    if not every and not wrong: return
    cel = R / cel; h = bytearray(cel.read_bytes()); n = struct.unpack_from('>I', h, 4)[0]; bpp = 6 if h[:4] == b'CEL7' else 4; keep = 31 if bpp == 6 else 15
    raw = {}
    for i, (w, H, p) in U.items():
        b = data(i)
        if not b: continue
        px = unbetter(b); st = (w + 3) & ~3; px += [0] * (st * H - len(px)); rows = [px[y * st:y * st + w] for y in range(H)]
        raw.setdefault((w, H, bytes(v > 0 for r in rows for v in r)), []).append((i, rows, p))
    old = {}; new = {}; seen = {}; changed = 0; done = set(); locs = sorted({struct.unpack_from('>I', h, 16 + 40 * f)[0] for f in range(n) if struct.unpack_from('>H', h, 20 + 40 * f)[0]})
    for f in sorted(range(n), key=lambda f: struct.unpack_from('>I', h, 16 + 40 * f)[0]):
        at = 16 + 40 * f; loc, w, H = struct.unpack_from('>IHH', h, at); c = loc >> 24
        if not w: continue
        if c not in old: old[c] = cel.with_suffix('.C%02d' % c).read_bytes(); new[c] = bytearray()
        k = locs.index(loc) + 1; end = locs[k] & 0xffffff if k < len(locs) and locs[k] >> 24 == c else len(old[c]); enc = old[c][loc & 0xffffff:end]   # as it is (Smoke's spear is not packed)
        try: rows = unpack_rows(old[c], loc & 0xffffff, w, H, bpp)[0]; q = raw.get((w, H, bytes(v > 0 for r in rows for v in r)))
        except Exception: q = None
        if q and (every or q[0][0] in wrong):
            i, src_rows, p = q[0]; done.add(i); cnt = collections.Counter(v for r in src_rows for v in r if v); ps = [pals[x] for x in sorted(p)]
            sel, mp = pick(cnt, list(range(256)), ps, keep); slot = {v: j + 1 for j, v in enumerate(sel)}
            rows = [[slot[mp[v]] if v else 0 for v in r] for r in src_rows]; h[at + 8:at + 40] = bytes([0] + sel + [0] * (31 - len(sel))); changed += 1
            enc = optimal(rows, bpp); assert unpack_rows(enc, 0, w, H, bpp)[0] == rows
        key = (c, w, H, enc)
        if key not in seen: seen[key] = c << 24 | len(new[c]); new[c] += enc
        struct.pack_into('>I', h, at, seen[key])
    assert changed == sum(1 for f in range(n) if struct.unpack_from('>H', h, 20 + 40 * f)[0]) or not every, (cel.name, changed, n); lost = wrong - done
    assert max(map(len, new.values())) <= 16384, {k: len(v) for k, v in new.items()}
    cel.write_bytes(h)
    for c, b in new.items(): cel.with_suffix('.C%02d' % c).write_bytes(b)
    print('%s: %d frames, %d -> %d bytes, largest chunk %d -> %d' % (cel.name, changed, sum(map(len, old.values())), sum(map(len, new.values())), max(map(len, old.values())), max(map(len, new.values()))), 'NOT FOUND %s' % sorted(lost) if lost else '', flush=True)


if __name__ == '__main__':
    for j in jobs():
        if not sys.argv[1:] or sys.argv[1] in j[1]: recolor(*j)
