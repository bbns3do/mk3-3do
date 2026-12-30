"""make_k213.py: v213 hidden-row crops for scenery cells (generalizes the v168 K168 strips).

A scenery cell drawn behind later planes has rows whose every opaque pixel is drawn over by one
later plane. Which rows depends only on that plane's position relative to the cell's own plane
(planes share worldy, so only x changes). For every (cell, covering plane) pair this tool tabulates,
for each relative x offset dx in a range, the cell's covered rows as three runs:
  top  rows [0, top)    covered from the cell's top
  bot  rows [bot, h)    covered to the cell's bottom
  band rows [b0, b1)    the largest covered run in between (0, 0 when none worth a split)
as a list of segments over dx (consecutive offsets with the same runs share one record).
At run time each cell merges the runs of its covering planes (rt_k213.inc) and is drawn from its
first uncovered row to its last, split in two around a covered band.

Pixel opacity is the bank's: index 0 (or a palette slot mapped to 0) is transparent. A covering
plane's pixel only counts if every frame draws it opaque: the run time checks once per palette
change that no CLUT entry the covering cells use is zero (that would make it transparent).

Usage (library): see k213_tables(); command line:
  make_k213.py <bank in> <bank header .h> <ranges json> <bank out> [--targets 6,5,4,2] [--order 6,5,4,2,1]
The bank keeps every byte; the K213 section is appended and its offset (from the stage blob) goes in
the R135 palette header's last word, which was 0.
"""
import sys, struct, json, re, numpy as np
from pathlib import Path

MAGIC = b'K213'
MINBAND = 4          # a band shorter than this is not recorded (a split costs a CCB)


def header_consts(h):
    s = Path(h).read_text()
    def num(name):
        m = re.search(r'#define %s (-?\d+)' % name, s); return int(m.group(1)) if m else None
    def arr(name):
        m = re.search(r'%s\[\d+\]=\{([^}]*)\}' % name, s); return [int(v) for v in m.group(1).split(',')]
    return dict(g127=num('GRAVE127_OFFSET'), crop=num('STAGE168_CROP_OFFSET'), x=arr('grave127_x'), y=arr('grave127_y'),
                g135=[int(v) for v in re.findall(r'#define GRAVE135_OFFSET (\d+)', s)], g139=num('GRAVE139_OFFSET'))


def unpack_rows(buf, off, w, h, bpp, rep):
    """packed 4/6-bit rows -> opaque mask (h, w), row byte offsets (from off).
    A pixel is opaque when its value is not 0 and its slot maps to a palette entry (rep)."""
    m = np.zeros((h, w), bool); pos = off; starts = []; used = set()
    for y in range(h):
        starts.append(pos - off); words = buf[pos] + 2
        bit = pos * 8 + 8; x = 0
        def rd(n):
            nonlocal bit
            v = 0
            for _ in range(n):
                v = (v << 1) | ((buf[bit >> 3] >> (7 - (bit & 7))) & 1); bit += 1
            return v
        while x < w:
            t = rd(2)
            if t == 0: break
            n = rd(6) + 1
            if t == 1:
                for k in range(n):
                    v = rd(bpp)
                    if x + k < w and v and rep[v]: m[y, x + k] = True; used.add(rep[v])
            elif t == 3:
                v = rd(bpp)
                if v and rep[v]: m[y, x:min(w, x + n)] = True; used.add(rep[v])
            x += n
        pos += words * 4
    return m, starts, used


