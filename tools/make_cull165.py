"""v165: remove Graveyard scenery pixels that the planes in front always cover.

Every scenery plane scrolls at a fixed fraction of plane 1 (scroll table
1.75/1.5/1.25/1.0/0.75/0.5), so for a given plane-1 position every other plane
sits within a few pixels of a known place. A back pixel that the opaque union
of the planes in front covers for every plane-1 position in KEY_RANGE, and
for every deviation inside the envelope below, is never visible. This tool
makes those pixels transparent in the packed source rows (each row keeps its
word count, so nothing in the bank moves) and appends one "patch" CEL per
trimmed cell that holds exactly the removed pixels.

At run time rt_cull165.inc checks the envelope once per frame (all planes
submitted this frame, plane positions inside the envelope, occluder palettes
without transparent entries). When the check fails the patch CEL is drawn
straight after its trimmed cell, which reproduces the original cell exactly,
so the rendered frame never changes.

Inputs:  grave_assets/ARTGRAV{,164}_{shared,static}.BIN, rt/grave122_bank.h, rt/grave164_bank.h
Outputs: grave_assets/ARTGRAV165{,F4}_{shared,static}.BIN, rt/grave165_cull.h, cull165_report.json
"""
from pathlib import Path
import hashlib, json, re, struct, sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from _pack_grave import pack

# Plane model, measured in Opera from the plane prims of the four bench scripts
# (rt165_dev records the deviation range seen in a run):
# world_p = ((world_1 * A_p) >> 16) + C_p + dev, dev in [LO_p, HI_p].
# A_p is (8 - p) / 7 in 16.16 (the scroll table ratios relative to plane 1).
MODEL = {2: (56174, -45, -2, 2), 3: (46811, -43, -4, 4), 4: (37449, -45, -5, 6),
         5: (28087, 190, -7, 7), 6: (18725, -42, -9, 9)}
MARGIN = 2                      # extra pixels of deviation accepted on both sides
KEY_RANGE = (16, 548)           # plane-1 world x: camera 0..580 plus overshoot and drift
MIN_REMOVED = 64                # smaller removals are not worth a patch CEL

def model(p):
    a, c, lo, hi = MODEL[p]
    return a, c, lo - MARGIN, hi + MARGIN

def nominal(p, w1):
    if p == 1:
        return w1
    a, c, _, _ = model(p)
    return ((w1 * a) >> 16) + c

def unpack(buf, w, h, bpp):
    """packed rows -> values (0 = transparent), row byte offsets and row byte lengths"""
    out = np.zeros((h, w), np.int32); pos = 0; starts = []; lens = []
    for y in range(h):
        words = buf[pos] + 2; starts.append(pos); lens.append(words * 4)
        bit = pos * 8 + 8; x = 0
        def rd(n):
            nonlocal bit
            v = 0
            for _ in range(n):
                v = (v << 1) | ((buf[bit >> 3] >> (7 - (bit & 7))) & 1); bit += 1
            return v
        while x < w:
            typ = rd(2)
            if typ == 0:
                break
            n = rd(6) + 1
            if typ == 1:
                for k in range(n):
                    v = rd(bpp)
                    if x + k < w: out[y, x + k] = v
            elif typ == 3:
                v = rd(bpp); out[y, x:min(w, x + n)] = v
            x += n
        pos += words * 4
    return out, starts, lens

def parse(blob, o127, o139):
    def u32(o): return struct.unpack('>I', blob[o:o + 4])[0]
    assert u32(o127) == 0x47313239 and u32(o127 + 12) == 56
    cells = []
    for i in range(u32(o127 + 4)):
        o = o127 + 16 + 56 * i
        pl, pa, x, y, w, h = struct.unpack('>6H', blob[o:o + 12]); off, bpp, nb = struct.unpack('>3I', blob[o + 12:o + 24])
        cells.append(dict(kind='grave127', idx=i, plane=pl, palette=pa, x=x, y=y, w=w, h=h, off=off, bpp=bpp, bytes=nb,
                          rep=list(blob[o + 24:o + 56])))
    if o139 is not None:
        assert u32(o139) == 0x47313339 and u32(o139 + 4) == 0
        hx, hy = struct.unpack('>2i', blob[o139 + 20:o139 + 28])
        for i in range(u32(o139 + 8)):
            o = u32(o139 + 28) + 84 * i
            x, y, w, h, bpp, _ = struct.unpack('>6H', blob[o:o + 12]); off, nb = struct.unpack('>2I', blob[o + 12:o + 20])
            cells.append(dict(kind='far', idx=i, plane=6, x=x, y=y, w=w, h=h, off=off, bpp=bpp, bytes=nb, hx=hx, hy=hy,
                              rep=list(struct.unpack('>32H', blob[o + 20:o + 84]))))
    for c in cells:
        v, starts, lens = unpack(blob[c['off']:c['off'] + c['bytes'] + 8], c['w'], c['h'], c['bpp'])
        assert sum(lens) == c['bytes'], (c['kind'], c['idx'])
        c['val'], c['row_off'], c['row_len'] = v, starts, lens
        rep = np.array(c['rep']); c['opaque'] = (v > 0) & (rep[v & 31] != 0)
    return cells

