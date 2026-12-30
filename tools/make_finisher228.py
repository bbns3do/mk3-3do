#!/usr/bin/env python3
"""v228: the fighters' finisher files (fatalities, babality, friendship, animality) from the Win95 overlays, in one step
(v216's and v224's steps: masm2arm --overlay, fatcel216, mkovl216).

  ASM/<X>/<file>.ASM -> finish216_assets/<X>/<file>.BIN, .CEL (31 colours a frame), .Cnn; palette fixups in
  /home/claude/work/f228/fin/fix_<file>.txt (rt/rt_fix.h: tools/fix228.py)

- bank numbers: 15 the first fatality, 16 the second, 17 FXDATA/FATAL, 18 babality, 19 friendship, 20 animality
  (v228: 0-14 are the fighters' own; the old files are renumbered with --renumber)
- frames of a victim's body are drawn with that victim's suit or cut-up palette, not the winner's (DRAWN)
usage: make_finisher228.py FILE [FILE ...] | all | --renumber"""
import collections, json, re, struct, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from who228 import WHO
from fatcel216 import unbetter, row6, unrow6
from convert_fighters63 import palettes
from pick228 import pick
from make_fighter228 import tokens, ref, ASM
W = Path('/home/claude/work/f228/fin'); CHUNK = 16384
SETS = dict(F=15, F1=16, B=18, S=19, A=20)
ART = {}
for k, w in WHO.items(): ART.setdefault(w.art, []).append(k)
CUTS = {}
for k, w in WHO.items(): CUTS.setdefault(w.cut, []).append(k)


def files():
    """file stem -> (fighter, folder, set, victim art or None)"""
    r = {}
    for k, w in WHO.items():
        d = ASM / w.dir
        for f in sorted(d.glob('*.ASM')):
            n = f.stem
            if n == w.base or (n == 'ROB1F1') or n == 'ROB2F1': continue
            m = re.fullmatch(r'(KANOF1|SGF1|RB3F1|LIAF)([A-Z]{2})', n)
            if m: r[n] = (k, w.dir, 15 if m[1] == 'LIAF' else 16, m[2]); continue
            if n == 'SUBZERF1': r[n] = (k, w.dir, 16, None); continue
            r[n] = (k, w.dir, SETS[n[len(w.base):]], None)
    return r


def build(name, report=True):
    k, d, SET, victim = files()[name]; W.mkdir(parents=True, exist_ok=True); s = W / ('chr_%s.s' % name.lower())
    if not s.exists(): subprocess.run([sys.executable, str(R / 'tools/masm2arm.py'), str(ASM / d / (name + '.ASM')), str(s), 'area', '--overlay'], check=True, stdout=subprocess.DEVNULL)
    pals = palettes(R / 'data/mkpalrgb.s'); L, order = tokens(s); P = {x.lower(): x for x in pals}
    part = {}
    for n in order:
        v = L[n]
        if len(v) > 1 and v[0][0] == 'DCDU' and ref(v[0][1][0]).endswith('_IMG') and v[1][0] == 'DCWU':
            w, h = [int(x, 0) for x in v[1][1][:2]]; p = v[2][1][0] if len(v) > 2 and v[2][0] == 'DCDU' and v[2][1][0].lower() in P else None
            part[n] = (ref(v[0][1][0]), w, h, P[p.lower()] if p else None)
    return k, d, SET, victim, s, L, order, part, pals


PRE = {'KA': 'KN', 'SN': 'SB', 'LA': 'LI', 'SG': 'SH'}   # other prefixes the artists used, -> the hat slice's
VICTIM = re.compile(r'(RB2|RB3|[A-Z]{2})(BZZ|FLOAT|NAIL|MOUTH(?!PRO))\d*$')


def suits_of(k, part_name):
    """the suits a frame without a palette of its own is drawn with"""
    m = VICTIM.match(part_name)
    if m:
        c = m[1]
        who = {'RB2': ['robo2'], 'RB3': ['smoke']}.get(c) or CUTS[PRE.get(c, c)]
        if c == 'RB': who = ['robo1', 'robo2', 'smoke'] if m[2] != 'FLOAT' else ['robo1']
        return [p for x in who for p in WHO[x].suits]
    return list(WHO[k].suits)