def bank_cells(bank, delta, g127):
    g = delta + g127
    assert bank[g:g + 4] == b'G129', 'no G129 at the header offset'
    n = struct.unpack('>I', bank[g + 4:g + 8])[0]; out = []
    for i in range(n):
        p = g + 16 + 56 * i
        plane, pal, x, y, w, h, off, bpp, ln = struct.unpack('>6H3I', bank[p:p + 24]); rep = bank[p + 24:p + 56]
        x = x - 65536 if x >= 32768 else x; y = y - 65536 if y >= 32768 else y
        c = dict(i=i, plane=plane, palette=pal, x=x, y=y, w=w, h=h, off=off, bpp=bpp & 0xff, flip=bool(bpp & 0x100),
                 mixed=bool(pal & 0x8000), far=bool(off & 0x80000000), rep=rep)
        if not c['mixed'] and not c['far']:
            m, starts, used = unpack_rows(bank, delta + off, w, h, bpp & 0xff, rep)
            c['used'] = used
            c['mask'] = m[:, ::-1] if c['flip'] else m
            c['rows'] = starts
        out.append(c)
    return out


def far_cells(bank, delta, g139, plane):
    """the Graveyard's merged far layer (G139) in its shared mode: its cells as targets of plane `plane`.
    Cell ids are 0x8000 | index; the canvas origin is the header's (x, y), x scrolling with the plane."""
    p = delta + g139
    magic, mode, n, x7, y7, fx, fy, co = struct.unpack('>4s7I', bank[p:p + 32])
    assert magic == b'G139'
    if mode != 0: return [], None
    fx = fx - (1 << 32) if fx >= 1 << 31 else fx; fy = fy - (1 << 32) if fy >= 1 << 31 else fy
    out = []
    for i in range(n):
        q = delta + co + 84 * i
        x, y, w, h, bpp, pad, off, by = struct.unpack('>6H2I', bank[q:q + 20]); rep = struct.unpack('>32H', bank[q + 20:q + 84])
        m, starts, used = unpack_rows(bank, delta + off, w, h, bpp, rep)
        out.append(dict(i=0x8000 | i, plane=plane, palette=0, x=x, y=y, w=w, h=h, off=off, bpp=bpp, flip=False,
                        mixed=False, far=True, rep=rep, mask=m, rows=starts, used=set()))
    return out, (fx, fy)


def plane_masks(cells, planes):
    PM = {}
    for p in planes:
        cs = [c for c in cells if c['plane'] == p and 'mask' in c]
        if not cs: continue
        x0 = min(c['x'] for c in cs); y0 = min(c['y'] for c in cs)
        W = max(c['x'] + c['w'] for c in cs) - x0; H = max(c['y'] + c['h'] for c in cs) - y0
        M = np.zeros((H, W), bool)
        for c in cs: M[c['y'] - y0:c['y'] - y0 + c['h'], c['x'] - x0:c['x'] - x0 + c['w']] |= c['mask']
        PM[p] = (x0, y0, M)
    return PM


def runs(cov, minband=MINBAND):
    h = len(cov); top = 0
    while top < h and cov[top]: top += 1
    if top == h: return (h, h, 0, 0)
    bot = h
    while bot > top and cov[bot - 1]: bot -= 1
    b0 = b1 = 0; y = top
    while y < bot:
        if cov[y]:
            e = y
            while e < bot and cov[e]: e += 1
            if e - y > b1 - b0: b0, b1 = y, e
            y = e
        else: y += 1
    if b1 - b0 < minband: b0 = b1 = 0
    return (top, bot, b0, b1)


def cover_states(c, q, dy, lo, hi):
    """covered rows of cell c by plane mask q=(x0,y0,M) for dx in [lo, hi]: list of run tuples.
    dx = (screen x of Q's canvas) - (screen x of T's canvas); dy likewise (constant)."""
    qx0, qy0, QM = q; m = c['mask']; h, w = m.shape; n = hi - lo + 1
    cov = np.ones((h, n), bool)
    for yy in range(h):
        cols = np.nonzero(m[yy])[0]
        if len(cols) == 0: continue
        qr = c['y'] + yy - dy - qy0          # Q canvas row behind this cell row
        if not (0 <= qr < QM.shape[0]): cov[yy] = False; continue
        row = QM[qr]
        # Q column behind cell column k at offset dx: c.x + k - dx - qx0
        acc = np.ones(n, bool)
        for k in cols:
            base = c['x'] + k - qx0          # minus dx
            idx = base - np.arange(lo, hi + 1)
            ok = (idx >= 0) & (idx < len(row))
            v = np.zeros(n, bool); v[ok] = row[idx[ok]]
            acc &= v
            if not acc.any(): break
        cov[yy] = acc
    return cov


