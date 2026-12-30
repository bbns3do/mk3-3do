"""Test conversion: the Graveyard floor as coded 4-bit unpacked rows (v164, --floor-4bit).

The v163 floor in ARTGRAV.BIN is 960x48 coded 6-bit texels (31 colours of
CEMFLR_P). This keeps at most 15 palette indices: the cheapest pair
(pixel count x RGB distance) is merged first, so a dropped index is drawn
with the nearest kept shade. Rows stay contiguous (480 bytes each,
first texel in the high nibble), so the existing sheared floor CELs still
work with a 4-bit stride.

The floor sits in front of the merged scenery data, so everything after it
moves down by the bytes saved. The relocated offsets are the grave127 cells,
the grave139 cell table and cells, the grave135 header pointers and the
three GRAVE1xx_OFFSET defines.

Inputs:  grave_assets/ARTGRAV_shared.BIN, grave_assets/ARTGRAV_static.BIN, rt/grave122_bank.h
Outputs: grave_assets/ARTGRAV164_shared.BIN, grave_assets/ARTGRAV164_static.BIN,
         rt/grave164_bank.h, floor164_report.json
"""
from pathlib import Path
import hashlib, json, re, struct

ROOT = Path(__file__).resolve().parents[1]
FLOOR_END = 85228                     # == v163 GRAVE127_OFFSET

