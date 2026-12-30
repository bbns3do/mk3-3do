"""Graveyard distant scenery as the arcade scrolls it (v188, far mode "split").

v139 merged the two distant layers into one picture that scrolls at layer 6's
rate (a quarter of the camera).  In the arcade, layer 7 (the band of far
hills behind the moon) does not scroll at all: grave_scroll gives worldtlx7
speed 0, so it stays where the round starts it.  Moved at layer 6's rate, its
275 pixels of art slid up to about 70 pixels either way and its ends came into
view near the arena edges.

This writes the two layers as separate cells into a copy of each shared bank
(grave_assets/ARTGRAV*_shared.BIN -> ARTGRAV*_split.BIN):

  G139 header: magic, mode 2 (split), cell count, layer 7 origin x,y,
               layer 6 origin x,y, offset of the cell records
  cell record: x,y,w,h,bpp,fixed (1 = layer 7, drawn at its origin minus
               worldtlx7; 0 = layer 6, at its origin minus the far plane's
               worldx), data offset, bytes, 32 palette codes

Both layers use the far plane's worldy, as all Graveyard planes share worldtly.
Fixed cells come first (the cached far chain moves only the cells after them).
The layers are composed from the arcade data by tools/_compose_grave.py, and
their overlay at the v139 offsets must equal the merged picture exactly.
The records and as many cells as fit go where the merged cells were; the rest
go after the bank (the palettes and cull tables stay where they are).
"""
from pathlib import Path
import struct, sys, json, tempfile, importlib.util
R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / 'tools'))
from repack_stage62 import unpack_rows
from _pack_grave import pack
import _compose_grave

L6_ORIGIN = (-32, 104)   # GRAVE6BMOD 0xffe0,0x68
L7_ORIGIN = (0, 57)      # GRAVE7BMOD 0x000,0x039


def colour_groups(rows):
    """split the colours into groups of at most 31 so the cells' boxes cover
    the fewest pixels (the CEL engine pays for every pixel of a cell's box)"""
    pts = {}
    for y, row in enumerate(rows):
        for x, v in enumerate(row):
            if v:
                b = pts.setdefault(v, [x, x, y, y])
                b[0] = min(b[0], x); b[1] = max(b[1], x); b[2] = min(b[2], y); b[3] = max(b[3], y)
    cols = sorted(pts)
    if len(cols) <= 31:
        return [cols]
    assert len(cols) <= 62

    def area(g):
        if not g:
            return 0
        return (max(pts[c][1] for c in g) - min(pts[c][0] for c in g) + 1) * (max(pts[c][3] for c in g) - min(pts[c][2] for c in g) + 1)

    def cost(a, b):
        return area(a) + area(b)
    keys = [lambda c: pts[c][0], lambda c: -pts[c][1], lambda c: pts[c][2], lambda c: -pts[c][3]]
    best = None
    for key in keys:
        o = sorted(cols, key=key)
        for k in range(len(cols) - 31, 32):
            cand = (cost(o[:k], o[k:]), sorted(o[:k]), sorted(o[k:]))
            if best is None or cand[0] < best[0]:
                best = cand
    # local search: move one colour, or swap two, while it lowers the cost
    c0, a, b = best
    improved = True
    while improved:
        improved = False
        for src, dst in ((a, b), (b, a)):
            for c in list(src):
                if len(dst) < 31 and len(src) > 1:
                    s2 = [v for v in src if v != c]; d2 = dst + [c]
                    if cost(s2, d2) < c0:
                        src[:] = s2; dst[:] = d2; c0 = cost(a, b); improved = True
        for c in list(a):
            for d in list(b):
                a2 = [v for v in a if v != c] + [d]; b2 = [v for v in b if v != d] + [c]
                if cost(a2, b2) < c0:
                    a[:] = a2; b[:] = b2; c0 = cost(a, b); improved = True
                    break
            if improved:
                break
    return [sorted(a), sorted(b)]


def layer_cells(canvas):
    """one cell per colour group, 4 bpp when it has at most 15 colours"""
    rows = [list(r) for r in canvas]
    chunks = []
    for cols in colour_groups(rows):
        lookup = {v: j + 1 for j, v in enumerate(cols)}
        pts = [(x, y) for y, row in enumerate(rows) for x, v in enumerate(row) if v in lookup]
        x0 = min(p[0] for p in pts); x1 = max(p[0] for p in pts) + 1
        y0 = min(p[1] for p in pts); y1 = max(p[1] for p in pts) + 1
        pixels = [[lookup.get(v, 0) for v in row[x0:x1]] for row in rows[y0:y1]]
        bpp = 4 if len(cols) <= 15 else 6
        data = pack(pixels, bpp)
        assert unpack_rows(data, 0, x1 - x0, y1 - y0, bpp)[0] == pixels
        chunks.append(dict(x=x0, y=y0, w=x1 - x0, h=y1 - y0, bpp=bpp, rep=([0] + cols + [0] * 31)[:32], data=data))
    return chunks


def merged_codes(bank, g):
    """the v139 merged picture as logical codes, from a shared bank's G139 cells"""
    h = struct.unpack_from('>4s7I', bank, g)
    assert h[0] == b'G139' and h[1] == 0
    out = [[0] * h[3] for _ in range(h[4])]
    for i in range(h[2]):
        r = struct.unpack_from('>6H2I32H', bank, h[7] + 84 * i)
        x, y, w, hh, bpp = r[:5]; off = r[6]; rep = r[8:]
        rows, _ = unpack_rows(bank, off, w, hh, bpp)
        for yy, row in enumerate(rows):
            for xx, v in enumerate(row):
                if v:
                    out[y + yy][x + xx] = rep[v]
    return out


