#!/usr/bin/env python3
"""v228: a fighter's combat bank from the Win95 overlay, in one step (v225's and v227's steps for Kano and Sheeva,
without the 31-colour banks in between).

  chr_X.s (tools/masm2arm.py --overlay of ASM/<X>/<X>.ASM) -> combat112_assets/<DIR>/<DIR>.BIN, .CEL, .Cnn
  and the .BIN's palette fixups (rt/fix228/<DIR>.h)

- every image of the overlay, body frames and projectiles alike, becomes a 4-bit cel, 15 colours chosen by
  perceived difference (CIELAB, tools/pick228.py) in the palettes it is drawn with: the one in its own header, its
  family's or its script's (ani_swpal); else the fighter's two suits
- v253: the two bosses (SIX) as 6-bit cels of 31 colours ('CEL7'); a pixel within 3/31 of the colour on its left takes it (longer runs)
- chunks by use, as tools/make_combat225.py: fight-only, kept for finishers, and 32+ for frames no fight draws
usage: make_fighter228.py WHO [WHO ...] | all"""
import collections, json, re, struct, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from convert_fighters63 import palettes, row4
from repack_stage62 import unpack_rows
from repack_stage153 import optimal
from fatcel216 import parse, unbetter
from pick228 import pick
ASM = Path('/home/claude/mk3src_raw/source_windows_final_7_29_96/ASM'); SDT = '/home/claude/lab164/sdt'
W = Path('/home/claude/work/f228')
#        dir on disc    overlay            set  suits
WHO = {
    'sonya':   ('SONYA', 'SONYA/SONYA', 1, ('SBGREEN_P', 'SBLTBLU_P')),
    'jax':     ('JAX', 'JAX/JAX', 2, ('JAXPRP_P', 'JZXGRN_P')),
    'indian':  ('INDIAN', 'INDIAN/IND', 3, ('INBLU_P', 'INYEL_P')),
    'swat':    ('SWAT', 'SWAT/SWAT', 5, ('OLTBLU_P', 'OBRED_P')),
    'lia':     ('LIA', 'LIA/LIA', 6, ('LPRP_P', 'LBLU_P')),
    'robo1':   ('ROBO1', 'ROBO1/ROBO1', 7, ('R1PAL1_P', 'R1PAL2_P')),
    'robo2':   ('ROBO2', 'ROBO2/ROBO2', 8, ('R2PAL1_P', 'R2PAL2_P')),
    'tusk':    ('TUSK', 'TUSK/TUSK', 10, ('TSKTAN_P', 'TSBLU_P')),
    'shang':   ('SHANG', 'SHANG/SHANG', 12, ('TSYEL_P', 'TSRED_P')),
    'liukang': ('LKANG', 'LKANG/LKANG', 13, ('LKRED_P', 'LKYELO_P')),
    'smoke':   ('ROBO3', 'ROBO3/ROBO3', 14, ('SMOKE1_P', 'SMOKE2_P')),
    'motaro':  ('MOTARO', 'MOTARO/MOTARO', 15, ('MOTARO_P',)),   # v244: the CPU's only; no finishers
    'shaokahn': ('SHAOKAHN', 'SHAOKAHN/SHAO', 16, ('BGPAL1_P',)),   # v245: the CPU's only; his death's pictures (deferred) only after his last round
}
# (bolt: the sparks of a dizzy robot)
# What finishers draw from a fight bank, by who draws it: either fighter, the winner, the loser
BOTH = 'stance walkf turn'.split(); WIN = 'uppercut victory'.split()
LOSE = 'duck hit_lo hit_hi stumble dizzy knockdown getup sweep_fall legged zoomed shook thudd bolt'.split()
DEFER = {'a_scared'} | {k for x in 'abcdefg' for k in ('a_death%s1' % x, 'j_death%s1' % x)} | {'a_dying', 'j_skcycle'}   # v245: Shao Kahn's death
KEEPX = json.loads((R / 'tools/keep228.json').read_text()) if (R / 'tools/keep228.json').exists() else {}   # who: frame names a finisher also drew
CAP = 15600; SIX = {'motaro', 'shaokahn'}   # (a boss has no finisher: fewer, larger chunks, so that he stays under 32)