def plane_origin(c, gx, gy):
    """plane-space position of the cell's art (0,0); screen = plane space - world"""
    if c['kind'] == 'far':
        return c['hx'] + c['x'], c['hy'] + c['y']
    return gx[c['plane'] - 1] + c['x'], gy[c['plane'] - 1] + c['y']

def removable(cells, gx, gy):
    unions = {}
    for p in (1, 2, 3, 4, 5):
        cs = [c for c in cells if c['kind'] == 'grave127' and c['plane'] == p]
        org = [plane_origin(c, gx, gy) for c in cs]
        X0 = min(o[0] for o in org); Y0 = min(o[1] for o in org)
        X1 = max(o[0] + c['w'] for o, c in zip(org, cs)); Y1 = max(o[1] + c['h'] for o, c in zip(org, cs))
        u = np.zeros((Y1 - Y0, X1 - X0), bool)
        for o, c in zip(org, cs):
            u[o[1] - Y0:o[1] - Y0 + c['h'], o[0] - X0:o[0] - X0 + c['w']] |= c['opaque']
        unions[p] = (X0, Y0, u)
    def env(p):
        return (0, 0) if p == 1 else model(p)[2:]
    eroded = {}
    def shift_and(u, lo, hi):
        h, w = u.shape; out = np.ones_like(u)
        for s in range(lo, hi + 1):
            sh = np.zeros_like(u)
            if 0 <= s < w: sh[:, s:] = u[:, :w - s]
            elif -w < s < 0: sh[:, :w + s] = u[:, -s:]
            out &= sh
        return out
    result = {}
    for c in cells:
        pb = c['plane']
        fronts = [p for p in (1, 2, 3, 4, 5) if p < pb]
        if not fronts:
            continue
        Pbx, Pby = plane_origin(c, gx, gy); h, w = c['h'], c['w']
        lob, hib = env(pb); G = np.ones((h, w), bool)
        for p in fronts:
            lop, hip = env(p); key = (p, lop - hib, hip - lob)
            if key not in eroded:
                eroded[key] = shift_and(unions[p][2], key[1], key[2])
        qx = np.arange(w)
        for w1 in range(KEY_RANGE[0], KEY_RANGE[1] + 1):
            nb = nominal(pb, w1); cov = np.zeros((h, w), bool)
            for p in fronts:
                lop, hip = env(p); Ue = eroded[(p, lop - hib, hip - lob)]; X0, Y0, _ = unions[p]
                # pixel q of this cell sits at plane-p coordinate Pb + q + (world_p - world_pb)
                ox = Pbx + (nominal(p, w1) - nb) - X0; oy = Pby - Y0
                ys0, ys1 = max(0, -oy), min(h, Ue.shape[0] - oy); xs0, xs1 = max(0, -ox), min(w, Ue.shape[1] - ox)
                if ys1 > ys0 and xs1 > xs0:
                    cov[ys0:ys1, xs0:xs1] |= Ue[ys0 + oy:ys1 + oy, xs0 + ox:xs1 + ox]
            # columns that cannot be on screen at this camera position need no cover
            sx_lo = Pbx + qx - nb - hib; sx_hi = Pbx + qx - nb - lob
            cov[:, (sx_hi < 0) | (sx_lo >= 320)] = True
            G &= cov
        result[(c['kind'], c['idx'])] = G & c['opaque']
    return result