def main():
    planes = []
    with tempfile.TemporaryDirectory(prefix='mk3_far188_') as tmp:
        _compose_grave.build(Path(tmp) / 'unused.BIN', planes_out=planes)
    layer = {p: c for p, c, cw, ch, names in planes if p in (6, 7)}
    c6 = [list(r) for r in layer[6]]; c7 = [list(r) for r in layer[7]]

    # the v139 overlay of these two layers must be the merged picture
    merged = [[0] * 398 for _ in range(105)]
    for c, (ox, oy) in ((c7, (59, 0)), (c6, (0, 47))):
        for yy, row in enumerate(c):
            for xx, v in enumerate(row):
                if v:
                    merged[oy + yy][ox + xx] = v

    cells7 = layer_cells(c7); cells6 = layer_cells(c6)
    for c in cells7: c['fixed'] = 1
    for c in cells6: c['fixed'] = 0
    cells = cells7 + cells6
    report = dict(layer7=dict(w=len(c7[0]), h=len(c7), cells=len(cells7), bytes=sum(len(c['data']) for c in cells7)),
                  layer6=dict(w=len(c6[0]), h=len(c6), cells=len(cells6), bytes=sum(len(c['data']) for c in cells6)),
                  banks={})

    for src in sorted((R / 'grave_assets').glob('ARTGRAV*_shared.BIN')):
        b = src.read_bytes(); pre = 4 + 12 * int.from_bytes(b[:4], 'big'); bank = bytearray(b[pre:])
        g = bank.find(b'G139')
        got = merged_codes(bank, g)
        # v165 banks trimmed never-visible pixels from the merged picture; the
        # split cells carry them again (each layer moves on its own now)
        trimmed = 0
        for y in range(105):
            for x in range(398):
                if got[y][x] != merged[y][x]:
                    assert got[y][x] == 0 and merged[y][x], (src.name, x, y)
                    trimmed += 1
        oldh = struct.unpack_from('>4s7I', bank, g)
        old_end = max(sum(struct.unpack_from('>6H2I', bank, oldh[7] + 84 * i)[6:8]) for i in range(oldh[2]))
        room = old_end - (g + 32)
        # records go where the merged cells were, then each cell in place while
        # it fits there; any other cell goes after the bank
        start = g + 32
        place = start + 84 * len(cells); ends = start + room
        tail = (len(bank) + 3) & ~3
        offsets = []; appended = 0
        for c in cells:
            n = (len(c['data']) + 3) & ~3
            if place + n <= ends:
                offsets.append(place); place += n
            else:
                offsets.append(tail); tail += n; appended += n
        assert start + 84 * len(cells) <= ends
        bank[start:ends] = bytes(room)
        bank.extend(bytes(tail - len(bank)))
        recs = bytearray()
        for c, off in zip(cells, offsets):
            recs += struct.pack('>6H2I32H', c['x'], c['y'], c['w'], c['h'], c['bpp'], c['fixed'], off, len(c['data']), *c['rep'])
            bank[off:off + len(c['data'])] = c['data']
        bank[start:start + len(recs)] = recs
        need = 84 * len(cells) + sum((len(c['data']) + 3) & ~3 for c in cells)
        struct.pack_into('>4s7I', bank, g, b'G139', 2, len(cells), L7_ORIGIN[0] & 0xffffffff, L7_ORIGIN[1],
                         L6_ORIGIN[0] & 0xffffffff, L6_ORIGIN[1], start)
        # round trip: each layer decodes back to its canvas
        for want, fixed in ((c7, 1), (c6, 0)):
            got = [[0] * len(want[0]) for _ in want]
            for i in range(len(cells)):
                r = struct.unpack_from('>6H2I32H', bank, start + 84 * i)
                if r[5] != fixed:
                    continue
                rows, _ = unpack_rows(bank, r[6], r[2], r[3], r[4])
                for yy, row in enumerate(rows):
                    for xx, v in enumerate(row):
                        if v:
                            assert not got[r[1] + yy][r[0] + xx]
                            got[r[1] + yy][r[0] + xx] = r[8 + v]
            assert got == want, (src.name, fixed)
        dst = src.with_name(src.name.replace('_shared', '_split'))
        dst.write_bytes(b[:pre] + bytes(bank))
        report['banks'][dst.name] = dict(trimmed_restored=trimmed, room=room, used=need, appended=appended,
                                         bank_bytes=len(bank), growth=len(bank) - (len(b) - pre),
                                         pages_before=(len(b) - pre + 2047) // 2048, pages_after=(len(bank) + 2047) // 2048)
        print('%s: %d cells (%d fixed), %d bytes, %d in the old space of %d, %d appended, %d trimmed pixels restored, bank +%d B (pages %d -> %d)' % (
            dst.name, len(cells), len(cells7), need, need - appended, room, appended, trimmed, len(bank) - (len(b) - pre),
            (len(b) - pre + 2047) // 2048, (len(bank) + 2047) // 2048))
    (R / 'far188_report.json').write_text(json.dumps(report, indent=1))
    print(json.dumps({k: v for k, v in report.items() if k != 'banks'}))


if __name__ == '__main__':
    main()
