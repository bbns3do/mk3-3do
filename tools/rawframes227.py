"""v227: a fighter's original images (ASM/CHARS/<X>/<base>.PSX part records + .PSI pixels): {name_IMG: (w, h, rows of
palette indices)}. The build_assets banks are already folded to 31 colours a frame; these are not."""
import re
from fatcel216 import unbetter
CHARS = '/home/claude/mk3src_raw/source_windows_final_7_29_96/ASM/CHARS/'


def num(s):
    s = s.strip(); return int(s[:-1], 16) if s.lower().endswith('h') else int(s, 0)


def images(folder, base, more=(), chars=CHARS):
    """more: other .PSI files (the back-break pose sits in one of its own)"""
    img = {}; part = {}; cur = None
    for f in (base + '.PSX', base + '.PSI', *more):
        for l in open(chars + folder + '/' + f, errors='replace').read().replace('\r', '').split('\n'):
            l = l.split(';')[0]; m = re.match(r'\s*(\w+):', l)
            if m: cur = m[1]; l = l[m.end():]
            t = l.split(None, 1)
            if len(t) < 2 or cur is None: continue
            op = t[0].upper(); v = [x for x in t[1].split(',') if x.strip()]
            if op == 'DB' and cur.endswith('_IMG'): img.setdefault(cur, bytearray()).extend(num(x) & 255 for x in v)
            elif op in ('DD', 'DW'): part.setdefault(cur, []).append((op, v))
    out = {}
    for p in part.values():
        i = p[0][1][0].split('-')[0].strip()
        if len(p) > 1 and p[0][0] == 'DD' and i.endswith('_IMG') and p[1][0] == 'DW' and i in img:
            w, h = [num(x) for x in p[1][1]][:2]; px = unbetter(bytes(img[i])); st = (w + 3) & ~3
            px += [0] * (st * h - len(px)); out[i] = (w, h, [px[y * st:y * st + w] for y in range(h)])
    return out


def labels(psx):
    """label -> offset in the assembled file"""
    off = 0; lab = {}
    for l in open(psx, errors='replace').read().replace('\r', '').split('\n'):
        l = l.split(';')[0].rstrip(); m = re.match(r'^(\w+):', l)
        if m: lab[m[1]] = off; l = l[m.end():]
        m = re.match(r'\s*(DD|DW|DB|ALIGN)\s+(.*)', l, re.I)
        if not m: continue
        if m[1].upper() == 'ALIGN': off = (off + 3) & ~3; continue
        off += {'DD': 4, 'DW': 2, 'DB': 1}[m[1].upper()] * len([x for x in m[2].split(',') if x.strip()])
    return lab


def frames(folder, base, binfile, more=(), chars=CHARS):
    """frame number (the bank's, from the stubs in the .BIN) -> (name, w, h, rows of palette indices)"""
    import struct
    o = images(folder, base, more, chars); lab = labels(chars + folder + '/' + base + '.PSX'); b = open(binfile, 'rb').read()
    be = lambda x: struct.unpack_from('>I', b, x)[0]; r = {}
    for l, at in lab.items():
        n = l[:-4] + '_IMG' if l.endswith('_SUB') else l + '_IMG'
        if n in o and at + 4 <= len(b) and be(at) + 8 <= len(b) and b[be(at):be(at) + 4] == b'MK3C': r[be(be(at) + 4) & 0xffff] = (n,) + o[n]
    return r