def encode(cells, R, blob):
    """trim rows in place (same word count per row), build patch CELs; returns new blob, patch list, stats"""
    original = bytes(blob); blob = bytearray(blob); patches = []; stats = []
    for c in cells:
        rem = R.get((c['kind'], c['idx']))
        if rem is None or rem.sum() < MIN_REMOVED:
            continue
        v = c['val']; keep = np.zeros_like(rem); removed = 0
        for y in range(c['h']):
            if not rem[y].any():
                continue
            row = np.where(rem[y], 0, v[y])
            enc = pack([[int(t) for t in row]], c['bpp'])
            if len(enc) <= c['row_len'][y]:
                o = c['off'] + c['row_off'][y]
                padded = bytearray(enc) + bytes(c['row_len'][y] - len(enc))
                padded[0] = c['row_len'][y] // 4 - 2          # same row length as before
                blob[o:o + c['row_len'][y]] = padded
                keep[y] = rem[y]; removed += int(rem[y].sum())
        if removed < MIN_REMOVED:                              # not worth a patch: restore the rows
            blob[c['off']:c['off'] + c['bytes']] = original[c['off']:c['off'] + c['bytes']]
            continue
        ys, xs = np.nonzero(keep); y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        pv = np.where(keep[y0:y1, x0:x1], v[y0:y1, x0:x1], 0)
        data = pack([[int(t) for t in r] for r in pv], c['bpp'])
        patches.append(dict(kind=c['kind'], idx=c['idx'], dx=int(x0), dy=int(y0), w=int(x1 - x0), h=int(y1 - y0),
                            bpp=c['bpp'], data=data, removed=removed))
        stats.append(dict(cell='%s#%d' % (c['kind'], c['idx']), plane=c['plane'], opaque=int(c['opaque'].sum()),
                          removed=removed, patch_bytes=len(data)))
    return blob, patches, stats

def check(blob, cells, patches):
    """decode trimmed cell + patch and compare with the original pixels"""
    for p in patches:
        c = next(c for c in cells if (c['kind'], c['idx']) == (p['kind'], p['idx']))
        v, _, _ = unpack(blob[c['off']:c['off'] + c['bytes'] + 8], c['w'], c['h'], c['bpp'])
        pv, _, _ = unpack(p['data'] + bytes(8), p['w'], p['h'], p['bpp'])
        merged = v.copy(); sub = merged[p['dy']:p['dy'] + p['h'], p['dx']:p['dx'] + p['w']]
        assert not (sub[pv > 0] > 0).any(), 'patch overlaps kept pixels'
        sub[pv > 0] = pv[pv > 0]
        rep = np.array(c['rep'])
        a = np.where(c['opaque'], c['val'], 0); b = np.where((merged > 0) & (rep[merged & 31] != 0), merged, 0)
        assert (a == b).all(), 'trimmed + patch != original for %s %d' % (p['kind'], p['idx'])

def bank_offsets(header):
    text = (ROOT / 'rt' / header).read_text()
    o127 = int(re.search(r'#define GRAVE127_OFFSET (\d+)', text).group(1))
    o139 = int(re.search(r'#define GRAVE139_OFFSET (\d+)', text).group(1))
    gx = [int(v) for v in re.search(r'grave127_x\[7\]=\{([^}]*)\}', text).group(1).split(',')]
    gy = [int(v) for v in re.search(r'grave127_y\[7\]=\{([^}]*)\}', text).group(1).split(',')]
    return o127, o139, gx, gy