def palette(label):
    text = (ROOT / 'data/mkpalrgb.s').read_text()
    body = text.split('\n' + label + '\n', 1)[1]
    count = int(re.search(r'DCDU\s+(\d+)', body).group(1))
    values = []
    for line in body.splitlines()[1:]:
        if 'DCWU' not in line:
            break
        values += [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', line)]
    return values[:count]

CEMFLR = palette('CEMFLR_P')

def rgb(c):
    return (c & 31, (c >> 5) & 31, (c >> 10) & 31)

def quantize(counts, pal, keep=15):
    groups = {i: [i] for i in counts}
    weight = dict(counts)
    while len(groups) > keep:
        best = None
        for a in groups:
            for b in groups:
                if a >= b:
                    continue
                if ((pal[a] ^ pal[b]) & 0x8000) or ((pal[a] & 0x7fff) == 0) != ((pal[b] & 0x7fff) == 0):
                    continue
                d = sum((p - q) ** 2 for p, q in zip(rgb(pal[a]), rgb(pal[b])))
                cost = d * min(weight[a], weight[b])
                if best is None or cost < best[0]:
                    best = (cost, a, b)
        _, a, b = best
        win, lose = (a, b) if weight[a] >= weight[b] else (b, a)
        groups[win] += groups.pop(lose)
        weight[win] += weight.pop(lose)
    return {i: k for k, members in groups.items() for i in members}

def convert(name):
    raw = (ROOT / 'grave_assets' / ('ARTGRAV_%s.BIN' % name)).read_bytes()
    n = struct.unpack('>I', raw[:4])[0]
    tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    magic, ntile, nfloor, hbytes = struct.unpack('>4sIII', blob[:16])
    assert magic == b'T6P ' and nfloor == 1
    f = 16 + 48 * ntile
    rowt, rows, ohi, olo = struct.unpack('>HHHH', blob[f:f + 8])
    rep = list(blob[f + 8:f + 40])
    off = (ohi << 16) | olo
    size6 = rowt * rows * 6 // 8
    assert (rowt, rows) == (960, 48) and off + size6 == FLOOR_END
    for i in range(ntile):                       # every tile lies before the floor
        t = blob[16 + 48 * i:64 + 48 * i]
        assert ((t[10] << 24) | (t[11] << 16) | (t[12] << 8) | t[13]) < off
    pix6 = blob[off:off + size6]
    def t6(i):
        bit, v = i * 6, 0
        for k in range(6):
            v = (v << 1) | ((pix6[(bit + k) >> 3] >> (7 - ((bit + k) & 7))) & 1)
        return v
    slots = [t6(i) for i in range(rowt * rows)]
    idx = [rep[s] for s in slots]
    counts = {}
    for ix in idx:
        counts[ix] = counts.get(ix, 0) + 1
    q = quantize(counts, CEMFLR)
    kept = sorted(set(q.values()))
    assert len(kept) <= 15 and 0 not in kept
    slot4 = {k: j + 1 for j, k in enumerate(kept)}
    nib = [slot4[q[ix]] for ix in idx]
    pix4 = bytes((nib[i] << 4) | nib[i + 1] for i in range(0, len(nib), 2))
    assert len(pix4) == rowt * rows // 2 and rowt % 8 == 0
    delta = size6 - len(pix4)
    assert delta % 4 == 0
    # rebuild: same header/tiles, 4-bit floor, everything after moved down by delta
    new = bytearray(blob[:off]) + pix4 + blob[FLOOR_END:]
    new[f + 8:f + 40] = bytes([0] + kept + [0] * (31 - len(kept)))
    def u32(o):
        return struct.unpack('>I', new[o:o + 4])[0]
    def put(o, v):
        new[o:o + 4] = struct.pack('>I', v)
    def moved(v):
        assert v >= FLOOR_END, v
        return v - delta
    relocated = []
    g127 = FLOOR_END - delta
    assert u32(g127) == 0x47313239
    groups, pals, cell = u32(g127 + 4), u32(g127 + 8), u32(g127 + 12)
    assert cell == 56
    for i in range(groups):
        o = g127 + 16 + 56 * i + 12
        put(o, moved(u32(o))); relocated.append('grave127 cell %d' % i)
    bank = (ROOT / 'rt/grave122_bank.h').read_text()
    o139 = int(re.search(r'#define GRAVE139_OFFSET (\d+)', bank).group(1))
    o135 = int(re.search(r'#ifdef RT139_STATIC\n#define GRAVE135_OFFSET (\d+)\n#else\n#define GRAVE135_OFFSET (\d+)',
                         bank).group(1 if name == 'static' else 2))
    if name == 'shared':
        h = o139 - delta
        assert u32(h) == 0x47313339
        put(h + 28, moved(u32(h + 28))); relocated.append('grave139 cell table')
        for i in range(u32(h + 8)):
            o = u32(h + 28) + 84 * i + 12
            put(o, moved(u32(o))); relocated.append('grave139 cell %d' % i)
    h = o135 - delta
    assert u32(h) == 0x52313335
    for k in (4, 5, 6):
        put(h + 4 * k, moved(u32(h + 4 * k))); relocated.append('grave135 head[%d]' % k)
    assert u32(h + 24) == len(new)               # head[6] is the end of the data
    out = prefix + bytes(new)
    (ROOT / 'grave_assets' / ('ARTGRAV164_%s.BIN' % name)).write_bytes(out)
    worst = max(sum((p - r) ** 2 for p, r in zip(rgb(CEMFLR[ix]), rgb(CEMFLR[q[ix]]))) ** 0.5 for ix in counts)
    changed = sum(1 for ix in idx if q[ix] != ix)
    return dict(file='ARTGRAV164_%s.BIN' % name, bytes_before=len(raw), bytes_after=len(out), saved=len(raw) - len(out),
                floor_bytes_before=size6, floor_bytes_after=len(pix4), colours_before=len(counts), colours_after=len(kept),
                texels=len(idx), texels_changed=changed, worst_rgb_step=round(worst, 2), relocated=len(relocated),
                o139=o139 - delta, o135=o135 - delta, kept=kept, qmap={str(k): v for k, v in sorted(q.items())},
                sha256=hashlib.sha256(out).hexdigest()), delta

def main():
    report, deltas = {}, set()
    for name in ('shared', 'static'):
        r, d = convert(name)
        report[name] = r; deltas.add(d)
    assert len(deltas) == 1
    delta = deltas.pop()
    bank = (ROOT / 'rt/grave122_bank.h').read_text()
    def sub(m):
        return '#define %s %d' % (m.group(1), int(m.group(2)) - delta)
    bank = re.sub(r'#define (GRAVE127_OFFSET|GRAVE139_OFFSET|GRAVE135_OFFSET) (\d+)', sub, bank)
    bank = ('/* Generated by tools/make_floor164.py: grave122_bank.h with the floor as 4-bit rows. */\n'
            '#define GRAVE164_FLOOR4 1\n' + bank)
    (ROOT / 'rt/grave164_bank.h').write_text(bank)
    report['delta'] = delta
    (ROOT / 'floor164_report.json').write_text(json.dumps(report, indent=1))
    for name in ('shared', 'static'):
        r = report[name]
        print('%s: %d -> %d bytes (floor %d -> %d), colours %d -> %d, %d of %d texels changed, worst step %.2f, %d offsets relocated' % (
            r['file'], r['bytes_before'], r['bytes_after'], r['floor_bytes_before'], r['floor_bytes_after'],
            r['colours_before'], r['colours_after'], r['texels_changed'], r['texels'], r['worst_rgb_step'], r['relocated']))

if __name__ == '__main__':
    main()
