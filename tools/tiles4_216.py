"""v216k (visual change, the user's call): the Graveyard's stage tiles (the moon's animation
frames and the other animated images, 26 tiles of 31 colours, 6-bit) cut to 15 colours and
stored 4-bit, and the bytes this frees taken out of the bank.

The tiles and the floor sit at the start of the bank (the T6P section). They are packed again
from its header on, and everything after them moves down by the bytes saved, so every offset
into the bank past that point is moved too:

- the bank header (rt/grave164_bank.h): GRAVE127_OFFSET, GRAVE139_OFFSET, GRAVE135_OFFSET;
- G129: each scenery cell's pixel offset;
- G139: the far cell table offset and each far cell's pixel offset;
- R135: its three section offsets;
- the cull patches (rt/grave165_cull.h, the 4-bit floor, shared far layer branch).

The 15 colours are chosen per tile as for the other 4-bit images (far4_216.reduce15: weighted
k-medoids on 5-bit RGB; each other colour maps to its nearest kept one). Kept colours stay
palette indices, so fades still apply. The runtime draws a tile whose record ends in 4 as a
4-bit CEL (RT216_TILE4).

usage: tiles4_216.py BANK.BIN HEADER.h CULL.h OUT.BIN OUT_HEADER.h OUT_CULL.h [--report R.json]
(grave_assets/ARTGRAV165F4_shared.BIN rt/grave164_bank.h rt/grave165_cull.h
 grave_assets/ARTGRAV216T_shared.BIN rt/grave216t_bank.h rt/grave216t_cull.h)
"""
from pathlib import Path
import argparse, collections, json, re, struct, sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from _pack_grave import pack
from repack_stage62 import unpack_rows
from convert_fighters63 import palettes
from far4_216 import reduce15


def labels_of(path):
    lab = {}; cur = []; fresh = False
    for line in path.read_text().splitlines():
        if not line.strip(): continue
        if not line[0].isspace():
            if 'EQU' in line: continue
            if not fresh: cur = []
            name = line.strip(); cur.append(name); lab.setdefault(name, []); fresh = True; continue
        t = line.split(None, 1)
        if len(t) > 1 and t[0] in ('DCDU', 'DCWU', 'DCB', 'DCD', 'DCW'):
            fresh = False
            for name in cur: lab[name].extend(v.strip() for v in t[1].split(','))
    return lab


def tile_palettes(asm):
    """(page, u, v, w, h) -> palette name, from the stage's image headers: X: DCDU X_TPG; DCWU w,h,..; DCDU PAL."""
    lab = labels_of(asm); out = {}
    for name, v in lab.items():
        if len(v) >= 6 and v[0].replace(' ', '').startswith(name + '_TPG'):
            tpg = lab.get(name + '_TPG')
            if not tpg: continue
            num = lambda e: int(eval(e.replace(' ', ''), {'__builtins__': {}}))
            out[(num(tpg[0]), num(tpg[1]), num(tpg[2]), num(v[1]), num(v[2]))] = v[5]
    return out


