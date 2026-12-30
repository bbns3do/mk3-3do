#!/usr/bin/env python3
"""v216: a fatality overlay's frames -> 6-bit packed coded cels (CEL7), each frame's
colours chosen with the palette it is drawn with.

Most fatality frames have 50-62 colours; a coded cel shows at most 31 (slot 0 is
transparent). The earlier conversion (mkcel216 then convert_fighters63) folded the
extra colours with the fighter's own palette, also for frames drawn with another one
(Kung Lao's tornado with LAOTOP_P, Sub-Zero's frozen victim and ice with SZICE_P,
the ice breath with ICEBLOW_P, ...), and then cut every frame to 15 colours: the
tornado came out blotchy. Here:

  - each frame's palette is the one its animation draws it with: the palette in its
    own header; else one named in another frame of its family (LAOTOP2..6 after
    LAOTOP1; ICEMANHIT after ICEMAN); else the palette of the frame before the
    family's first appearance in an animation script (BOOM after ICEMAN1); else the
    fighter's palette (BASEPAL);
  - the 31 colours kept are chosen to cover the frame's colours under that palette
    (weighted squared RGB distance, k-medoids refinement), each kept colour an
    existing palette entry, so fades and palette swaps still apply (rep[]);
  - frames with 31 colours or fewer are exact.

Frame numbering is mkcel216's (image labels sorted), so the overlay code built
from the stubbed .s stays valid.

Images reached straight from an entry (ARM_B01: *_IMG, w, h, x, y[, palette]) rather
than through a *_SUB entry (the body parts, rib cage, skull, the cut-in-half pieces)
were left as RLE in the overlay and decoded through the legacy texture path every time
they came back into the cache: --append-img-entries adds them as frames after the _SUB
frames (numbers unchanged for those), and --stub writes their 'MK3C' stubs into the
overlay's stubbed .s, which tools/fat216's mkovl216 then links into the overlay BIN.

v226: --drawn 'SZMOUTH=SZBLU_P,SZBLUGR_P' names the palettes a victim's frames are drawn with. Kano's
skeleton rip and laser hold the other fighter's body in Kano's own files; folded with Kano's palette,
the skin came out with stray white and dark dots (20-30 times the colour error).

usage: fatcel216.py SRC.s BASEPAL SETID OUT.CEL [--img-entries] [--append-img-entries]
                    [--stub STUBBED.s] [--report R.json]
  SRC.s: tools/masm2arm.py output of the Win95 ASM (images not yet stubbed)
  --img-entries: entries whose first word points at *_IMG (FXDATA/FATAL.ASM)
  --stub: only images still present (not stubbed) in STUBBED.s are appended, and
          they are stubbed there in place
"""
import argparse, json, os, re, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHUNK = 16 * 1024


def parse(f):
    lab = {}; cur = []; fresh = False
    for l in open(f):
        if not l.strip(): continue
        if not l[0].isspace():
            if 'EQU' in l: continue
            nm = l.strip()
            if not fresh: cur = []
            cur.append(nm); lab.setdefault(nm, []); fresh = True; continue
        t = l.split(None, 1)
        if t[0] in ('DCDU', 'DCWU', 'DCB') and cur:
            fresh = False
            for nm in cur: lab[nm].append((t[0], [x.strip() for x in t[1].split(',')]))
    return lab


def unbetter(b):
    if b[3] & 63 == 2:   # v228: 256 colours, bytes: expand_simpleRLE (mksony.c); only Stryker's wagon
        n = b[0] | b[1] << 8 | b[2] << 16; k = 4; o = []
        while k < n:
            i = b[k]; k += 1
            if i > 127: o += [b[k]] * (257 - i); k += 1
            else: o += b[k:k + i + 1]; k += i + 1
        return o
    n = (b[0] | (b[1] << 8) | (b[2] << 16)) - 4
    n = n + n // 3 - (b[3] >> 6)
    d = b[4:]; vals = []
    for i in range(0, len(d) - 2, 3):
        c1, c2, c3 = d[i], d[i + 1], d[i + 2]
        vals += [c1 >> 2, (c2 >> 4) | ((c1 << 4) & 0x30), ((c2 << 2) & 0x3c) | (c3 >> 6), c3 & 0x3f]
    vals = vals[:n]; o = []; k = 0
    while k < len(vals):
        i = vals[k]; k += 1
        if i < 32: o += [vals[k]] * (i + 1); k += 1
        else:
            i -= 32; o += vals[k:k + i + 1]; k += i + 1
    return o


