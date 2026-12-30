"""v216 (visual change, approved by the user): chosen 6-bit cells of the Graveyard's far layer
(G139) are cut to 15 colours and stored 4-bit, in place.

A 4-bit pixel costs the CEL engine about a third less to draw than a 6-bit one (CELBENCH v215:
33.6 against 49.9 ns), and the cells get smaller. The 15 colours are chosen as for the other
arenas' 4-bit layers (make_stage168.reduce15: weighted k-medoids on 5-bit RGB, starting from the
most used colours; every other colour maps to its nearest kept one). Kept colours stay palette
codes, so fades still work on them.

Colours for the choice come from the bank's R135 section (the static palettes, in the order the
stage registers them; a far cell's code c is palette (c-1)>>6, entry (c-1)&63).

Runs at build time before farmirror215 (which then mirrors the new 4-bit cells).
usage (from tools/build_windows.py): far4(bank_bytes, g139_offset, g135_offset, cells) -> (bank bytes, report)
standalone: far4_216.py BANK.BIN HEADER.h OUT.BIN --cells 0,1
"""
from pathlib import Path
import argparse, re, struct, sys, collections

sys.path.insert(0, str(Path(__file__).resolve().parent))
from _pack_grave import pack
from make_cull165 import unpack


# copied from make_stage168.py (importing it runs that tool's stage selection)
def reduce15(counts, pal):
    """v201: the 15 colours of a palette that best stand for all of its pixels (weighted
    k-medoids on 5-bit RGB, starting from the most used); every other colour maps to its
    nearest kept one. Kept colours are palette entries, so fades still work on them."""
    cs = sorted((c for c in counts if c), key=lambda c: (-counts[c], c))
    c5 = lambda v: (v & 31, (v >> 5) & 31, (v >> 10) & 31)
    d = {(a, b): sum((x - y) ** 2 for x, y in zip(c5(pal[a]), c5(pal[b]))) ** 0.5 for a in cs for b in cs}
    cost = lambda k: sum(counts[c] * min(d[c, m] for m in k) for c in cs)
    keep = cs[:15]; best = cost(keep); better = True
    while better:
        better = False
        for i in range(15):
            for c in cs:
                if c in keep: continue
                t = keep[:i] + [c] + keep[i + 1:]; v = cost(t)
                if v < best - 1e-9: keep, best, better = t, v, True
    near = {c: min(keep, key=lambda m: (d[c, m], m)) for c in cs}
    return keep, near



def r135_colours(blob, g135):
    magic, one, five, nn, descoff, paloff, dataoff, ln = struct.unpack('>4s7I', blob[g135:g135 + 32])
    assert magic == b'R135', 'far4_216: no R135 at the header offset'
    return [struct.unpack('>64H', blob[paloff + 128 * k:paloff + 128 * k + 128]) for k in range(nn)]


def far4(raw, g139, g135, which):
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    magic, mode, count, x7, y7, fx, fy, co = struct.unpack('>4s7I', blob[g139:g139 + 32])
    assert magic == b'G139', 'far4_216: no G139 at the header offset'
    pals = r135_colours(blob, g135)
    rgb = lambda code: pals[(code - 1) >> 6][(code - 1) & 63] if code else 0
    report = []
    for i in which:
        assert i < count, 'far4_216: no far cell %d' % i
        q = co + 84 * i
        x, y, w, h, bpp, pad, off, nb = struct.unpack('>6H2I', blob[q:q + 20])
        rep = list(struct.unpack('>32H', blob[q + 20:q + 84]))
        if bpp != 6:
            report.append(dict(cell=i, skipped='bpp %#x' % bpp)); continue
        v, _, lens = unpack(bytes(blob[off:off + nb + 8]), w, h, bpp)
        assert sum(lens) == nb
        counts = collections.Counter(int(t) for t in v.ravel() if t)
        pal = {k: rgb(rep[k]) for k in counts}
        if len(counts) > 15:
            keep, near = reduce15(counts, pal)
        else:
            keep, near = sorted(counts), {k: k for k in counts}
        keep = sorted(keep, key=lambda k: (-counts[k], k))
        slot = {k: j + 1 for j, k in enumerate(keep)}
        rows = [[slot[near[int(t)]] if t else 0 for t in r] for r in v]
        data = bytes(pack(rows, 4))
        dv, _, dl = unpack(data + bytes(8), w, h, 4)
        assert sum(dl) == len(data) and [[int(t) for t in r] for r in dv] == rows
        assert len(data) <= nb, 'far4_216: cell %d grew' % i
        blob[off:off + nb] = bytes(nb); blob[off:off + len(data)] = data
        newrep = [0] + [rep[k] for k in keep]; newrep += [0] * (32 - len(newrep))
        blob[q:q + 84] = struct.pack('>6H2I32H', x, y, w, h, 4, pad, off, len(data), *newrep)
        c5 = lambda c: (c & 31, (c >> 5) & 31, (c >> 10) & 31)
        dist = lambda a, b: sum((s - t) ** 2 for s, t in zip(c5(pal[a]), c5(pal[b]))) ** 0.5
        moved = [k for k in counts if near[k] != k]
        report.append(dict(cell=i, w=w, h=h, colours=(len(counts), len(keep)), bytes=(nb, len(data)),
                           pixels=sum(counts.values()), changed=sum(counts[k] for k in moved),
                           mean_shift=round(sum(counts[k] * dist(k, near[k]) for k in moved) / max(1, sum(counts[k] for k in moved)), 2),
                           max_shift=round(max([dist(k, near[k]) for k in moved] or [0]), 2)))
    return prefix + bytes(blob), report


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('bank'); ap.add_argument('header'); ap.add_argument('out')
    ap.add_argument('--cells', default='0,1')
    a = ap.parse_args(); h = Path(a.header).read_text()
    g139 = int(re.search(r'#define GRAVE139_OFFSET (\d+)', h).group(1))
    g135 = [int(m) for m in re.findall(r'#define GRAVE135_OFFSET (\d+)', h)]
    raw = Path(a.bank).read_bytes(); blob = raw[4 + 12 * struct.unpack('>I', raw[:4])[0]:]
    g135 = [o for o in g135 if blob[o:o + 4] == b'R135']
    assert len(g135) == 1, 'far4_216: no single R135 among the header offsets'
    out, rep = far4(raw, g139, g135[0], [int(c) for c in a.cells.split(',') if c])
    Path(a.out).write_bytes(out)
    for r in rep: print(r)


if __name__ == '__main__':
    main()