WPX = {4: .0336, 6: .0499}


def row_costs(c):
    """us per row under the corrected FZ-1 model (row overhead, source pixels, drawn pixels)"""
    return 0.762 + 0.0359 * c['w'] + WPX.get(c['bpp'], .06) * c['mask'].sum(1)


def state_gain(st, cost):
    t, b, m0, m1 = st
    return cost[:t].sum() + cost[b:].sum() + (cost[m0:m1].sum() - 4.5 if m1 > m0 else 0)


def segments(cov, lo, c, tol):
    """[(dx_first, count, runs)] over the offsets, the uncovered ends dropped. Neighbouring offsets
    are merged into one segment (covering the rows covered at all of them) while the cost of the
    rows given up, summed over the offsets, stays under tol us (each offset counted once)."""
    h, n = cov.shape; cost = row_costs(c)
    segs = []   # [first, count, cov AND, runs, gain sum of members]
    for j in range(n):
        v = cov[:, j]; st = runs(v); g = state_gain(st, cost)
        if segs and segs[-1][1] < 255:
            s = segs[-1]
            if st == s[3] and (s[2] == v).all(): s[1] += 1; s[4] += g; continue
        segs.append([lo + j, 1, v.copy(), st, g])
    if tol > 0 and len(segs) > 1:
        import heapq
        def loss(a, b):
            if a[1] + b[1] > 255: return None
            v = a[2] & b[2]; st = runs(v); g = state_gain(st, cost) * (a[1] + b[1])
            return (a[4] + b[4] - g, v, st, g)
        nxt = list(range(1, len(segs))) + [-1]; prv = [-1] + list(range(len(segs) - 1)); ver = [0] * len(segs); alive = [True] * len(segs)
        heap = []
        def push(k):
            j = nxt[k]
            if j < 0: return
            r = loss(segs[k], segs[j])
            if r and r[0] <= tol: heapq.heappush(heap, (r[0], k, j, ver[k], ver[j]))
        for k in range(len(segs) - 1): push(k)
        while heap:
            l, k, j, vk, vj = heapq.heappop(heap)
            if not (alive[k] and alive[j] and ver[k] == vk and ver[j] == vj and nxt[k] == j): continue
            r = loss(segs[k], segs[j])
            if not r or r[0] > tol: continue
            a_ = segs[k]; segs[k] = [a_[0], a_[1] + segs[j][1], r[1], r[2], r[3]]
            alive[j] = False; nxt[k] = nxt[j]
            if nxt[j] >= 0: prv[nxt[j]] = k
            ver[k] += 1
            if prv[k] >= 0: push(prv[k])
            push(k)
        segs = [segs[k] for k in range(len(segs)) if alive[k]]
    none = (0, h, 0, 0)
    while segs and segs[0][3] == none: segs.pop(0)
    while segs and segs[-1][3] == none: segs.pop()
    return [(s[0], s[1], s[3]) for s in segs]


