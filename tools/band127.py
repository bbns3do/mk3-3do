"""v206: cut the Graveyard's wide scenery cells into vertical bands, in place.

On real hardware the CEL engine reads every source pixel of a cel, on screen or
not, so a 893-px-wide cell costs as much at any camera position. Each cell wider
than BAND_MIN becomes bands BAND px wide, each trimmed to its own pixels and
re-packed; every band round-trips to the cell's pixels exactly.

The records and pixels are rewritten in the bank's G129 region (records, then
pixels); pixels that do not fit there go to the end of the file. Nothing else in
the bank moves. Run before tools/make_cull165.py (which trims the banded cells
and makes the patches), on the cull tool's inputs:

  grave_assets/ARTGRAV{,164}_{shared,static,split}.BIN with rt/grave122_bank.h, rt/grave164_bank.h

usage: band127.py [--band 128] [--band-min 200]
"""
from pathlib import Path
import argparse, re, struct, sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from _pack_grave import pack
from make_cull165 import unpack


def reduce15(counts, pal):
    """the 15 palette entries that best stand for all the pixels (weighted k-medoids on
    5-bit RGB, as tools/make_stage168.py does); every other entry maps to its nearest kept one"""
    cs = sorted((c for c in counts if c), key=lambda c: (-counts[c], c))
    c5 = lambda v: (v & 31, (v >> 5) & 31, (v >> 10) & 31)
    d = {(a, b): sum((x - y) ** 2 for x, y in zip(c5(pal[a]), c5(pal[b]))) ** 0.5 for a in cs for b in cs}
    cost = lambda k: sum(counts[c] * min(d[c, m] for m in k) for c in cs)
    keep = cs[:15]; best = cost(keep); better = True
    while better:
        better = False
        for i in range(len(keep)):
            for c in cs:
                if c in keep: continue
                t = keep[:i] + [c] + keep[i + 1:]; v = cost(t)
                if v < best - 1e-9: keep, best, better = t, v, True
    near = {c: min(keep, key=lambda m: (d[c, m], m)) for c in cs}
    return keep, near, d


def cap15(cells, planes, pals, log):
    """v208 (visual change, the user's call): the cells of these planes keep 15 colours per
    palette and become 4-bit; every cell of a palette in these planes shares one colour list"""
    by = {}
    for c in cells:
        if c['plane'] in planes: by.setdefault(c['palette'], []).append(c)
    for pi, cs in sorted(by.items()):
        counts = {}
        for c in cs:
            vals, n = np.unique(c['val'][c['val'] > 0], return_counts=True)
            for v, k in zip(vals, n):
                e = c['rep'][int(v)]
                if e: counts[e] = counts.get(e, 0) + int(k)
        pal = pals[pi]
        if len(counts) <= 15:
            keep = sorted(counts, key=lambda e: (-counts[e], e)); near = {e: e for e in keep}; d = None
        else:
            keep, near, d = reduce15(counts, pal)
            keep = sorted(keep, key=lambda m: (-sum(counts[e] for e in counts if near[e] == m), m))
        idx = {m: j + 1 for j, m in enumerate(keep)}
        for c in cs:
            lut = np.zeros(32, np.int32)
            for v in range(1, 32):
                e = c['rep'][v]
                if e: lut[v] = idx[near[e]]
            c['val'] = lut[c['val'] & 31] * (c['val'] > 0)
            c['rep'] = bytes([0] + keep + [0] * (31 - len(keep))); c['bpp'] = 4
        changed = sum(counts[e] for e in counts if near[e] != e)
        log.append(dict(palette=pi, planes=sorted({c['plane'] for c in cs}), colours=len(counts), pixels=sum(counts.values()), changed=changed,
                        mean_shift=round(sum(counts[e] * d[e, near[e]] for e in counts if near[e] != e) / max(1, changed), 2) if d else 0,
                        max_shift=round(max([d[e, near[e]] for e in counts] or [0]), 2) if d else 0))


