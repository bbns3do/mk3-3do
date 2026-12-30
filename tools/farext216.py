"""v216f (the user's request): extend the Graveyard's far hills to the right.

The far layer's hill (G139 cell 1, with its ridge highlights in cell 2) stops at the far
canvas's right edge, part way down its slope. At the right end of the arena that edge
comes on screen before the nearer mausoleum hides the hill, and a black gap shows.

Each new column takes a column from the hill's last SRC columns (back and forth, so there
is no seam) and moves its upper part down so the ridge carries on with the slope it has at
the edge, levelling off over about LEVEL columns. Rows from GROUND down (the distant
ground and stones along the hill's foot) are copied without moving, so they stay in line
with the rest of the layer. Cells 1 and 2 use the same columns and moves, so the
highlights stay on the ridge. Colours are the cells' own palette entries.

The extension is a fourth far cell placed at the hill's right end, so it is skipped while it is
off screen (the runtime culls far cells by position) and costs nothing except at the arena's
right end. It is built after far4_216 from the 4-bit hill and highlight cells, with their
exact palette codes (no colour seam), and is not mirrored. Its pixels and a copy of the cell
table with its record go to the end of the bank; the G139 header points at the new table.
Runs at build time after far4_216, before farmirror215 (which mirrors cells 1 and 2 only).
usage (from tools/build_windows.py): extend(bank_bytes, g139_offset, extra) -> (bank bytes, report)
"""
from pathlib import Path
import struct, sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from _pack_grave import pack
from make_cull165 import unpack

CELLS = (1, 2)      # the hill, its ridge highlights
SRC = 32            # columns at the right end the new ones are taken from
FIT = 40            # columns the edge slope is measured over
LEVEL = 24.0        # columns over which the slope levels off
MAXDROP = 14        # the ridge drops at most this many rows
GROUND = 9          # this many rows at the foot of cell 1 do not move


def extend(raw, g139, extra, g135=None):
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], bytearray(raw[tag:])
    magic, mode, count, x7, y7, fx, fy, co = struct.unpack('>4s7I', blob[g139:g139 + 32])
    assert magic == b'G139' and count == 3, 'farext216: expected the three-cell G139'
    rec = {}
    for i in CELLS:
        q = co + 84 * i
        x, y, w, h, bpp, pad, off, nb = struct.unpack('>6H2I', blob[q:q + 20])
        rep = struct.unpack('>32H', blob[q + 20:q + 84])
        assert bpp in (4, 6), 'farext216: far cell %d is already mirrored or unknown (bpp %#x)' % (i, bpp)
        v, _, lens = unpack(bytes(blob[off:off + nb + 8]), w, h, bpp)
        assert sum(lens) == nb
        v = np.array(v, dtype=np.int32)
        rec[i] = (x, y, w, h, pad, np.vectorize(lambda t: rep[t] if t else 0)(v))   # palette codes
    (x1, y1, w1, h1, pad1, c1), (x2, y2, w2, h2, pad2, c2) = rec[1], rec[2]
    assert (x1, y1, w1, pad1) == (x2, y2, w2, pad2) and h2 <= h1, 'farext216: the hill cells no longer line up'
    w, H = w1, h1
    code = c1.copy(); code[:h2][c2 > 0] = c2[c2 > 0]          # cell 2 draws over cell 1
    occ = code > 0
    top = np.where(occ.any(0), occ.argmax(0), H).astype(float)
    cols = np.arange(w - FIT, w); slope = float(np.polyfit(cols, top[w - FIT:], 1)[0])
    ground = H - GROUND
    nv = np.zeros((H, extra), np.int32); plan = []
    for j in range(extra):
        k = j % (2 * SRC); s_ = w - 1 - (k if k < SRC else 2 * SRC - 1 - k)
        drop = min(MAXDROP, max(-MAXDROP, slope * LEVEL * (1 - np.exp(-(j + 1) / LEVEL))))
        sh = int(round(top[w - 1] + drop - top[s_])); plan.append((s_, sh))
        col = code[:, s_]
        for r in range(H):
            if r >= ground: nv[r, j] = col[r]; continue
            sr = r - sh
            nv[r, j] = 0 if sr < 0 else col[min(sr, ground - 1)]
    used = sorted(set(int(t) for t in nv.ravel() if t), key=lambda c: (-int((nv == c).sum()), c))
    merged = 0
    if len(used) > 15 and g135 is not None:
        # 4-bit like the hill cells (far4_216): keep 15 colours, the rest go to their nearest kept one
        import collections, far4_216
        pals = far4_216.r135_colours(blob, g135)
        rgb = lambda c: pals[(c - 1) >> 6][(c - 1) & 63]
        counts = collections.Counter(int(t) for t in nv.ravel() if t)
        keep, near = far4_216.reduce15(counts, {c: rgb(c) for c in counts})
        merged = sum(counts[c] for c in counts if near[c] != c)
        nv = np.vectorize(lambda t: near[t] if t else 0)(nv)
        used = sorted(set(int(t) for t in nv.ravel() if t), key=lambda c: (-int((nv == c).sum()), c))
    assert len(used) <= 31, 'farext216: the extension needs %d colours' % len(used)
    bpp = 4 if len(used) <= 15 else 6
    slot = {c: j + 1 for j, c in enumerate(used)}
    rows = [[slot[int(t)] if t else 0 for t in r] for r in nv]
    data = bytes(pack(rows, bpp))
    dv, _, dl = unpack(data + bytes(8), extra, H, bpp)
    assert sum(dl) == len(data) and [[int(t) for t in r] for r in dv] == rows
    rep = [0] + used + [0] * (31 - len(used))
    while len(blob) % 4: blob.append(0)
    at = len(blob); blob += data
    while len(blob) % 4: blob.append(0)
    table = bytes(blob[co:co + 84 * count]) + struct.pack('>6H2I32H', x1 + w, y1, extra, H, bpp, pad1, at, len(data), *rep)
    nco = len(blob); blob += table
    blob[g139:g139 + 32] = struct.pack('>4s7I', magic, mode, count + 1, x7, y7, fx, fy, nco)
    return prefix + bytes(blob), dict(extra=extra, x=x1 + w, y=y1, h=H, bpp=bpp, colours=len(used), bytes=len(data),
                                      edge_slope=round(slope, 3), last_drop=plan[-1][1] if plan else 0, merged_pixels=int(merged))
