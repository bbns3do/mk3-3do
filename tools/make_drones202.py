"""v202: a fighter's select-screen animations (CHARS/<X>/PSELECT/MK<X>P.PSX + .PSI: the stance
and the victory pose) for the select program.

Writes
  <out>.BIN  the animation table (the game's x_panitab1, offsets from its start, big-endian),
             with each image replaced by an 8-byte stub 'MK3C' + (set << 16 | frame);
  <out>.CEL  + <out>.C00..  the frames as a CEL4 bank (4-bit packed rows, 'omit' row ends,
             15 colours per frame chosen from the fighter's palettes as for the fight banks).
The images are the game's 6-bit RLE (type 3, mksony.c unbetterSimpleRLE).
usage: make_drones202.py PSX PSI SET OUTBASE --palettes P1 [P2 ...] [--report R]"""
import argparse, collections, json, re, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_fighters63 import palettes, select_colors
from repack_row110 import encode_row
from repack_stage62 import unpack_rows

EQU = {'ani_jump': 1, 'ani_flip': 2, 'ani_adjustx': 3, 'ani_adjustxy': 4, 'ani_nosleep': 5, 'ani_calla': 6, 'ani_sound': 7, 'ani_ochar_jump': 8, 'ani_flip_v': 9, 'ani_offset_xy': 10, 'ani_sladd': 11, 'ani_slani': 12, 'ani_swpal': 13, 'ani_slani_sleep': 14, 'ani_ochar_sound': 15, 'ani_lastcom': 15, 'sweep_sounds': 1, 'lineup_number_2': 2, 'delete_slave': 3, 'rsnd_big_whoosh': 4, 'player_normpal': 5, 'sans_repell_3': 6, 'sonya_zap_pal': 7, 'rsnd_footstep': 8, 'air_dragon': 9, 'lower_dragon': 10, 'slave_inviso': 11, 'slave_viso': 12, 'new_float_ani': 13, 'shock_init': 14, 'stun_speed_3': 15, 'stun_speed_6': 16, 'shock_check': 17, 'set_a10_to_him': 18, 'set_a10_to_slave': 19, 'stsw_sound': 20, 'st_tumble_sound': 21, 'morph_swpal': 22, 'motaro_leg_stance': 23, 'rsnd_stab': 24, 'rsnd_whoosh': 25, 'rsnd_big_block': 26, 'camp_fire_sound': 27, 'beep_sound': 28, 'robo_laugh_sound': 29, 'sk_ray1': 30, 'sk_ray2': 31, 'sk_ray3': 32}   # the animation scripts' commands and callbacks
ANI_JUMP = 1   # src/mkani.h: the animation script's "jump" command (the source's ani_jump)


def parse(paths):
    """MASM: 'label:' lines, DD / DW / DB lists, ALIGN n. Items in order."""
    items = []
    for path in paths:
        for raw in Path(path).read_text(errors='replace').splitlines():
            t = raw.split(';')[0].strip()
            if not t: continue
            if t.endswith(':'): items.append(('label', t[:-1].strip())); continue
            op, _, rest = t.partition(' ')
            op = op.upper(); args = [a.strip() for a in rest.split(',')] if rest.strip() else []
            if op in ('DD', 'DW', 'DB'): items.append((op, args))
            elif op == 'ALIGN': items.append(('ALIGN', int(args[0] if args else rest, 0)))
            else: raise SystemExit('unexpected line: %r' % raw)
    return items


def num(s):
    s = s.strip()
    if s.lower().endswith('h'): return int(s[:-1], 16)
    return int(s, 0)