def band_bank(raw, o127, band, band_min, cap=(), pals=None, log=None):
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    def u32(o): return struct.unpack('>I', blob[o:o + 4])[0]
    assert u32(o127) == 0x47313239 and u32(o127 + 12) == 56
    count = u32(o127 + 4)
    cells = []
    for i in range(count):
        o = o127 + 16 + 56 * i
        pl, pa, x, y, w, h = struct.unpack('>6H', blob[o:o + 12]); off, bpp, nb = struct.unpack('>3I', blob[o + 12:o + 24])
        assert bpp in (4, 6), 'band127: mirrored or unknown cell %d' % i
        v, _, lens = unpack(bytes(blob[off:off + nb + 8]), w, h, bpp)
        assert sum(lens) == nb
        cells.append(dict(plane=pl, palette=pa, x=x, y=y, w=w, h=h, bpp=bpp, rep=bytes(blob[o + 24:o + 56]), val=v, off=off, bytes=nb))
    if cap: cap15(cells, set(cap), pals, log)
    # the region: records, then the pixels that follow them without a gap (an earlier run may
    # have put the rest at the end of the file: those come back to the region or the new tail)
    lo = o127 + 16 + 56 * count; hi = lo
    for c in sorted(cells, key=lambda c: c['off']):
        if c['off'] <= hi + 3 and c['off'] >= hi: hi = c['off'] + c['bytes']
    rest = [c for c in cells if c['off'] >= hi]
    tail0 = len(blob)
    if rest:
        t0 = min(c['off'] for c in rest)
        assert sum(c['bytes'] for c in rest) <= len(blob) - t0 and all(c['off'] >= t0 for c in rest)
        assert len(blob) - t0 - sum(c['bytes'] for c in rest) < 4 * len(rest), 'band127: something else follows the spilled pixels'
        tail0 = t0
    out = []
    for c in cells:
        v = c['val']; step = band if c['w'] > band_min else c['w']
        for bx in range(0, c['w'], step):
            sub = v[:, bx:bx + step]
            ys, xs = np.nonzero(sub)
            if not len(ys):
                continue
            y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            rows = [[int(t) for t in r] for r in sub[y0:y1, x0:x1]]
            data = pack(rows, c['bpp'])
            dv, _, dl = unpack(bytes(data) + bytes(8), x1 - x0, y1 - y0, c['bpp'])
            assert sum(dl) == len(data) and (dv == np.array(rows)).all()
            out.append(dict(c, x=c['x'] + bx + int(x0), y=c['y'] + int(y0), w=int(x1 - x0), h=int(y1 - y0), data=bytes(data)))
    # every cell's pixels come back from its bands (they follow it in order)
    k = 0
    for c in cells:
        got = np.zeros_like(c['val'])
        while k < len(out) and out[k]['off'] == c['off']:
            b = out[k]; dv, _, _ = unpack(b['data'] + bytes(8), b['w'], b['h'], b['bpp'])
            sub = got[b['y'] - c['y']:b['y'] - c['y'] + b['h'], b['x'] - c['x']:b['x'] - c['x'] + b['w']]
            assert not (sub[dv > 0] > 0).any(); sub[dv > 0] = dv[dv > 0]; k += 1
        assert (got == c['val']).all(), 'band127: cell does not round-trip'
    assert k == len(out)
    # write: records, then pixels in the old region, the rest at the end of the file
    blob[o127 + 16:hi] = bytes(hi - (o127 + 16))
    if tail0 < len(blob): del blob[tail0:]
    pos = o127 + 16 + 56 * len(out); tail = len(blob); extra = bytearray(); spill = 0
    for b in out:
        assert len(b['data']) % 4 == 0
        if pos + len(b['data']) <= hi:
            b['at'] = pos; blob[pos:pos + len(b['data'])] = b['data']; pos += len(b['data'])
        else:
            b['at'] = tail + len(extra); extra += b['data']; spill += len(b['data'])
    assert o127 + 16 + 56 * len(out) <= hi, 'band127: records do not fit'
    for i, b in enumerate(out):
        o = o127 + 16 + 56 * i
        blob[o:o + 56] = struct.pack('>6H3I', b['plane'], b['palette'], b['x'], b['y'], b['w'], b['h'], b['at'], b['bpp'], len(b['data'])) + b['rep']
    blob[o127 + 4:o127 + 8] = struct.pack('>I', len(out))
    return prefix + bytes(blob) + bytes(extra), count, len(out), spill


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--band', type=int, default=128); ap.add_argument('--band-min', type=int, default=200)
    ap.add_argument('--cap15', default='', help='v208: planes (1 nearest .. 5 farthest) whose cells keep 15 colours per palette (4-bit)')
    a = ap.parse_args(); groups = {}
    cap = tuple(int(v) for v in a.cap15.split(',') if v); pals = None; logs = {}
    if cap:
        from convert_fighters63 import palettes
        allp = palettes(ROOT / 'data' / 'mkpalrgb.s')
        names = re.search(r'grave127_pal_sources\[\]=\{([^}]*)\}', (ROOT / 'rt' / 'grave127_palette.h').read_text()).group(1).split(',')
        pals = [allp[n.strip()] for n in names]
    for src_tag, header in (('', 'grave122_bank.h'), ('164', 'grave164_bank.h')):
        hp = ROOT / 'rt' / header; text = hp.read_text(newline='')
        o127 = int(re.search(r'#define GRAVE127_OFFSET (\d+)', text).group(1))
        for mode in ('shared', 'static', 'split'):
            p = ROOT / 'grave_assets' / ('ARTGRAV%s_%s.BIN' % (src_tag, mode))
            raw = p.read_bytes(); log = []; new, before, after, spill = band_bank(raw, o127, a.band, a.band_min, cap, pals, log); logs[p.name] = log
            p.write_bytes(new); groups.setdefault(header, set()).add(after)
            print('%s: %d -> %d cells, %d -> %d bytes (%d past the old region)' % (p.name, before, after, len(raw), len(new), spill))
        assert len(groups[header]) == 1
        text = re.sub(r'#define GRAVE127_GROUPS \d+', '#define GRAVE127_GROUPS %d' % groups[header].pop(), text)
        hp.write_text(text, newline='')
    if cap:
        import json
        (ROOT / 'band127_report.json').write_text(json.dumps(dict(cap15=cap, banks=logs), indent=1))
        for e in logs['ARTGRAV_shared.BIN']: print('  palette %(palette)d planes %(planes)s: %(colours)d colours, %(changed)d of %(pixels)d pixels changed, mean %(mean_shift)s max %(max_shift)s' % e)


if __name__ == '__main__':
    main()