def main():
    ap = argparse.ArgumentParser()
    for a in ('bank', 'header', 'cull', 'out', 'out_header', 'out_cull'): ap.add_argument(a)
    ap.add_argument('--report')
    args = ap.parse_args()
    raw = Path(args.bank).read_bytes(); htext = Path(args.header).read_text(); ctext = Path(args.cull).read_text()
    n = struct.unpack('>I', raw[:4])[0]; tag = 4 + 12 * n
    prefix, blob = raw[:tag], raw[tag:]
    g127 = int(re.search(r'#define GRAVE127_OFFSET (\d+)', htext).group(1))
    g139 = int(re.search(r'#define GRAVE139_OFFSET (\d+)', htext).group(1))
    g135s = [int(m) for m in re.findall(r'#define GRAVE135_OFFSET (\d+)', htext)]
    g135 = [o for o in g135s if blob[o:o + 4] == b'R135']; assert len(g135) == 1
    g135 = g135[0]
    magic, cnt, one, hb = struct.unpack('>4sIII', blob[:16]); assert magic == b'T6P '
    pals = palettes(ROOT / 'data/mkpalrgb.s'); tpal = tile_palettes(ROOT / 'data/mkgrave122.s')
    recs = []; r = 16
    for i in range(cnt):
        pg, parts, u, v, w, h, oh, ol = struct.unpack('>BBHHHHHH', blob[r:r + 14])
        rep = list(blob[r + 14:r + 46]); pad2 = struct.unpack('>H', blob[r + 46:r + 48])[0]
        recs.append(dict(at=r, pg=pg, parts=parts, u=u, v=v, w=w, h=h, off=(oh << 16) | ol, rep=rep, pad2=pad2)); r += 48
    fw, fh, foh, fol = struct.unpack('>HHHH', blob[r:r + 8]); frec_at = r; foff = (foh << 16) | fol
    floor_bytes = g127 - foff
    assert r + 8 + 32 == hb or r + 8 <= hb, 'tiles4_216: unexpected T6P header'
    # the floor must be the last thing before G129 (4-bit rows: w*h/2 bytes)
    assert floor_bytes == fw * fh // 2, 'tiles4_216: the floor is not 4-bit or not last (%d)' % floor_bytes
    new = bytearray(blob[:hb]); report = []; done = {}
    for t in recs:
        key = (t['off'], t['w'], t['h'])
        k5 = (t['pg'], t['u'], t['v'], t['w'], t['h'])
        if k5 not in tpal:   # headers this parser misses (labels in a run): the moon frames are 65 rows, the rest 43
            assert t['h'] in (65, 43), k5; tpal[k5] = 'MOONANI_P' if t['h'] == 65 else 'GRAVES_P'
        pal = pals[tpal[k5]]
        if key in done:   # a tile sharing pixels with another keeps that tile's data and colours
            t.update(done[key]); continue
        rows, end = unpack_rows(blob, t['off'], t['w'], t['h'], 6)
        rows = [[int(x) for x in row] for row in rows]
        counts = collections.Counter(c for row in rows for c in row if c)
        rgb = {c: pal[t['rep'][c]] for c in counts}
        if len(counts) > 15: keep, near = reduce15(counts, rgb)
        else: keep, near = sorted(counts), {c: c for c in counts}
        keep = sorted(keep, key=lambda c: (-counts[c], c)); slot = {c: j + 1 for j, c in enumerate(keep)}
        coded = [[slot[near[c]] if c else 0 for c in row] for row in rows]
        data = bytes(pack(coded, 4))
        dec, used = unpack_rows(data + bytes(8), 0, t['w'], t['h'], 4)
        assert [[int(x) for x in row] for row in dec] == coded and used == len(data)
        while len(new) % 4: new.append(0)
        noff = len(new); new += data
        newrep = [0] + [t['rep'][c] for c in keep]; newrep += [0] * (32 - len(newrep))
        c5 = lambda c: (c & 31, (c >> 5) & 31, (c >> 10) & 31)
        dist = lambda a, b: sum((s - q) ** 2 for s, q in zip(c5(rgb[a]), c5(rgb[b]))) ** 0.5
        moved = [c for c in counts if near[c] != c]
        report.append(dict(tile=(t['pg'], t['u'], t['v'], t['w'], t['h']), palette=tpal[(t['pg'], t['u'], t['v'], t['w'], t['h'])],
                           colours=(len(counts), len(keep)), bytes=(end, len(data)), pixels=sum(counts.values()),
                           changed=sum(counts[c] for c in moved),
                           mean_shift=round(sum(counts[c] * dist(c, near[c]) for c in moved) / max(1, sum(counts[c] for c in moved)), 2),
                           max_shift=round(max([dist(c, near[c]) for c in moved] or [0]), 2)))
        done[key] = dict(noff=noff, newrep=newrep); t.update(done[key])
    for t in recs:
        new[t['at']:t['at'] + 48] = struct.pack('>BBHHHHHH', t['pg'], t['parts'], t['u'], t['v'], t['w'], t['h'], t['noff'] >> 16, t['noff'] & 0xffff) \
                                    + bytes(t['newrep']) + struct.pack('>H', 4)
    while len(new) % 4: new.append(0)
    nfoff = len(new); new += blob[foff:g127]
    while (g127 - len(new)) % 64: new.append(0)   # the shift is a multiple of 64 bytes
    new[frec_at:frec_at + 8] = struct.pack('>HHHH', fw, fh, nfoff >> 16, nfoff & 0xffff)
    N = g127 - len(new); assert N > 0 and N % 64 == 0
    rest = bytearray(blob[g127:])
    sh = lambda o: o - N if o >= g127 else o
    def fix32(at):   # at: an offset into the bank (old numbering), a u32 holding a bank offset
        q = at - g127; v = struct.unpack('>I', rest[q:q + 4])[0]
        if v >= g127: rest[q:q + 4] = struct.pack('>I', v - N)
    # G129: 16-byte header, 56-byte cells, pixel offset at +12
    assert blob[g127:g127 + 4] == b'G129'
    ng = struct.unpack('>I', blob[g127 + 4:g127 + 8])[0]
    for i in range(ng): fix32(g127 + 16 + 56 * i + 12)
    # G139: header word 7 is the cell table; 84-byte cells, pixel offset at +12
    m, mode, fc, x7, y7, fx, fy, co = struct.unpack('>4s7I', blob[g139:g139 + 32]); assert m == b'G139'
    for i in range(fc): fix32(co + 84 * i + 12)
    fix32(g139 + 28)
    # R135: section offsets (words 4..6)
    for k in (4, 5, 6): fix32(g135 + 4 * k)
    out = prefix + bytes(new) + bytes(rest)
    Path(args.out).write_bytes(out)
    # headers
    def shift_define(text, name):
        return re.sub(r'(#define %s )(\d+)' % name, lambda mm: mm.group(1) + str(sh(int(mm.group(2)))), text)
    h2 = htext
    for name in ('GRAVE127_OFFSET', 'GRAVE139_OFFSET', 'GRAVE135_OFFSET'): h2 = shift_define(h2, name)
    h2 = '/* v216k: tools/tiles4_216.py: %s with the stage tiles 4-bit (%d bytes fewer) */\n' % (Path(args.header).name, N) + h2
    Path(args.out_header).write_text(h2)
    # the cull header: only the 4-bit floor, shared far layer branch is for this bank
    sec = blob.find(b'C165', g127); assert sec > 0
    a = ctext.index('#define GRAVE165_SECTION %d\n' % sec)
    b = ctext.index('#endif', a)
    seg = ctext[a:b]
    seg = shift_define(seg, 'GRAVE165_SECTION')
    seg = re.sub(r'(\{\d+,\d+,-?\d+,-?\d+,\d+,\d+,\d+,)(\d+)\}', lambda mm: mm.group(1) + str(sh(int(mm.group(2)))) + '}', seg)
    c2 = ctext[:a] + seg + ctext[b:]
    c2 = '/* v216k: tools/tiles4_216.py: the 4-bit floor, shared far layer offsets moved down %d bytes (the other branches are not for this bank) */\n' % N + c2
    Path(args.out_cull).write_text(c2)
    rep = dict(saved=N, bank=(len(raw), len(out)), tiles=report)
    if args.report: Path(args.report).write_text(json.dumps(rep, indent=1))
    print('tiles4_216: %d tiles, bank %d -> %d bytes (%d saved)' % (len(recs), len(raw), len(out), N))


if __name__ == '__main__':
    main()