def tokens(path):
    """label -> [(op, [values])], in file order, and the order"""
    lab = {}; order = []; cur = None
    for l in open(path):
        if not l.strip() or 'EQU' in l: continue
        if not l[0].isspace(): cur = l.split()[0]; lab.setdefault(cur, []); order.append(cur); continue
        t = l.split(None, 1)
        if cur and t[0] in ('DCDU', 'DCWU', 'DCB'): lab[cur].append((t[0], [x.strip() for x in t[1].split(';')[0].split(',')]))
    # a label with nothing under it is another name of the next one (Smoke's a_victory is his a_inviso)
    for i in range(len(order) - 2, -1, -1):
        if not lab[order[i]]: lab[order[i]] = lab[order[i + 1]]
    return lab, order


def ref(v): return re.split(r'[-+]', v.strip('()'))[0].strip()


# Smoke's spear is stored mirrored and unpacked (128 bytes a row): only the end of a cel's rows can be left out, and only
# when they are not packed; the rope is cut at its beginning (Smoke's chest). rt_sprite46_draw turns it back
MIRROR = {'SPEAR1_SUB', 'SPEAR2_SUB', 'SPEAR3_SUB'}


def build(who):
    keep, bpp, cap = (31, 6, 20000) if who in SIX else (15, 4, CAP); d, src, SET, suits = WHO[who]; stem = src.split('/')[1]; W.mkdir(exist_ok=True); s = W / ('chr_%s.s' % src.split('/')[1])
    if not s.exists(): subprocess.run([sys.executable, str(R / 'tools/masm2arm.py'), str(ASM / (src + '.ASM')), str(s), 'area', '--overlay'], check=True)
    pals = palettes(R / 'data/mkpalrgb.s'); L, order = tokens(s); P = {k.lower(): k for k in pals}
    # part records: label -> image, w, h, palette
    part = {}
    for n in order:
        v = L[n]
        if len(v) > 1 and v[0][0] == 'DCDU' and ref(v[0][1][0]).endswith('_IMG') and v[1][0] == 'DCWU':
            w, h = [int(x, 0) for x in v[1][1][:2]]; p = v[2][1][0] if len(v) > 2 and v[2][0] == 'DCDU' and v[2][1][0].lower() in P else None
            part[n] = (ref(v[0][1][0]), w, h, P[p.lower()] if p else None)
    # frames: label -> its part records (a multi-part frame lists several); scripts: labels that list frames
    frame = {n: [ref(x) for op, v in L[n] if op == 'DCDU' for x in v if ref(x) in part] for n in order if n not in part}
    frame = {n: v for n, v in frame.items() if v and not n.startswith(('a_', 'j_'))}   # (v245: j_deatha1 lists pictures directly)
    for n in part: frame.setdefault(n, [n])
    script = {}
    for n in order:
        if n in frame or n in part or 'anitab' in n.lower(): continue
        it = [ref(x) for op, v in L[n] if op == 'DCDU' for x in v]
        if any(x in frame for x in it): script[n] = it
    fam = lambda n: re.sub(r'\d+$', '', n[:-4] if n.endswith('_SUB') else n)
    # the palettes a part is drawn with
    famp = {}
    for n, (_, _, _, p) in part.items():
        if p: famp.setdefault(fam(n), p)
    swp = collections.defaultdict(set)
    for n, it in script.items():
        cur = None; sure = False
        for k, x in enumerate(it):
            if x == '13' and k + 1 < len(it) and it[k + 1].lower() in P: cur = P[it[k + 1].lower()]; sure = True
            if x in frame:
                for q in frame[x]:
                    if part[q][3]: cur = part[q][3]; sure = False
                    if cur: swp[q].add(cur)
                    if not cur or not sure: swp[q].add(None)     # (only ani_swpal is certain: a body frame after a projectile's is the fighter's)
    img = {}; use = {}
    for n, (i, w, h, p) in part.items():
        if i not in L: raise SystemExit('%s: no image %s' % (who, i))
        o = set()
        if p: o = {p}
        elif fam(n) in famp: o = {famp[fam(n)]}
        else:
            for x in swp.get(n, {None}): o |= {x} if x else set(suits)
        use.setdefault(i, set()).update(o)
        if i in img: assert img[i][1:3] == (w, h), (n, i)
        img[i] = (n, w, h)
    ids = {i: k for k, i in enumerate(sorted(img))}
    # which animations draw an image: a script goes on into the next label (Shang Tsung's a_victory into j_st_vic) unless
    # it ends in 0 or an ani_jump (1, label), and into the label it jumps to
    def reach(n, seen):
        while n not in seen:
            seen.add(n); it = [ref(x) for op, v in L[n] if op == 'DCDU' for x in v]
            for k, x in enumerate(it):
                if x == '1' and k + 1 < len(it) and it[k + 1] in L and it[k + 1] not in frame: reach(it[k + 1], seen)
            if not it or it[-1] == '0' or (len(it) > 1 and it[-2] == '1'): return
            k = order.index(n) + 1
            if k == len(order) or order[k] in frame or order[k] in part or 'anitab' in order[k].lower(): return
            n = order[k]
    by = collections.defaultdict(set)
    for n in script:
        seen = set(); reach(n, seen)
        for x in [x for m in seen for x in script.get(m, ())]:
            for q in frame.get(x, ()): by[part[q][0]].add(n)
    tabs = [n for n in order if 'anitab' in n.lower()]
    direct = {ref(x) for t in tabs for op, v in L[t] for x in v}
    recs = {}; err = tot = 0; big = []
    for i, k in ids.items():
        n, w, h = img[i]; b = bytes(int(x, 0) & 255 for op, v in L[i] for x in v if op == 'DCB'); px = unbetter(b); st = (w + 3) & ~3
        px += [0] * (st * h - len(px)); rows = [px[y * st:y * st + w] for y in range(h)]
        if n in MIRROR: rows = [r[::-1] for r in rows]
        if w > 252 or h > 253: big.append((n, w, h))
        cnt = collections.Counter(v for r in rows for v in r if v); ps = [pals[p] for p in sorted(use[i])]
        sel, mp = pick(cnt, list(range(256)), ps, keep); slot = {c: j + 1 for j, c in enumerate(sel)}
        rgb = lambda p, v: [(p[v] >> s & 31) if v < len(p) else 0 for s in (0, 5, 10)]
        red = [[slot[mp[v]] if v else 0 for v in r] for r in rows]
        if who in SIX:
            near = {(v, slot[c]) for v in cnt for c in sel if all(sum((a - e) ** 2 for a, e in zip(rgb(p, v), rgb(p, c))) <= 9 for p in ps)}
            for r, q in zip(rows, red):
                for x in range(1, w):
                    if r[x] and q[x - 1] and (r[x], q[x - 1]) in near: q[x] = q[x - 1]
        enc = optimal(red, bpp)
        assert unpack_rows(enc, 0, w, h, bpp)[0] == red
        if n in MIRROR: enc = b''.join(bytes(r[x] << 4 | r[x + 1] for x in range(0, 256, 2)) for r in ([*r, *[0] * 6] for r in red))
        for r, q in zip(rows, red):
            for v, c in collections.Counter((v, sel[c - 1]) for v, c in zip(r, q) if v).items(): tot += c; err += c * sum((a - e) ** 2 for a, e in zip(rgb(ps[0], v[0]), rgb(ps[0], v[1])))
        recs[k] = (w, h, [0] + sel + [0] * (31 - len(sel)), enc)
    kx = set(KEEPX.get(who, ()))
    def group(i):
        u = {a[2:] for a in by[i]}
        if not u and not part.keys() & direct & {n for n in part if part[n][0] == i} and not by[i]: return 0
        k = {1 if a in BOTH else 4 if a in WIN else 5 if a in LOSE or a.startswith(('fb_', 'afb_')) else 0 for a in u} - {0}
        if img[i][0] in kx or 1 in k or len(k) > 1: return 1
        if k: return k.pop()
        if 'run' in u: return 3
        return 2 if by[i] and by[i] <= DEFER else 0
    g = collections.defaultdict(list)
    for i, k in ids.items(): g[group(i)].append(k)
    chunks = {}; loc = {}; ci = 0; bounds = []   # fight only; the run (Kabal's second fatality); finishers: the winner's, both, the loser's; never in a fight
    for gi in (0, 3, 4, 1, 5, 2):
        if gi in (1, 3, 4, 5) and chunks.get(ci, b'x'): ci += 1   # (v244: Motaro has no run: no empty file)
        if gi == 2: ci = 32
        bounds.append(ci); chunks[ci] = bytearray(); seen = {}
        for k in sorted(g[gi]):
            w, h, rep, enc = recs[k]
            if (w, h, enc) in seen: loc[k] = seen[w, h, enc]; continue
            if len(chunks[ci]) + len(enc) > cap: ci += 1; chunks[ci] = bytearray(); assert ci < 32 or gi == 2, (who, 'over 32 chunks')
            loc[k] = seen[w, h, enc] = ci << 24 | len(chunks[ci]); chunks[ci] += enc
        if gi == 5: top = ci
    out = R / 'combat112_assets' / d; out.mkdir(parents=True, exist_ok=True)
    for f in out.iterdir(): f.unlink()
    (out / (stem + '.CEL')).write_bytes((b'CEL7' if bpp == 6 else b'CEL4') + struct.pack('>III', len(recs), top + 1, SET) +
        b''.join(struct.pack('>IHH', loc[k], recs[k][0], recs[k][1]) + bytes(recs[k][2]) for k in range(len(recs))))
    for c, b in chunks.items():
        if b: (out / ('%s.C%02d' % (stem, c))).write_bytes(b)
    # the stubbed overlay
    o = []; skip = False; dropped = []
    for l in open(s):
        if l.strip() and not l[0].isspace() and 'EQU' not in l:
            n = l.split()[0]; skip = n in ids
            if not skip and n.endswith('_IMG') and L[n] and L[n][0][0] == 'DCB': dropped.append(n); skip = True; continue   # no part record: nothing can draw it
            if skip: o += ['\tALIGN\t4', n, '\tDCD\t0x4D4B3343, %d' % (SET << 16 | ids[n])]; continue
        if skip and l.split() and l.split()[0] in ('DCB', 'DCWU', 'DCDU', 'ALIGN'): continue
        o.append(l.rstrip('\n'))
    left = dropped
    stub = W / ('stub_%s.s' % d); stub.write_text('\n'.join(o) + '\n'); fx = W / ('fix_%s.txt' % d)
    if fx.exists(): fx.unlink()
    subprocess.run([sys.executable, '/home/claude/work/fat216/mkovl216.py', str(stub), str(out / (stem + '.BIN')), '%s\\\\%s.BIN' % (d, stem), str(fx)], check=True, stdout=subprocess.DEVNULL)
    sz = lambda a, b: sum(len(c) for k, c in chunks.items() if a <= k < b)
    B = lambda a, b: sum(1 << c for c in range(a, b)); mask = B(bounds[2], bounds[4]); lose = B(bounds[3], top + 1); run = sum(1 << c for c in range(bounds[1], bounds[2]))
    rep = dict(who=who, frames=len(recs), fight=sz(0, bounds[2]), kept=sz(bounds[2], 32), deferred=sz(32, 99), mask=mask, lose=lose, run=run, bin=(out / (stem + '.BIN')).stat().st_size, err=err / tot, unstubbed=left, big=big,
               names={k: img[i][0] for i, k in ids.items()}, tabs={t: [ref(x) for op, v in L[t] for x in v] for t in tabs})
    (W / ('rep_%s.json' % who)).write_text(json.dumps(rep))
    print('%-8s %3d frames, fight-only 0-%d %6d B, kept %d-%d %6d B, deferred %5d B, header %5d, BIN %5d, mask 0x%08x, sq error %.2f/px%s%s' % (who, len(recs), bounds[2] - 1, rep['fight'], bounds[2], top, rep['kept'], rep['deferred'],
          16 + 40 * len(recs), rep['bin'], mask, rep['err'], ' unused images dropped: %s' % left if left else '', ' BIG %s' % big if big else ''), flush=True)


if __name__ == '__main__':
    for w in (list(WHO) if sys.argv[1:] == ['all'] else sys.argv[1:]): build(w)