def unbetter(b):
    n = (b[0] | (b[1] << 8) | (b[2] << 16)) - 4
    n = n + n // 3 - (b[3] >> 6)
    d = b[4:]; vals = []
    for i in range(0, len(d) - 2, 3):
        c1, c2, c3 = d[i], d[i + 1], d[i + 2]
        vals += [c1 >> 2, (c2 >> 4) | ((c1 << 4) & 0x30), ((c2 << 2) & 0x3c) | (c3 >> 6), c3 & 0x3f]
    vals = vals[:n]; o = []; k = 0
    while k < len(vals):
        i = vals[k]; k += 1
        if i < 32: o += [vals[k]] * (i + 1); k += 1
        else: i -= 32; o += vals[k:k + i + 1]; k += i + 1
    return o


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('psx'); ap.add_argument('psi'); ap.add_argument('set', type=int); ap.add_argument('out', type=Path)
    ap.add_argument('--palettes', nargs='+', required=True); ap.add_argument('--palette-file', type=Path, default=Path('data/mkpalrgb.s'))
    ap.add_argument('--report', type=Path); ap.add_argument('--split', action='store_true', help='v228: the victory pose in chunks 32 and up (loaded when the fighter is picked), colours by perceived difference, palette words 0xFEED0001')
    a = ap.parse_args()
    table = parse([a.psx]); images = parse([a.psi])
    # the images: label -> bytes
    img = {}; cur = None
    for op, v in images:
        if op == 'label': cur = v; img[cur] = bytearray()
        elif op == 'DB': img[cur] += bytes(num(x) & 255 for x in v)
    base = next(v for op, v in table if op == 'label')
    # the table's sub-records give each image's size
    cur = None; seq = []
    for op, v in table:
        if op == 'label': cur = v; continue
        if cur and cur.endswith('_SUB'):
            if op == 'DD' and not (seq and seq[-1][0] == cur): seq.append([cur, v[0].split('-')[0].strip(), None])
            elif op == 'DW' and seq and seq[-1][0] == cur and seq[-1][2] is None: seq[-1][2] = [num(x) for x in v]
    own = {}; cur = None               # v228: a flame's own palette, and its family's
    for op, v in table:
        if op == 'label': cur = v
        elif op == 'DD' and cur and cur.endswith('_SUB') and v[0].strip().endswith('_P'): own[re.sub(r'\d+_SUB$', '', cur)] = v[0].strip().lstrip('_')
    frames = []
    for sub, im, dw in seq:
        w, h = dw[0], dw[1]; b = bytes(img[im])
        assert b[3] & 0x3f == 3, (im, 'not a type 3 image')
        px = unbetter(b); st = (w + 3) & ~3
        px += [0] * max(0, st * h - len(px))
        frames.append(dict(sub=sub, image=im, w=w, h=h, rows=[px[y * st:y * st + w] for y in range(h)]))
    order = {f['image']: i for i, f in enumerate(frames)}
    # lay out the table, then one stub per image
    labels = {}; size = 0
    for op, v in table:
        if op == 'label': labels[v] = size
        elif op == 'ALIGN': size = (size + v - 1) // v * v
        else: size += {'DD': 4, 'DW': 2, 'DB': 1}[op] * len(v)
    size = (size + 3) & ~3
    for f in frames: labels[f['image']] = size; size += 8
    out = bytearray()
    def value(x):
        x = x.strip()
        if '-' in x and x.split('-')[0].strip() in labels: return labels[x.split('-')[0].strip()] - labels[x.split('-', 1)[1].strip()]
        if x == 'ani_jump': return ANI_JUMP
        if x in EQU: return EQU[x]
        if a.split and x.endswith('_P'): return 0xFEED0001 - (1 << 32)
        return num(x)
    for op, v in table:
        if op == 'label': assert labels[v] == len(out); continue
        if op == 'ALIGN': out += bytes((-len(out)) % v); continue
        for x in v: out += struct.pack({'DD': '>i', 'DW': '>h', 'DB': '>b'}[op], value(x))
    out += bytes((-len(out)) % 4)
    for i, f in enumerate(frames):
        assert labels[f['image']] == len(out); out += b'MK3C' + struct.pack('>I', a.set << 16 | i)
    assert labels[base] == 0
    # the frames: 15 colours each, 4-bit rows
    pals = palettes(a.palette_file); pl = [pals[p] for p in a.palettes]
    ident = list(range(64)); records = []; chunks = [bytearray()]; stats = []; vic = [bytearray()]
    st0 = {v for op, v in table if op == 'label'}; late = set()
    if a.split:            # frames the stance doesn't use
        cur = None; stance = set()
        for op, v in table:
            if op == 'label': cur = v
            elif cur and cur.endswith('_stance') and op == 'DD': stance |= {x.split('-')[0].strip() + '_SUB' for x in v}
        late = {i for i, f in enumerate(frames) if f['sub'] not in stance}; assert 0 < len(late) < len(frames), (len(late), len(frames))
    for i, f in enumerate(frames):
        count = collections.Counter(v for row in f['rows'] for v in row if v)
        if a.split:
            from pick228 import pick
            q = own.get(re.sub(r'\d+_SUB$', '', f['sub'])); selected, mapping = pick(count, list(range(256)), [pals[q]] if q else pl)
        else: selected, mapping, distance = select_colors(count, ident, pl)
        slot = {c: k + 1 for k, c in enumerate(selected)}
        rows = [[slot[mapping[v]] if v else 0 for v in row] for row in f['rows']]
        enc = b''.join(encode_row(row, 'omit') for row in rows)
        got, used = unpack_rows(enc, 0, f['w'], f['h'], 4); assert got == rows and used == len(enc)
        if a.split and i in late:
            if len(vic[-1]) + len(enc) > 16384: vic.append(bytearray())
            off = (31 + len(vic)) << 24 | len(vic[-1]); vic[-1] += enc
        else:
            if len(chunks[-1]) + len(enc) > 16384: chunks.append(bytearray())
            off = (len(chunks) - 1) << 24 | len(chunks[-1]); chunks[-1] += enc
        rep = [0] + selected + [0] * (31 - len(selected))
        records.append(struct.pack('>IHH', off, f['w'], f['h']) + bytes(rep))
        changed = sum(count[c] for c in count if mapping[c] != c)
        stats.append(dict(frame=i, image=f['image'], w=f['w'], h=f['h'], colors=len(count), changed_pixels=changed, bytes=len(enc)))
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.with_suffix('.BIN').write_bytes(out)
    a.out.with_suffix('.CEL').write_bytes(b'CEL4' + struct.pack('>III', len(records), len(chunks), a.set) + b''.join(records))
    for i, c in enumerate(chunks): a.out.with_suffix('.C%02d' % i).write_bytes(c)
    if a.split:
        for i, c in enumerate(vic): a.out.with_suffix('.C%02d' % (32 + i)).write_bytes(c)
    r = dict(table_bytes=len(out), frames=len(frames), chunks=[len(c) for c in chunks], victory=[len(c) for c in vic], set=a.set, palettes=a.palettes, frame_stats=stats)
    if a.report: a.report.write_text(json.dumps(r, indent=1))
    print(json.dumps({k: v for k, v in r.items() if k != 'frame_stats'}))


if __name__ == '__main__':
    main()
