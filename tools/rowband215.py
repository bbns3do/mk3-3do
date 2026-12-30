"""v215: cut scenery cells into row bands, each trimmed to its own pixels, in place.

The CEL engine decodes every packed row from the cel's left edge up to the row's last
opaque pixel, transparent or not, and pays a fixed cost for each row and each cel (the
v208 FZ-1 model: 1,510 ns a cel, 762 ns a row, 35.9 ns a decoded pixel). A tall cell
whose rows have long transparent runs on the left (a tree trunk inside a 64-px column)
decodes many pixels it never draws. Cutting it into bands of rows, each starting at its
own leftmost pixel, removes those runs. Every row stays in exactly one band, so the only
added cost is one cel per band; empty rows between bands are dropped.

For each cell a dynamic programme picks the bands that minimise
    sum over bands (CEL + PEN + ROW * rows + PX * sum over rows (row end - band left))
where PEN (--pen, ns) stands for what an extra CEL costs besides the CEL engine (its
CCB, CPU per frame, memory), so a band must pay for itself.

The records and pixels are rewritten in the bank's G129 region exactly as
tools/band127.py does (records, then pixels; what does not fit goes to the end of the
file). Every band round-trips to its cell's pixels.

Run on the Graveyard's uncut banks, then tools/make_cull165.py:
  grave_assets/ARTGRAV{,164}_{shared,static,split}.BIN with rt/grave122_bank.h, rt/grave164_bank.h

usage: rowband215.py [--pen 8000] [--report rowband215_report.json] [--dry-run]
"""
from pathlib import Path
import argparse, json, re, struct, sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from _pack_grave import pack
from make_cull165 import unpack

CEL, ROW, PX = 1510.0, 762.0, 35.9


def row_ends(v):
    nz = v > 0; any_ = nz.any(1)
    first = np.where(any_, nz.argmax(1), 1 << 20)
    last = np.where(any_, v.shape[1] - nz[:, ::-1].argmax(1), -1)    # one past the last opaque pixel
    return first, last


def cell_cost(v):
    _, last = row_ends(v)
    return CEL + ROW * len(v) + PX * np.where(last >= 0, last, 1).sum()


def bands(v, pen):
    """row bands [y0, y1) of the cell; each band starts and ends on a non-empty row"""
    first, last = row_ends(v); H = len(v)
    INF = float('inf'); dp = [INF] * (H + 1); dp[0] = 0.0; how = [None] * (H + 1)
    for j in range(1, H + 1):
        if last[j - 1] < 0:
            if dp[j - 1] < dp[j]: dp[j] = dp[j - 1]; how[j] = ('skip', j - 1)
            continue
        left = 1 << 20; acc_end = 0; n_rows = 0
        # band i..j-1, i decreasing; sum over rows of (end - left) = sum(end) - left * nonempty
        s_end = 0; n_ne = 0; n_empty = 0
        for i in range(j - 1, -1, -1):
            if last[i] >= 0:
                left = min(left, int(first[i])); s_end += int(last[i]); n_ne += 1
            else:
                n_empty += 1
                continue                    # a band does not start on an empty row
            c = CEL + pen + ROW * (j - i) + PX * (s_end - left * n_ne + n_empty)
            if dp[i] + c < dp[j]: dp[j] = dp[i] + c; how[j] = ('band', i)
    out = []; j = H
    while j > 0:
        kind, i = how[j]
        if kind == 'band': out.append((i, j))
        j = i
    return out[::-1]