def k213_tables(bank, delta, hdr, ranges, targets, order, margin=0, tol=0., maxpairs=8, far=0):
    """ranges: {plane: (min, max)} of the plane's screen x origin (grave127_x - worldx) seen in play.
    far: the plane number of a G139 far layer to crop (its cells are targets; its range is the far
    canvas origin's, h[5] - worldx)."""
    cells = bank_cells(bank, delta, hdr['g127'])
    PM = plane_masks(cells, order)
    yorg = {p: hdr['y'][p - 1] for p in range(1, len(hdr['y']) + 1)}
    tcells = cells
    if far:
        fc, org = far_cells(bank, delta, hdr['g139'], far)
        assert fc, 'the far layer is not in its shared mode'
        tcells = fc + [c for c in cells if c['plane'] != far]; yorg[far] = org[1]
    pairs = []   # (cell, Q, dx_lo, segs)
    for T in targets:
        later = order[order.index(T) + 1:]
        cand = []
        for c in tcells:
            if c['plane'] != T or 'mask' not in c or c['h'] > 255: continue
            for Q in later:
                if Q not in PM: continue
                dy = yorg[Q] - yorg[T]
                lo = ranges[Q][0] - ranges[T][1] - margin; hi = ranges[Q][1] - ranges[T][0] + margin
                cov = cover_states(c, PM[Q], dy, lo, hi)
                segs = segments(cov, lo, c, tol)
                if segs:
                    cost = row_costs(c)
                    # what the pair saves, summed over the offsets of the range seen in play
                    val = sum(n * state_gain(st, cost) for x, n, st in segs)
                    cand.append((val, Q, segs))
            # v213: each cell merges at most maxpairs pairs at run time (the merge costs CPU)
            cand.sort(key=lambda e: -e[0])
            for val, Q, segs in sorted(cand[:maxpairs], key=lambda e: -e[1]):
                pairs.append((c, Q, segs))
            cand = []
    return cells, PM, pairs


def palette_masks(cells, pairs):
    """per bank palette, the CLUT entries the covering planes' cells draw (bit j of word j >> 5)"""
    qs = set(Q for _, Q, _ in pairs); npal = 1 + max(c['palette'] & 0x7fff for c in cells)
    masks = [[0, 0] for _ in range(npal)]
    for c in cells:
        if c['plane'] in qs and 'mask' in c:
            for j in c['used']: masks[c['palette']][j >> 5] |= 1 << (j & 31)
    return masks