def bits_pack(fields):
    acc = 0; n = 0; out = bytearray()
    for v, b in fields:
        acc = (acc << b) | (v & ((1 << b) - 1)); n += b
        while n >= 8: n -= 8; out.append((acc >> n) & 255)
    if n: out.append((acc << (8 - n)) & 255)
    return out


def row6(line):
    f = []; x = 0; sw = len(line)
    while x < sw:
        k = 1
        if line[x] == 0:
            while x + k < sw and k < 64 and line[x + k] == 0: k += 1
            if x + k == sw: break
            f.append((2, 2)); f.append((k - 1, 6))
        else:
            r = 1
            while x + r < sw and r < 64 and line[x + r] == line[x]: r += 1
            if r >= 3: k = r; f += [(3, 2), (k - 1, 6), (line[x], 6)]
            else:
                while x + k < sw and k < 64 and line[x + k] != 0 and not (x + k + 2 < sw and line[x + k] == line[x + k + 1] == line[x + k + 2]): k += 1
                f += [(1, 2), (k - 1, 6)] + [(v, 6) for v in line[x:x + k]]
        x += k
    f.append((0, 8))
    body = bits_pack(f)
    words = max(2, (1 + len(body) + 3) // 4)
    assert words - 2 < 256, 'row too long for an 8-bit offset'
    r = bytearray([words - 2]) + body
    return bytes(r + b'\0' * (words * 4 - len(r)))


def unrow6(data, off, w):
    words = data[off] + 2; nxt = off + words * 4
    bitpos = (off + 1) * 8; line = []
    def rd(b):
        nonlocal bitpos
        v = 0
        for _ in range(b):
            v = (v << 1) | ((data[bitpos >> 3] >> (7 - (bitpos & 7))) & 1); bitpos += 1
        return v
    while len(line) < w:
        t = rd(2)
        if t == 0: break
        n = rd(6) + 1
        if t == 1: line += [rd(6) for _ in range(n)]
        elif t == 2: line += [0] * n
        else: v = rd(6); line += [v] * n
    line += [0] * (w - len(line))
    return line[:w], nxt


def rgb(pal, i):
    v = pal[i] if i < len(pal) else 0
    return (v & 31, (v >> 5) & 31, (v >> 10) & 31)


def choose31(count, pal, also=()):
    """the kept palette entries (<=31) and each colour's kept entry; also: other palettes the
    frame can be drawn with (a player 2 suit), at half the weight"""
    used = sorted(count)
    if len(used) <= 31: return used, {i: i for i in used}
    d = {i: {j: sum((2 if q is pal else 1) * (a - b) ** 2 for q in (pal, *also) for a, b in zip(rgb(q, i), rgb(q, j)))
             for j in used} for i in used}
    def cost(sel): return sum(count[i] * min(d[i][j] for j in sel) for i in used)
    sel = [max(used, key=lambda i: (count[i], -i))]
    while len(sel) < 31:
        sel.append(min((i for i in used if i not in sel), key=lambda i: (cost(sel + [i]), -count[i], i)))
    for _ in range(8):
        cl = {j: [] for j in sel}
        for i in used: cl[min(sel, key=lambda j: (d[i][j], j))].append(i)
        ref = [j if not c else min(c, key=lambda m: (sum(count[i] * d[i][m] for i in c), -count[m], m)) for j, c in cl.items()]
        if cost(ref) >= cost(sel): break
        sel = ref
    sel.sort(key=lambda i: (-count[i], i))
    return sel, {i: min(sel, key=lambda j: (d[i][j], j)) for i in used}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src'); ap.add_argument('basepal'); ap.add_argument('setid', type=int); ap.add_argument('out')
    ap.add_argument('--img-entries', action='store_true'); ap.add_argument('--report')
    ap.add_argument('--append-img-entries', action='store_true'); ap.add_argument('--stub')
    ap.add_argument('--drawn', action='append', default=[], metavar='REGEX=PAL[,PAL2]',
                    help='v226: frames (entry names) drawn with another fighter\'s palette: the victim\'s, not BASEPAL')
    a = ap.parse_args()
    drawn = [(re.compile(x.split('=')[0]), x.split('=')[1].split(',')) for x in a.drawn]
    L = parse(a.src); P = parse(os.path.join(ROOT, 'data/mkpalrgb.s'))
    def palette(name):
        pv = [int(x, 0) for k, vv in P[name] for x in vv]; return pv[1:1 + pv[0]]

    # entries: name -> (img, w, h, explicit palette)
    entries = {}; extra = {}
    for nm, v in L.items():
        if a.append_img_entries and not a.img_entries and not nm.endswith('_SUB') and v and len(v) > 1 and v[0][1] \
                and v[0][1][0].split('-')[0].strip().endswith('_IMG') and v[1][0] == 'DCWU':
            img = v[0][1][0].split('-')[0].strip()
            if img in L:
                w, h = [int(x, 0) for x in v[1][1]][:2]
                pal = v[2][1][0] if len(v) > 2 and v[2][0] == 'DCDU' and v[2][1][0] in P else None
                extra[nm] = (img, w, h, pal)
            continue
        if a.img_entries:
            if not (v and len(v) > 1 and v[0][1] and v[0][1][0].split('-')[0].strip().endswith('_IMG')): continue
            key = nm
        else:
            if not nm.endswith('_SUB'): continue
            key = nm[:-4]
        img = v[0][1][0].split('-')[0].strip()
        if img not in L: continue
        w, h = [int(x, 0) for x in v[1][1]][:2]
        pal = v[2][1][0] if len(v) > 2 and v[2][0] == 'DCDU' and v[2][1][0] in P else None
        entries[key] = (img, w, h, pal)

    primary = set(entries)
    sub_imgs = {e[0] for e in entries.values()}
    for n, e in extra.items():
        if e[0] not in sub_imgs: entries[n] = e
    # animation scripts: label -> list of entry names (in order, commands dropped)
    scripts = []
    cur = None; items = []
    for l in open(a.src):
        if l.strip() and not l[0].isspace():
            if cur is not None and items: scripts.append(items)
            cur = l.split()[0]; items = []
            continue
        t = l.split(None, 1)
        if cur is not None and len(t) > 1 and t[0] == 'DCDU':
            v = t[1].strip().split('-')[0].strip()
            if v in entries: items.append(v)
    if items: scripts.append(items)

    fam = lambda n: re.sub(r'\d+$', '', n)
    explicit = {}
    for n, (_, _, _, p) in entries.items():
        if p and fam(n) not in explicit: explicit[fam(n)] = p
    def family_pal(n):
        f = fam(n)
        if f in explicit: return explicit[f], 'family'
        for g, p in sorted(explicit.items(), key=lambda x: -len(x[0])):
            if f.startswith(g): return p, 'family prefix ' + g
        return None, None
    first_pred = {}
    for s in scripts:
        for k, n in enumerate(s):
            f = fam(n)
            if f in first_pred: continue
            first_pred[f] = s[k - 1] if k else None
    resolved = {}
    for n, (img, w, h, p) in entries.items():
        if p: resolved[n] = (p, 'own header'); continue
        fp, why = family_pal(n)
        if fp: resolved[n] = (fp, why); continue
        pr = first_pred.get(fam(n))
        if pr and fam(pr) != fam(n):
            pp = entries[pr][3] or family_pal(pr)[0]
            if pp: resolved[n] = (pp, 'after ' + pr); continue
        resolved[n] = (a.basepal, 'fighter palette')

    # one frame per image (first entry wins, as mkcel216), numbered by sorted image label
    frames = {}
    def add(names, into):
        for n in sorted(names):
            img, w, h, _ = entries[n]
            if img in frames or img in into: continue
            b = bytes(int(x, 0) & 255 for k, vv in L[img] for x in vv)
            if (b[3] & 0x3f) != 3: continue
            px = unbetter(b); st = (w + 3) & ~3
            if len(px) < st * h: px += [0] * (st * h - len(px))
            into[img] = (n, w, h, [px[y * st:y * st + w] for y in range(h)])
    add(primary, frames)
    order = sorted(frames)
    appended = {}
    if a.append_img_entries:
        stub_text = open(a.stub).read() if a.stub else None
        live = set(re.findall(r'^(\w+_IMG)\s*$', stub_text, re.M)) if stub_text else None
        cand = [n for n in entries if n not in primary and (live is None or entries[n][0] in live)]
        # an image still stubbed-free in STUBBED.s must still carry its pixels there
        if live is not None:
            cand = [n for n in cand if re.search(r'^%s\s*\n\tDC[BDW]' % re.escape(entries[n][0]), stub_text, re.M)]
        add(cand, appended)
        order += sorted(appended); frames.update(appended)

    recs = []; chunks = []; report = []
    for img in order:
        n, w, h, rows = frames[img]
        palname, why = resolved[n]; pal = palette(palname)
        cnt = {}
        for r in rows:
            for v in r:
                if v: cnt[v] = cnt.get(v, 0) + 1
        also = []
        for rx, ps in drawn:
            if rx.match(n): palname, why = ps[0], 'drawn'; pal = palette(palname); also = [palette(x) for x in ps[1:]]; break
        sel, mp = choose31(cnt, pal, also)
        slot = {c: i + 1 for i, c in enumerate(sel)}
        rep = [0] + sel + [0] * (31 - len(sel))
        slots = [[slot[mp[v]] if v else 0 for v in r] for r in rows]
        fd = bytearray()
        for r in slots: fd += row6(r)
        o = 0
        for r in slots:
            got, o = unrow6(fd, o, w); assert got == r, ('encode mismatch', img)
        if not chunks or len(chunks[-1]) + len(fd) > CHUNK: chunks.append(bytearray())
        recs.append(((len(chunks) - 1) << 24 | len(chunks[-1]), w, h, rep))
        chunks[-1] += fd
        changed = sum(c for i, c in cnt.items() if rgb(pal, i) != rgb(pal, mp[i]))
        err = sum(c * sum((x - y) ** 2 for x, y in zip(rgb(pal, i), rgb(pal, mp[i]))) for i, c in cnt.items())
        report.append(dict(frame=len(recs) - 1, entry=n, w=w, h=h, palette=palname, why=why, colours=len(cnt),
                           changed_pixels=changed, opaque=sum(cnt.values()), sq_error=err))
    if a.stub and appended:
        idx = {img: k for k, img in enumerate(order)}
        lines = open(a.stub).read().split('\n'); o = []; i = 0; done = 0
        while i < len(lines):
            l = lines[i]
            if l and not l[0].isspace() and l.strip() in appended:
                k = idx[l.strip()]
                o.append('\tALIGN\t4'); o.append(l)
                o.append('\tDCD\t0x4D4B3343, %d\t; 3DO: cel %d of file %d (v216: fatcel216, pixels converted ahead of time)' % ((a.setid << 16) | k, k, a.setid))
                i += 1; done += 1
                while i < len(lines) and lines[i].split() and lines[i].split()[0] in ('DCB', 'DCW', 'DCWU', 'DCD', 'DCDU'): i += 1
                continue
            o.append(l); i += 1
        assert done == len(appended), (done, len(appended))
        open(a.stub, 'w').write('\n'.join(o))
        print('stubbed %d images in %s' % (done, a.stub))
    hdr = bytearray(b'CEL7' + struct.pack('>III', len(recs), len(chunks), a.setid))
    for off, w, h, rep in recs: hdr += struct.pack('>IHH', off, w, h) + bytes(rep)
    base = a.out[:-4]
    for stale in [f for f in os.listdir(os.path.dirname(a.out) or '.') if re.fullmatch(re.escape(os.path.basename(base)) + r'\.C\d\d', f)]:
        os.unlink(os.path.join(os.path.dirname(a.out) or '.', stale))
    open(a.out, 'wb').write(bytes(hdr))
    for k, c in enumerate(chunks): open(base + '.C%02d' % k, 'wb').write(bytes(c))
    total = len(hdr) + sum(map(len, chunks))
    if a.report: json.dump(dict(frames=report, bytes=total), open(a.report, 'w'), indent=1)
    ch = sum(r['changed_pixels'] for r in report); op = sum(r['opaque'] for r in report)
    print('%s: %d frames, %d chunks, %d bytes; %d of %d pixels show a nearby colour' % (a.out, len(recs), len(chunks), total, ch, op))


if __name__ == '__main__':
    main()