def rowband_bank(raw, o127, pen, log):
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    def u32(o): return struct.unpack('>I', blob[o:o + 4])[0]
    assert u32(o127) == 0x47313239 and u32(o127 + 12) == 56
    count = u32(o127 + 4)
    cells = []
    for i in range(count):
        o = o127 + 16 + 56 * i
        pl, pa, x, y, w, h = struct.unpack('>6H', blob[o:o + 12]); off, bpp, nb = struct.unpack('>3I', blob[o + 12:o + 24])
        assert bpp in (4, 6), 'rowband215: mirrored or unknown cell %d' % i
        v, _, lens = unpack(bytes(blob[off:off + nb + 8]), w, h, bpp)
        assert sum(lens) == nb
        cells.append(dict(plane=pl, palette=pa, x=x, y=y, w=w, h=h, bpp=bpp, rep=bytes(blob[o + 24:o + 56]), val=v, off=off, bytes=nb))
    lo = o127 + 16 + 56 * count; hi = lo
    for c in sorted(cells, key=lambda c: c['off']):
        if c['off'] <= hi + 3 and c['off'] >= hi: hi = c['off'] + c['bytes']
    rest = [c for c in cells if c['off'] >= hi]
    tail0 = len(blob)
    if rest:
        t0 = min(c['off'] for c in rest)
        assert sum(c['bytes'] for c in rest) <= len(blob) - t0 and all(c['off'] >= t0 for c in rest)
        assert len(blob) - t0 - sum(c['bytes'] for c in rest) < 4 * len(rest), 'rowband215: something else follows the spilled pixels'
        tail0 = t0
    out = []; before = after = 0.0
    for ci, c in enumerate(cells):
        v = c['val']; before += cell_cost(v); got = []
        for y0, y1 in bands(v, pen):
            sub = v[y0:y1]; ys, xs = np.nonzero(sub)
            x0, x1 = int(xs.min()), int(xs.max()) + 1
            rows = [[int(t) for t in r] for r in sub[:, x0:x1]]
            data = pack(rows, c['bpp'])
            dv, _, dl = unpack(bytes(data) + bytes(8), x1 - x0, y1 - y0, c['bpp'])
            assert sum(dl) == len(data) and (dv == np.array(rows)).all()
            b = dict(c, x=c['x'] + x0, y=c['y'] + y0, w=x1 - x0, h=y1 - y0, data=bytes(data), src=ci)
            out.append(b); got.append(b); after += cell_cost(dv)
        whole = np.zeros_like(v)
        for b in got:
            dv, _, _ = unpack(b['data'] + bytes(8), b['w'], b['h'], b['bpp'])
            s = whole[b['y'] - c['y']:b['y'] - c['y'] + b['h'], b['x'] - c['x']:b['x'] - c['x'] + b['w']]
            assert not (s[dv > 0] > 0).any(); s[dv > 0] = dv[dv > 0]
        assert (whole == v).all(), 'rowband215: cell %d does not round-trip' % ci
        log.append(dict(cell=ci, plane=c['plane'], w=c['w'], h=c['h'], bands=[(b['y'] - c['y'], b['h'], b['x'] - c['x'], b['w']) for b in got]))
    blob[o127 + 16:hi] = bytes(hi - (o127 + 16))
    if tail0 < len(blob): del blob[tail0:]
    pos = o127 + 16 + 56 * len(out); tail = len(blob); extra = bytearray(); spill = 0
    for b in out:
        assert len(b['data']) % 4 == 0
        if pos + len(b['data']) <= hi:
            b['at'] = pos; blob[pos:pos + len(b['data'])] = b['data']; pos += len(b['data'])
        else:
            b['at'] = tail + len(extra); extra += b['data']; spill += len(b['data'])
    assert o127 + 16 + 56 * len(out) <= hi, 'rowband215: records do not fit'
    for i, b in enumerate(out):
        o = o127 + 16 + 56 * i
        blob[o:o + 56] = struct.pack('>6H3I', b['plane'], b['palette'], b['x'] & 0xffff, b['y'] & 0xffff, b['w'], b['h'], b['at'], b['bpp'], len(b['data'])) + b['rep']
    blob[o127 + 4:o127 + 8] = struct.pack('>I', len(out))
    return prefix + bytes(blob) + bytes(extra), count, len(out), spill, before, after