def encode(pairs, k168_count, masks):
    """K213 section, 20-byte head '>4sIIII': magic, offset of the reserve, pair count, offset of the
    palette block, offset of the event block (offsets from the section). The reserve (its size, then that
    many zero bytes) holds the run time's state.
    Pair records '>HBBhHI': cell, Q, 0, dx of the first segment, segment count, offset of the segments;
    segments 5 bytes each: count, top, bot, b0, b1 (dx runs on from the record's first dx).
    Palette block: palette count, then two words per palette (the CLUT entries the covering cells draw).
    Event block: group count, then per (plane, nearer plane) group '>BBhHHI' (T, Q, base dx, event count,
    pair count, offset); at the offset the group's pairs (u16 pair numbers), then its events, u16 each:
    (dx - base) << pb | the pair's place in the group (pb: the bits that the pair count needs, at least 1): every offset where a pair of the group changes
    segment or enters or leaves its table, sorted by dx. The run time walks them as the offset moves and
    redoes only those cells."""
    HEAD = 20
    recs = b''; data = b''; base = HEAD + 12 * len(pairs)
    for c, Q, segs in pairs:
        dx0 = segs[0][0]; body = b''; x = dx0
        for sg in segs:
            assert sg[0] >= x
            if sg[0] > x:   # a gap of uncovered offsets inside the list
                gap = sg[0] - x
                while gap: k = min(gap, 255); body += struct.pack('>5B', k, 0, c['h'], 0, 0); gap -= k
            t, b_, m0, m1 = sg[2]; body += struct.pack('>5B', sg[1], t, b_, m0, m1); x = sg[0] + sg[1]
        recs += struct.pack('>HBBhHI', c['i'], Q, 0, dx0, len(body) // 5, base + len(data)); data += body
    out = bytearray(bytes(HEAD) + recs + data)
    while len(out) & 3: out += b'\0'
    po = len(out); out += struct.pack('>I', len(masks)) + b''.join(struct.pack('>II', *m) for m in masks)
    groups = {}
    for k, (c, Q, segs) in enumerate(pairs):
        x = segs[0][0]; marks = [x]
        for sg in segs:
            marks.append(sg[0]); x = sg[0] + sg[1]
        marks.append(x)
        for m in sorted(set(marks)): groups.setdefault((c['plane'], Q), []).append((m, k))
    eo = len(out); keys = sorted(groups)
    out += struct.pack('>I', len(keys)); gbase = len(out) + 12 * len(keys); body = b''
    for T, Q in keys:
        ev = sorted(groups[(T, Q)]); ks = sorted(set(k for _, k in ev)); loc = {k: j for j, k in enumerate(ks)}
        base = ev[0][0]
        pb = max(1, (len(ks) - 1).bit_length())   # bits for the pair's place (the run time works it out the same way)
        assert ev[-1][0] - base < 1 << (16 - pb), 'v213 event packing: %d pairs, dx span %d' % (len(ks), ev[-1][0] - base)
        out += struct.pack('>BBhHHI', T, Q, base, len(ev), len(ks), gbase + len(body))
        body += b''.join(struct.pack('>H', k) for k in ks) + b''.join(struct.pack('>H', (m - base) << pb | loc[k]) for m, k in ev)
    out += body
    while len(out) & 3: out += b'\0'
    # v213: the run time's own state lives in a zeroed reserve at the end of the section, not on the heap:
    # a 10 KB AllocMem at that point of the game cost the Rooftop 43 KB of free memory. Sizes are the
    # ARM structures' (K213State about 2.3 KB, K213Cell 40 bytes, K213Pair 28, a CCB 68) with room to spare;
    # the run time checks.
    cellset = []; bands = set()
    for c, Q, segs in pairs:
        if c['i'] not in cellset: cellset.append(c['i'])
        if any(sg[2][3] > sg[2][2] for sg in segs): bands.add(c['i'])
    hs = {c['i']: c['h'] for c, _, _ in pairs}
    need = 2600 + 48 * len(cellset) + 4 * len(cellset) + 32 * len(pairs) + 4 * 256 + 2 * sum((hs[i] + 7) // 8 for i in cellset) + 8 + 68 * len(bands) + 64
    need = (need + 3) & ~3
    ro = len(out); out += struct.pack('>I', need) + bytes(need)
    out[0:HEAD] = struct.pack('>4sIIII', MAGIC, ro, len(pairs), po, eo)
    return bytes(out)


def main():
    a = sys.argv[1:]
    bank_in, hdr_h, ranges_json, bank_out = a[:4]
    opt = dict(zip(a[4::2], a[5::2]))
    bank = bytearray(Path(bank_in).read_bytes()); hdr = header_consts(hdr_h)
    delta = bank.find(b'G129') - hdr['g127']
    rng = {int(k): tuple(v) for k, v in json.loads(Path(ranges_json).read_text()).items()}
    order = [int(v) for v in opt['--order'].split(',')]; targets = [int(v) for v in opt['--targets'].split(',')]
    assert order == sorted(order, reverse=True), 'planes are drawn far to near (the run time takes nearer planes from the table)'
    margin = int(opt.get('--margin', '16')); tol = float(opt.get('--tol', '0')); maxpairs = int(opt.get('--maxpairs', '8'))
    cells, PM, pairs = k213_tables(bytes(bank), delta, hdr, rng, targets, order, margin, tol, maxpairs, int(opt.get('--far', '0')))
    # the section is found through the R135 palette header's last word (0 in every bank before v213)
    r = [o for o in hdr['g135'] if bank[delta + o:delta + o + 4] == b'R135']
    assert len(r) == 1, 'no single R135 header at the header offsets'
    rp = delta + r[0] + 28
    assert bank[rp:rp + 4] == bytes(4), 'R135 spare word in use'
    while len(bank) & 3: bank += b'\0'
    sec_off = len(bank) - delta
    sec = encode(pairs, 0, palette_masks(cells, pairs))
    bank[rp:rp + 4] = struct.pack('>I', sec_off)
    bank += sec
    Path(bank_out).write_bytes(bytes(bank))
    nseg = sum(len(s) for _, _, s in pairs)
    print('%s: %d pairs, %d segments, section %d bytes (bank %d -> %d)' % (bank_out, len(pairs), nseg, len(sec), len(bank) - len(sec), len(bank)))


if __name__ == '__main__':
    main()