def convert(name):
    k, d, SET, victim, s, L, order, part, pals = build(name); P = {x.lower(): x for x in pals}
    fam = lambda n: re.sub(r'\d+[A-Z]?$', '', n[:-4] if n.endswith('_SUB') else n); famp = {}
    for n, (_, _, _, p) in part.items():
        if p: famp.setdefault(fam(n), p)
    frame = {n: [ref(x) for op, v in L[n] if op == 'DCDU' for x in v if ref(x) in part] for n in order if n not in part}
    frame = {n: v for n, v in frame.items() if v and not n.startswith('a_')}
    for n in part: frame.setdefault(n, [n])
    # a script's palette: ani_swpal, or the frame before it in the script when that frame's family has one (slave
    # objects and effects keep the palette of the frame that started them)
    swp = {}
    for n in order:
        if n in frame or n in part or 'anitab' in n.lower(): continue
        it = [ref(x) for op, v in L[n] if op == 'DCDU' for x in v]; cur = None
        for j, x in enumerate(it):
            if x == '13' and j + 1 < len(it) and it[j + 1].lower() in P: cur = P[it[j + 1].lower()]
            for q in frame.get(x, ()):
                if part[q][3] or fam(q) in famp: cur = part[q][3] or famp[fam(q)]
                elif cur and not VICTIM.match(q[:-4] if q.endswith('_SUB') else q): swp.setdefault(q, cur)
    img = {}; use = {}; why = {}
    for n, (i, w, h, p) in part.items():
        if i not in L: raise SystemExit('%s: no image %s' % (name, i))
        base = n[:-4] if n.endswith('_SUB') else n
        o = [p] if p else [famp[fam(n)]] if fam(n) in famp else [swp[n]] + suits_of(k, base) if n in swp else suits_of(k, base)
        use.setdefault(i, set()).update(o); img.setdefault(i, (base, w, h)); why[i] = 'own' if p else 'family' if fam(n) in famp else 'script' if n in swp else 'suit'
    ids = {i: j for j, i in enumerate(sorted(img))}; chunks = [bytearray()]; recs = []; err = tot = 0; rep = []
    for i in sorted(ids, key=ids.get):
        n, w, h = img[i]; b = bytes(int(x, 0) & 255 for op, v in L[i] for x in v if op == 'DCB'); px = unbetter(b); st = (w + 3) & ~3
        px += [0] * (st * h - len(px)); rows = [px[y * st:y * st + w] for y in range(h)]
        cnt = collections.Counter(v for r in rows for v in r if v); ps = [pals[p] for p in sorted(use[i])]
        sel, mp = pick(cnt, list(range(256)), ps, 31); slot = {c: j + 1 for j, c in enumerate(sel)}
        sl = [[slot[mp[v]] if v else 0 for v in r] for r in rows]; fd = b''.join(row6(r) for r in sl); o = 0
        for r in sl: got, o = unrow6(fd, o, w); assert got == r, (name, n)
        if len(chunks[-1]) + len(fd) > CHUNK and chunks[-1]: chunks.append(bytearray())
        recs.append(((len(chunks) - 1) << 24 | len(chunks[-1]), w, h, [0] + sel + [0] * (31 - len(sel)))); chunks[-1] += fd
        rgb = lambda p, v: [(p[v] >> z & 31) if v < len(p) else 0 for z in (0, 5, 10)]
        e = sum(c * sum((a - f) ** 2 for a, f in zip(rgb(ps[0], v), rgb(ps[0], mp[v]))) for v, c in cnt.items()); err += e; tot += sum(cnt.values())
        rep.append((n, sorted(use[i]), why[i], len(cnt), round(e / max(1, sum(cnt.values())), 2)))
        if w > 252 or h > 253: print('  %s: big frame %s %dx%d' % (name, n, w, h))
    out = R / 'finish216_assets' / d; out.mkdir(parents=True, exist_ok=True)
    for f in out.glob(name + '.*'): f.unlink()
    (out / (name + '.CEL')).write_bytes(b'CEL7' + struct.pack('>III', len(recs), len(chunks), SET) + b''.join(struct.pack('>IHH', *r[:3]) + bytes(r[3]) for r in recs))
    for j, c in enumerate(chunks): (out / ('%s.C%02d' % (name, j))).write_bytes(c)
    o = []; skip = False; dropped = []
    for l in open(s):
        if l.strip() and not l[0].isspace() and 'EQU' not in l:
            n = l.split()[0]; skip = n in ids
            if skip: o += ['\tALIGN\t4', n, '\tDCD\t0x4D4B3343, %d' % (SET << 16 | ids[n])]; continue
            if n.endswith('_IMG') and L[n] and L[n][0][0] == 'DCB': dropped.append(n); skip = True; continue
        if skip and l.split() and l.split()[0] in ('DCB', 'DCWU', 'DCDU', 'ALIGN'): continue
        o.append(l.rstrip('\n'))
    stub = W / ('stub_%s.s' % name); stub.write_text('\n'.join(o) + '\n'); fx = W / ('fix_%s.txt' % name)
    if fx.exists(): fx.unlink()
    subprocess.run([sys.executable, '/home/claude/work/fat216/mkovl216.py', str(stub), str(out / (name + '.BIN')), '%s\\\\%s.BIN' % (d, name), str(fx)], check=True, stdout=subprocess.DEVNULL)
    (W / ('rep_%s.json' % name)).write_text(json.dumps(rep))
    print('%-9s bank %d %3d frames %6d B, BIN %5d, sq error %.2f/px%s' % (name, SET, len(recs), sum(map(len, chunks)), (out / (name + '.BIN')).stat().st_size, err / tot, ', dropped %s' % dropped if dropped else ''), flush=True)


def renumber():
    F = files(); F.update(FATAL=(None, 'FXDATA', 17, None))
    for f in sorted((R / 'finish216_assets').glob('*/*.CEL')):
        if f.stem not in F: continue
        new = F[f.stem][2]; h = bytearray(f.read_bytes()); old = struct.unpack_from('>I', h, 12)[0]
        if old == new: continue
        struct.pack_into('>I', h, 12, new); f.write_bytes(h); b = bytearray(f.with_suffix('.BIN').read_bytes()); n = 0; o = b.find(b'MK3C')
        while o >= 0:
            v = struct.unpack_from('>I', b, o + 4)[0]; assert v >> 16 == old, (f, o, v); struct.pack_into('>I', b, o + 4, new << 16 | v & 0xffff); n += 1; o = b.find(b'MK3C', o + 4)
        f.with_suffix('.BIN').write_bytes(b); print('%s: bank %d -> %d, %d stubs' % (f.stem, old, new, n))


if __name__ == '__main__':
    F = files(); a = sys.argv[1:]
    if a == ['--renumber']: renumber()
    elif a == ['list']: print(' '.join(F))
    else:
        for n in a: convert(n)