def main():
    report = {}; header_tables = None; sections = {}
    for floor, src_tag, out_tag, header in ((6, '', '165', 'grave122_bank.h'), (4, '164', '165F4', 'grave164_bank.h')):
        o127, o139, gx, gy = bank_offsets(header)
        for mode in ('shared', 'static'):
            raw = (ROOT / 'grave_assets' / ('ARTGRAV%s_%s.BIN' % (src_tag, mode))).read_bytes()
            n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n; prefix, blob = raw[:tag], raw[tag:]
            cells = parse(blob, o127, o139 if mode == 'shared' else None)
            R = removable(cells, gx, gy)
            new, patches, stats = encode(cells, R, blob)
            check(new, cells, patches)
            start = len(new)
            assert start % 4 == 0
            section = bytearray(b'C165') + struct.pack('>I', len(patches))
            table = []
            for p in patches:
                while len(section) % 4: section.append(0)
                table.append((p, start + len(section))); section += p['data']
            while len(section) % 4: section.append(0)
            out = prefix + bytes(new) + bytes(section)
            name = 'ARTGRAV%s_%s.BIN' % (out_tag, mode)
            (ROOT / 'grave_assets' / name).write_bytes(out)
            sections[(floor, mode)] = (start, table)
            report[name] = dict(bytes_before=len(raw), bytes_after=len(out), patches=len(patches), cells=stats,
                                removed=sum(s['removed'] for s in stats), sha256=hashlib.sha256(out).hexdigest())
            print('%s: %d -> %d bytes, %d cells trimmed, %d pixels removed' % (name, len(raw), len(out), len(patches),
                  report[name]['removed']))
    # all variants must remove the same pixels so one table describes them
    keyset = {k: [(p['kind'], p['idx'], p['dx'], p['dy'], p['w'], p['h'], len(p['data'])) for p, _ in v[1]] for k, v in sections.items()}
    assert keyset[(6, 'shared')] == keyset[(4, 'shared')] and keyset[(6, 'static')] == keyset[(4, 'static')]
    shared = sections[(6, 'shared')][1]
    lines = ['/* Generated by tools/make_cull165.py: never-visible Graveyard scenery pixels removed. */',
             '#define GRAVE165_PATCHES %d' % len(shared),
             '#define GRAVE165_KEY_LO %d' % KEY_RANGE[0], '#define GRAVE165_KEY_HI %d' % KEY_RANGE[1]]
    lines.append('/* plane 2..6: world_p = ((world_1*a)>>16)+c, accepted deviation lo..hi */')
    lines.append('static const int grave165_model[5][4]={%s};' % ','.join('{%d,%d,%d,%d}' % model(p) for p in (2, 3, 4, 5, 6)))
    lines.append('typedef struct {u8 far,cell;short dx,dy;u16 w,h,bpp;u32 offset;} Grave165Patch;')
    def rows(floor, mode):
        start, table = sections[(floor, mode)]
        return ',\n'.join('  {%d,%d,%d,%d,%d,%d,%d,%d}' % (p['kind'] == 'far', p['idx'], p['dx'], p['dy'], p['w'], p['h'], p['bpp'], o)
                          for p, o in table)
    for floor in (6, 4):
        lines.append('#ifndef RT164_FLOOR4' if floor == 6 else '#else')
        for mode, cond in (('static', '#ifdef RT139_STATIC'), ('shared', '#else')):
            start, table = sections[(floor, mode)]
            lines.append(cond)
            lines.append('#define GRAVE165_SECTION %d' % start)
            lines.append('#define GRAVE165_COUNT %d' % len(table))
            lines.append('static const Grave165Patch grave165_patch[%d]={\n%s};' % (max(1, len(table)), rows(floor, mode) or '  {0}'))
        lines.append('#endif')
    lines.append('#endif')
    # palette indices that occluder cells (planes 1..5) can draw: a zero colour there breaks the cover
    o127, o139, gx, gy = bank_offsets('grave122_bank.h')
    raw = (ROOT / 'grave_assets' / 'ARTGRAV_shared.BIN').read_bytes(); n = struct.unpack('>I', raw[:4])[0]
    cells = parse(raw[4 + 12 * n:], o127, None)
    used = {}
    for c in cells:
        if c['plane'] <= 5:
            m = used.setdefault(c['palette'], 0)
            for v in np.unique(c['val'][c['opaque']]):
                m |= 1 << int(c['rep'][v & 31])
            used[c['palette']] = m
    lines.append('/* per palette: 64-bit mask of colour indices drawn by occluder cells */')
    lines.append('static const u32 grave165_used[%d][2]={%s};' % (13, ','.join('{0x%08xu,0x%08xu}' % (used.get(i, 0) & 0xffffffff, used.get(i, 0) >> 32) for i in range(13))))
    (ROOT / 'rt' / 'grave165_cull.h').write_text('\n'.join(lines) + '\n')
    report['model'] = {str(p): model(p) for p in MODEL}; report['key_range'] = KEY_RANGE; report['margin'] = MARGIN
    (ROOT / 'cull165_report.json').write_text(json.dumps(report, indent=1))

if __name__ == '__main__':
    main()