def one_bank(a):
    """--bank BANK.BIN --header rt/x_bank.h [--desc rt/x_desc.h]: one arena's bank, in place"""
    hp = Path(a.header); text = hp.read_text(newline='')
    o127 = int(re.search(r'#define GRAVE127_OFFSET (\d+)', text).group(1))
    p = Path(a.bank); raw = p.read_bytes(); log = []
    new, before, after, spill, c0, c1 = rowband_bank(raw, o127, a.pen, log)
    m = re.search(r'#define STAGE168_CROP_OFFSET (\d+)', text)
    if m:   # v168 strips: the strip cells of each target plane (rt_grave127.inc S168_MAX)
        n = struct.unpack('>I', new[:4])[0]; blob = new[4 + 12 * n:]; k = int(m.group(1))
        assert blob[k:k + 4] == b'K168'
        nt = struct.unpack('>I', blob[k + 4:k + 8])[0]; t = k + 8; planes = []
        for _ in range(nt):
            T, _x, HT, nq = struct.unpack('>4H', blob[t:t + 8]); planes.append(T); t += 8 + 8 * nq
        cnt = struct.unpack('>I', blob[o127 + 4:o127 + 8])[0]
        strips = sum(1 for i in range(cnt) if struct.unpack('>H', blob[o127 + 16 + 56 * i:o127 + 18 + 56 * i])[0] in planes)
        print('v168 strip cells after the cut:', strips, '(planes %s)' % planes)
    print('%s: %d -> %d cells, %d -> %d bytes (%d past the old region); every cell once: %.0f -> %.0f us'
          % (p.name, before, after, len(raw), len(new), spill, c0 / 1000, c1 / 1000))
    if a.dry_run: return
    p.write_bytes(new)
    hp.write_text(re.sub(r'#define GRAVE127_GROUPS \d+', '#define GRAVE127_GROUPS %d' % after, text), newline='')
    if a.desc:
        dp = Path(a.desc); d = dp.read_text(newline='')
        d2 = re.sub(r'(_desc=\{\d+,)%d,' % before, lambda m: m.group(1) + '%d,' % after, d, count=1)
        assert d2 != d, 'rowband215: the descriptor does not hold %d cells' % before
        dp.write_text(d2, newline='')
    Path(a.report).write_text(json.dumps(dict(bank=p.name, pen_ns=a.pen, cells_before=before, cells_after=after, cells=log), indent=1))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--pen', type=float, default=8000.0)
    ap.add_argument('--report', default='rowband215_report.json'); ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--bank'); ap.add_argument('--header'); ap.add_argument('--desc')
    a = ap.parse_args(); groups = {}; report = {}
    if a.bank: return one_bank(a)
    for src_tag, header in (('', 'grave122_bank.h'), ('164', 'grave164_bank.h')):
        hp = ROOT / 'rt' / header; text = hp.read_text(newline='')
        o127 = int(re.search(r'#define GRAVE127_OFFSET (\d+)', text).group(1))
        for mode in ('shared', 'static', 'split'):
            p = ROOT / 'grave_assets' / ('ARTGRAV%s_%s.BIN' % (src_tag, mode))
            raw = p.read_bytes(); log = []
            new, before, after, spill, c0, c1 = rowband_bank(raw, o127, a.pen, log)
            report[p.name] = dict(cells_before=before, cells_after=after, bytes_before=len(raw), bytes_after=len(new),
                                  model_us_all_cells_before=round(c0 / 1000), model_us_all_cells_after=round(c1 / 1000), cells=log)
            if not a.dry_run: p.write_bytes(new)
            groups.setdefault(header, set()).add(after)
            print('%s: %d -> %d cells, %d -> %d bytes (%d past the old region); every cell once: %.0f -> %.0f us'
                  % (p.name, before, after, len(raw), len(new), spill, c0 / 1000, c1 / 1000))
        assert len(groups[header]) == 1
        if not a.dry_run:
            text = re.sub(r'#define GRAVE127_GROUPS \d+', '#define GRAVE127_GROUPS %d' % groups[header].pop(), text)
            hp.write_text(text, newline='')
    (ROOT / a.report).write_text(json.dumps(dict(pen_ns=a.pen, model=dict(cel=CEL, row=ROW, px=PX), banks=report), indent=1))


if __name__ == '__main__':
    main()
