"""v215: store chosen cells of the Graveyard's far layer (G139) mirrored, drawn right to left.

The far hills start off the left of the screen and run to its middle. A packed row is
decoded from its first pixel to its last opaque one, so every row pays for its part left
of the screen and for its leading transparent run. Stored mirrored and drawn with a
negative HDX from the cell's right end, a row is decoded from its right end to its
leftmost opaque pixel instead; with line super clipping (v215) the engine also stops it
at the left edge of the screen. The picture is the same.

A mirrored cell's record gets bpp | 0x100 (as G129's mirrored blocks); rt_far139.inc
draws it from x + w with HDX = -1. Rows are repacked; a cell that grows goes to the end
of the bank.

usage (from tools/build_windows.py): mirror(bank_bytes, g139_offset, cells) -> bank bytes
standalone: farmirror215.py BANK.BIN HEADER.h OUT.BIN --cells 1,2
"""
from pathlib import Path
import argparse, re, struct, sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from _pack_grave import pack
from make_cull165 import unpack


def mirror(raw, g139, which):
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    magic, mode, count, x7, y7, fx, fy, co = struct.unpack('>4s7I', blob[g139:g139 + 32])
    assert magic == b'G139', 'farmirror215: no G139 at the header offset'
    report = []; todo = []
    for i in which:
        assert i < count, 'farmirror215: no far cell %d' % i
        q = co + 84 * i
        x, y, w, h, bpp, pad, off, nb = struct.unpack('>6H2I', blob[q:q + 20])
        assert bpp in (4, 6), 'farmirror215: far cell %d is already mirrored or unknown (bpp %#x)' % (i, bpp)
        v, _, lens = unpack(bytes(blob[off:off + nb + 8]), w, h, bpp)
        assert sum(lens) == nb
        m = v[:, ::-1]
        data = bytes(pack([[int(t) for t in r] for r in m], bpp))
        dv, _, dl = unpack(data + bytes(8), w, h, bpp)
        assert sum(dl) == len(data) and (dv == m).all() and (dv[:, ::-1] == v).all()
        todo.append((i, q, (x, y, w, h, bpp, pad), off, nb, data))
        first = np.where((v > 0).any(1), (v > 0).argmax(1), w); last = np.where((v > 0).any(1), w - (v > 0)[:, ::-1].argmax(1), 0)
        report.append(dict(cell=i, w=w, h=h, bytes=(nb, len(data)), decoded_forward=int(np.maximum(last, 1).sum()),
                           decoded_mirrored=int(np.maximum(w - first, 1).sum())))
    # the old pixels of the mirrored cells are free: merge them into runs and place the new
    # pixels there, largest first; what does not fit goes to the end of the bank
    free = sorted((off, nb) for _, _, _, off, nb, _ in todo); runs = []
    for o, n_ in free:
        blob[o:o + n_] = bytes(n_)
        if runs and runs[-1][0] + runs[-1][1] >= o: runs[-1][1] = max(runs[-1][1], o + n_ - runs[-1][0])
        else: runs.append([o, n_])
    for i, q, (x, y, w, h, bpp, pad), off, nb, data in sorted(todo, key=lambda t: -len(t[5])):
        r = next((r for r in runs if r[1] >= len(data)), None)
        if r: at = r[0]; r[0] += len(data); r[1] -= len(data)
        else:
            while len(blob) % 4: blob.append(0)
            at = len(blob); blob += data
        blob[at:at + len(data)] = data
        blob[q:q + 20] = struct.pack('>6H2I', x, y, w, h, bpp | 0x100, pad, at, len(data))
        for e in report:
            if e['cell'] == i: e['at'] = (off, at)
    return prefix + bytes(blob), report


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('bank'); ap.add_argument('header'); ap.add_argument('out')
    ap.add_argument('--cells', default='1,2')
    a = ap.parse_args()
    g139 = int(re.search(r'#define GRAVE139_OFFSET (\d+)', Path(a.header).read_text()).group(1))
    out, rep = mirror(Path(a.bank).read_bytes(), g139, [int(c) for c in a.cells.split(',') if c])
    Path(a.out).write_bytes(out)
    for r in rep: print(r)


if __name__ == '__main__':
    main()
