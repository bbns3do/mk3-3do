"""Convert the white combat text to coded 1-bit CELs (v164).

Sources are the exact prebuilt v163 assets, so this needs no disc data:
  rt/native_announce52_data.h  ROUND n / X WINS / FLAWLESS / TIME IS UP / PAUSED / ...
  rt/native_combo48.h          combo digits 0-9 (FONT_7 pixels)
  rt/native_hud45_data.h       fighter names (29..46) and the HITS/DAMAGE labels (47, 48)

Every source pixel is a palette index. The text is a light grey ramp with a
black (index 1) shadow that sits one pixel right and one pixel down of the
lit pixels (98% of announcement shadow pixels match exactly). Each asset becomes
one 1-bit "face" mask. The runtime draws that same mask twice: once at +1,+1
with the live colour of the shadow index, then at 0,0 with the live colour of
the face index. Palette fades and flashes therefore still apply.

Which source indices count as lit is chosen per group by minimising the
luminance error against the original over several background levels.

Outputs:
  rt/native_text164_data.h   1-bit words + mask table
  rt/native_hud164_data.h    native_hud45_data.h without name/label pixels, with the
                             win medal, bar backdrops and clock digits as 4-bit packed CELs
  text164_report.json        sizes, thresholds and per-asset fidelity
"""
from pathlib import Path
import json, re, sys, hashlib

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / 'rt'

# --------------------------------------------------------------- palettes
def pal(path, label):
    text = (ROOT / path).read_text()
    body = text.split('\n' + label + '\n', 1)[1]
    count = int(re.search(r'DCDU\s+(\d+)', body).group(1))
    values = []
    for line in body.splitlines()[1:]:
        if 'DCWU' not in line:
            break
        values += [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', line)]
    return values[:count]

WHITE_P = pal('data/mkpalrgb.s', 'WHITE_p')
SCORE_P = pal('data/mkpalrgb.s', 'SCORE_P')

def lum(psx):
    """PSX 1-5-5-5 BGR -> 0..1 luminance; 0x0000 is transparent (None)."""
    if psx == 0:
        return None
    r, g, b = psx & 31, (psx >> 5) & 31, (psx >> 10) & 31
    return (0.299 * r + 0.587 * g + 0.114 * b) / 31.0

# ------------------------------------------------------------- C parsing
def carray(text, name):
    m = re.search(re.escape(name) + r'\[\w*\]\s*=\s*\{(.*?)\n\};', text, re.S)
    if not m:
        raise SystemExit('array not found: ' + name)
    body = m.group(1)
    return body, [int(x.rstrip('uU'), 0) for x in re.findall(r'0x[0-9a-fA-F]+u?|\b\d+\b', body)]

def to_bytes(words):
    return b''.join(w.to_bytes(4, 'big') for w in words)

def read_bits(data, bit, n):
    v = 0
    for _ in range(n):
        v = (v << 1) | ((data[bit >> 3] >> (7 - (bit & 7))) & 1)
        bit += 1
    return v, bit

def unpack(data, off, w, h, bpp):
    """3DO packed rows as written by make_announce52/make_coded143."""
    rows = []
    for _ in range(h):
        nxt = off + (data[off] + 2) * 4
        bit = (off + 1) * 8
        row = [0] * w
        x = 0
        while x < w:
            kind, bit = read_bits(data, bit, 2)
            if not kind:
                break
            n, bit = read_bits(data, bit, 6)
            n += 1
            if kind == 1:
                for _ in range(n):
                    row[x], bit = read_bits(data, bit, bpp)
                    x += 1
            elif kind == 2:
                x += n
            else:
                v, bit = read_bits(data, bit, bpp)
                for _ in range(n):
                    row[x] = v
                    x += 1
        rows.append(row)
        off = nxt
    return rows, off

# -------------------------------------------------------------- sources
def announce_assets():
    text = (RT / 'native_announce52_data.h').read_text()
    table = text.split('rt52_assets[ANNOUNCE52_ASSETS]={', 1)[1].split('};', 1)[0]
    entries = re.findall(r'\{"([^"]*)",(.*?)\}', table)
    _, words = carray(text, 'announce52_words')
    data = to_bytes(words)
    out = []
    for name, fields in entries:
        f = [int(v.rstrip('uU'), 0) for v in fields.split(',')]
        w, h, dx, dy, advance, refw, refh, offset, nbytes, mask, font, spacing, space = f
        rows, end = unpack(data, offset, w, h, 4)
        assert end == offset + nbytes, name
        out.append(dict(group='announce', name=name, rows=rows, rep=list(range(16)),
                        palette=WHITE_P, ox=dx, oy=dy))
    return out, len(data), table

def font_index():
    text = (RT / 'native_font30.h').read_text()
    rows = [tuple(map(int, r)) for r in
            re.findall(r'\{(\d+),(\d+),(\d+)\}', text.split('font143_rows', 1)[1].split('};', 1)[0])]
    _, pix = carray(text, 'font143_pixels')
    def idx(y, x):
        off, left, right = rows[y]
        at = x >> 1
        if at < left or at >= right:
            return 0
        return (pix[off + at - left] >> (0 if x & 1 else 4)) & 15
    return idx

def combo_digits():
    text = (RT / 'native_combo48.h').read_text()
    table = re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}', text)
    _, words = carray(text, 'combo48_words')
    data = to_bytes(words)
    idx = font_index()
    out = []
    for n, entry in enumerate(table):
        off, u, v, w, h, rb = map(int, entry)
        rows = [[(data[off + y * rb + x // 2] >> (0 if x & 1 else 4)) & 15 for x in range(w)] for y in range(h)]
        assert all(rows[y][x] == idx(v - 170 + y, u + x) for y in range(h) for x in range(w))
        out.append(dict(group='digit', name=str(n), rows=rows, rep=list(range(16)),
                        palette=WHITE_P, ox=0, oy=0, u=u, v=v))
    return out, len(data)

def hud_assets():
    text = (RT / 'native_hud45_data.h').read_text()
    body = text.split('hud45_assets[HUD45_ASSETS]={', 1)[1].split('};', 1)[0]
    plain = re.sub(r'#ifdef RT151_TINY_BARS\n.*?\n#else\n(.*?)\n#endif', r'\1', body, flags=re.S)
    table = re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),\{([\d,]+)\}\}', plain)
    _, words = carray(text, 'hud45_words')
    data = to_bytes(words)
    out = []
    for i, entry in enumerate(table):
        off, w, h, rb, u, v, bpp = map(int, entry[:7])
        rep = list(map(int, entry[7].split(',')))
        if 29 <= i <= 49:
            rows, end = unpack(data, off, w, h, bpp)
            out.append(dict(group='name' if i < 47 else 'label', name='hud%d' % i, asset=i,
                            rows=[[rep[s] for s in r] for r in rows], rep=rep, palette=SCORE_P,
                            ox=0, oy=0, src_offset=off, src_end=end))
    return out, text, table

# ------------------------------------------------------------ conversion
def lit_set(palette, threshold, shadow):
    out = set()
    for i, c in enumerate(palette[:64]):
        L = lum(c)
        if L is None or i == shadow:
            continue
        if L >= threshold:
            out.add(i)
    return out

def render_original(a, bg):
    img = []
    for r in a['rows']:
        line = []
        for ix in r:
            L = lum(a['palette'][ix]) if ix else None
            line.append(bg if L is None else L)
        img.append(line)
    return img

def render_mono(a, mask, face, shadow, bg):
    h, w = len(a['rows']), len(a['rows'][0])
    img = [[bg] * w for _ in range(h)]
    fL = lum(a['palette'][face])
    if shadow:
        sL = lum(a['palette'][shadow])
        for y in range(h):
            for x in range(w):
                if mask[y][x] and y + 1 < h and x + 1 < w:
                    img[y + 1][x + 1] = sL
    for y in range(h):
        for x in range(w):
            if mask[y][x]:
                img[y][x] = fL
    return img

BACKGROUNDS = (0.08, 0.25, 0.45)

def error(a, mask, face, shadow):
    total = 0.0
    for bg in BACKGROUNDS:
        o = render_original(a, bg)
        m = render_mono(a, mask, face, shadow, bg)
        total += sum(abs(o[y][x] - m[y][x]) for y in range(len(o)) for x in range(len(o[0])))
    return total / len(BACKGROUNDS)

def choose(group_assets, shadow):
    palette = group_assets[0]['palette']
    used = {}
    for a in group_assets:
        for r in a['rows']:
            for ix in r:
                if ix and ix != shadow:
                    used[ix] = used.get(ix, 0) + 1
    face = max(used, key=lambda i: (used[i], lum(palette[i])))
    candidates = sorted({round(lum(palette[i]), 4) for i in used})
    best = None
    for t in candidates:
        lit = lit_set(palette, t, shadow)
        e = sum(error(a, [[1 if ix in lit else 0 for ix in r] for r in a['rows']], face, shadow)
                for a in group_assets)
        if best is None or e < best[0]:
            best = (e, t, lit)
    # reference error of a "do nothing" (transparent) result, for context
    return face, best[1], best[2], best[0]

def crop(mask):
    ys = [y for y, r in enumerate(mask) if any(r)]
    xs = [x for r in mask for x, v in enumerate(r) if v]
    if not ys:
        return 0, 0, 1, 1, [[0]]
    x0, x1, y0, y1 = min(xs), max(xs) + 1, min(ys), max(ys) + 1
    return x0, y0, x1 - x0, y1 - y0, [r[x0:x1] for r in mask[y0:y1]]

def pack1(mask, w):
    wpr = max(2, (w + 31) // 32)
    out = []
    for r in mask:
        row = [0] * wpr
        for x, v in enumerate(r):
            if v:
                row[x >> 5] |= 1 << (31 - (x & 31))
        out += row
    return wpr, out

def shadow_fit(a, mask, shadow):
    if not shadow:
        return None
    h, w = len(mask), len(mask[0])
    want = {(x, y) for y, r in enumerate(a['rows']) for x, v in enumerate(r) if v == shadow}
    got = {(x + 1, y + 1) for y in range(h) for x in range(w) if mask[y][x]}
    got -= {(x, y) for y in range(h) for x in range(w) if mask[y][x]}
    got = {(x, y) for x, y in got if x < w and y < h}
    union = want | got
    return round(len(want & got) / len(union), 4) if union else 1.0


# ------------------------------------------------ v164: 4-bit HUD art
# The win medal (1), both bar backdrops (2, 3) and the clock digits (17..26)
# become coded 4-bit packed CELs. Each keeps at most 15 of its palette
# indices; a dropped index is drawn with the kept index nearest in colour,
# chosen by merging the cheapest pair (pixel count x RGB distance) first.
# The P2 backdrop is byte-identical to P1 (drawn mirrored), so it shares P1's data.
HUD4_ASSETS = [1, 2] + list(range(17, 27))
HUD4_ALIAS = {3: 2}

def pack_row(line, bpp):
    """One 3DO packed row (same packet format as make_announce52/make_coded143)."""
    bits = []
    def put(v, n):
        for i in range(n - 1, -1, -1):
            bits.append((v >> i) & 1)
    x = 0
    while x < len(line):
        k = 1
        if line[x] == 0:
            while x + k < len(line) and k < 64 and line[x + k] == 0:
                k += 1
            if x + k == len(line):
                break
            put(2, 2); put(k - 1, 6)
        else:
            r = 1
            while x + r < len(line) and r < 64 and line[x + r] == line[x]:
                r += 1
            if r >= 3:
                k = r; put(3, 2); put(k - 1, 6); put(line[x], bpp)
            else:
                while (x + k < len(line) and k < 64 and line[x + k] != 0 and
                       not (x + k + 2 < len(line) and line[x + k] == line[x + k + 1] == line[x + k + 2])):
                    k += 1
                put(1, 2); put(k - 1, 6)
                for v in line[x:x + k]:
                    put(v, bpp)
        x += k
    put(0, 8)
    while len(bits) % 8:
        bits.append(0)
    body = bytes(int(''.join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))
    words = max(2, (len(body) + 4) // 4)
    assert words - 2 < 256
    return bytes([words - 2]) + body + bytes(words * 4 - len(body) - 1)

def rgb(psx):
    return (psx & 31, (psx >> 5) & 31, (psx >> 10) & 31)

def quantize(counts, palette, keep=15):
    """counts: {palette index: pixels}. Returns {index: kept index}."""
    groups = {i: [i] for i in counts}
    weight = dict(counts)
    while len(groups) > keep:
        best = None
        for a in groups:
            for b in groups:
                if a >= b:
                    continue
                d = sum((p - q) ** 2 for p, q in zip(rgb(palette[a]), rgb(palette[b])))
                if ((palette[a] ^ palette[b]) & 0x8000) or ((palette[a] & 0x7fff) == 0) != ((palette[b] & 0x7fff) == 0):
                    continue    # never merge across STP, or a 0x0000 entry (transparent, black when faded) with a colour
                cost = d * min(weight[a], weight[b])
                if best is None or cost < best[0]:
                    best = (cost, a, b)
        _, a, b = best
        win, lose = (a, b) if weight[a] >= weight[b] else (b, a)
        groups[win] += groups.pop(lose)
        weight[win] += weight.pop(lose)
    return {i: k for k, members in groups.items() for i in members}

def requantize_hud(out, report):
    body_full = out.split('hud45_assets[HUD45_ASSETS]={', 1)[1].split('};', 1)[0]
    entries = re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),\{([\d,]+)\}\}', body_full)
    # entries appear in file order: 27 and 28 have a tiny and a full line each
    words_body, _ = carray(out, 'hud45_words')
    plain_part, sep, tail = words_body.partition('#ifdef RT151_TINY_BARS')
    plain = to_bytes([int(x.rstrip('uU'), 0) for x in re.findall(r'0x[0-9a-fA-F]+u?', plain_part)])
    plain_table = re.sub(r'#ifdef RT151_TINY_BARS\n.*?\n#else\n(.*?)\n#endif', r'\1', body_full, flags=re.S)
    table = re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),\{([\d,]+)\}\}', plain_table)
    assert len(table) == 50
    # byte ranges of every asset stored in the plain block
    spans = {}
    for i, e in enumerate(table):
        off, w, h, rb, u, v, bpp = map(int, e[:7])
        if w == 0 or (29 <= i <= 49):
            continue
        _, end = unpack(plain, off, w, h, bpp)
        spans.setdefault(off, end)
    order = sorted(spans)
    assert order[0] == 0 and all(spans[a] == b for a, b in zip(order, order[1:])) and spans[order[-1]] == len(plain)
    owner = {int(table[i][0]): i for i in range(50) if not (29 <= i <= 49) and int(table[i][1])}
    new_bytes, new_rep, qmaps, stats = {}, {}, {}, []
    for i in HUD4_ASSETS:
        off, w, h, rb, u, v, bpp = map(int, table[i][:7])
        rep = list(map(int, table[i][7].split(',')))
        rows, _ = unpack(plain, off, w, h, bpp)
        idx = [[rep[s] for s in r] for r in rows]
        counts = {}
        for r in idx:
            for ix in r:
                if ix:
                    counts[ix] = counts.get(ix, 0) + 1
        q = quantize(counts, SCORE_P)
        kept = sorted(set(q.values()))
        slot = {k: n + 1 for n, k in enumerate(kept)}
        data = b''.join(pack_row([slot[q[ix]] if ix else 0 for ix in r], 4) for r in idx)
        # round trip
        back, end = unpack(data, 0, w, h, 4)
        assert end == len(data) and back == [[slot[q[ix]] if ix else 0 for ix in r] for r in idx]
        new_bytes[off] = data
        new_rep[i] = [0] + kept + [0] * (31 - len(kept))
        qmaps[i] = q
        merged = sum(n for ix, n in counts.items() if q[ix] != ix)
        worst = max([sum((p - q2) ** 2 for p, q2 in zip(rgb(SCORE_P[ix]), rgb(SCORE_P[q[ix]]))) ** 0.5
                     for ix in counts] or [0])
        stats.append(dict(asset=i, colours_before=len(counts), colours_after=len(kept), pixels_remapped=merged,
                          worst_rgb_step=round(worst, 2), bytes_before=spans[off] - off, bytes_after=len(data)))
    # rebuild the plain block; the aliased P2 backdrop keeps no bytes of its own
    alias_offsets = {int(table[a][0]) for a in HUD4_ALIAS}
    new_plain, remap = b'', {}
    for off in order:
        if off in alias_offsets:
            continue
        remap[off] = len(new_plain)
        new_plain += new_bytes.get(off, plain[off:spans[off]])
    for a, b in HUD4_ALIAS.items():
        remap[int(table[a][0])] = remap[int(table[b][0])]
    tiny_old = len(plain)
    remap_tail = len(new_plain)
    # rewrite the table line by line, in file order
    lines = body_full.split('\n')
    asset_no, in_tiny, out_lines = 0, None, []
    for line in lines:
        m = re.match(r'^(\s*)\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),\{([\d,]+)\}\},?$', line)
        if line.startswith('#ifdef RT151_TINY_BARS'):
            in_tiny = 'tiny'; out_lines.append(line); continue
        if line.startswith('#else'):
            in_tiny = 'full'; out_lines.append(line); continue
        if line.startswith('#endif'):
            in_tiny = None; asset_no += 1; out_lines.append(line); continue
        if not m:
            out_lines.append(line); continue
        ind, off, w, h, rb, u, v, bpp, rep = m.groups()
        off, w = int(off), int(w)
        i = asset_no
        if in_tiny == 'tiny':
            newoff = off - tiny_old + remap_tail
        elif 29 <= i <= 49 or w == 0:
            newoff = off
        else:
            newoff = remap[off]
        if i in new_rep or i in HUD4_ALIAS:
            src = HUD4_ALIAS.get(i, i)
            bpp = '4'; rep = ','.join(map(str, new_rep[src]))
            rb = str(((w + 7) // 8) * 4 if False else rb)
        out_lines.append('%s{%d,%s,%s,%s,%s,%s,%s,{%s}},' % (ind, newoff, w, h, rb, u, v, bpp, rep))
        if in_tiny is None:
            asset_no += 1
    new_table = '\n'.join(out_lines)
    out = out.replace(body_full, new_table, 1)
    new_plain_words = [int.from_bytes(new_plain[i:i + 4], 'big') for i in range(0, len(new_plain), 4)]
    wtext = '\n'.join(' ' + ','.join('0x%08xu' % w for w in new_plain_words[i:i + 8]) + ','
                       for i in range(0, len(new_plain_words), 8))
    out = out.replace(words_body, '\n' + wtext + '\n' + sep + tail, 1)
    # full-size bar sources used by the bar oracle, and check-only quantization maps
    full27, full28 = remap[4648], remap[4704]
    qlines = ['#define HUD164_BAR27_FULL %d' % full27, '#define HUD164_BAR28_FULL %d' % full28,
              '#define HUD164_FOUR_BIT 1',
              '#if defined(RT45_CHECK_HUD) || defined(RT131_ORACLE)',
              '/* source palette index -> drawn palette index for the 4-bit HUD art (checks only) */',
              'static const u8 hud164_qmap[HUD45_ASSETS][64]={']
    for i in range(50):
        src = HUD4_ALIAS.get(i, i)
        if src in qmaps:
            m = [qmaps[src].get(ix, ix) for ix in range(64)]
            qlines.append(' {%s}, /* %d */' % (','.join(map(str, m)), i))
        else:
            qlines.append(' {%s},' % ','.join(map(str, range(64))))
    qlines += ['};', '#define HUD164_Q(asset,ix) ((ix)<64?hud164_qmap[asset][ix]:(ix))', '#endif']
    out = out.rstrip('\n') + '\n' + '\n'.join(qlines) + '\n'
    report['hud4'] = stats
    report['bytes']['hud4_saved'] = len(plain) - len(new_plain)
    return out

def main():
    announce, announce_bytes, _ = announce_assets()
    digits, digit_bytes = combo_digits()
    hud, hud_text, hud_table = hud_assets()
    names = [a for a in hud if a['group'] == 'name']
    labels = [a for a in hud if a['group'] == 'label']
    groups = [('announce', announce, 1), ('digit', digits, 1), ('name', names, 0), ('label', labels, 1)]

    entries, words, report = [], [], {'groups': {}, 'assets': []}
    for gname, assets, shadow in groups:
        face, threshold, lit, err = choose(assets, shadow)
        report['groups'][gname] = dict(face_index=face, shadow_index=shadow, threshold=threshold,
                                        lit_indices=sorted(lit), mean_error=round(err / len(assets), 3))
        for a in assets:
            full = [[1 if ix in lit else 0 for ix in r] for r in a['rows']]
            cx, cy, w, h, mask = crop(full)
            wpr, data = pack1(mask, w)
            onmask = 0
            for i in lit:
                onmask |= 1 << i
            entries.append(dict(offset=len(words), ox=a['ox'] + cx, oy=a['oy'] + cy, w=w, h=h, wpr=wpr,
                                face=face, shadow=shadow, on=onmask, name=a['name'], group=gname))
            words += data
            report['assets'].append(dict(group=gname, name=a['name'], w=w, h=h, bytes=len(data) * 4,
                                         error=round(error(a, full, face, shadow), 3),
                                         shadow_fit=shadow_fit(a, full, shadow)))
            # round-trip
            for y in range(h):
                for x in range(w):
                    bit = (data[y * wpr + (x >> 5)] >> (31 - (x & 31))) & 1
                    assert bit == mask[y][x]

    hud_old = sum(a['src_end'] - a['src_offset'] for a in hud)
    report['bytes'] = dict(
        mono_words=len(words) * 4, mono_table=len(entries) * 8 + 4 * 12,
        replaced_announce=announce_bytes, replaced_digits=digit_bytes, replaced_hud=hud_old)
    report['bytes']['saved'] = announce_bytes + digit_bytes + hud_old - len(words) * 4 - len(entries) * 8 - 4 * 12

    # ---------------------------------------------------- native_text164_data.h
    group_ids = {'announce': 0, 'digit': 1, 'name': 2, 'label': 3}
    lines = ['/* Generated by tools/make_text164.py from the exact v163 text assets. */',
             '/* Coded 1-bit face masks; the runtime adds the shadow pass at +1,+1. */',
             '#define TEXT164_ANNOUNCE 0', '#define TEXT164_DIGITS %d' % len(announce),
             '#define TEXT164_NAMES %d' % (len(announce) + len(digits)),
             '#define TEXT164_LABELS %d' % (len(announce) + len(digits) + len(names)),
             '#define TEXT164_COUNT %d' % len(entries),
             '/* face/shadow are source palette indices; on = source indices drawn lit. */',
             'typedef struct { u8 face,shadow,pad[2]; u32 on_lo,on_hi; } Text164Group;',
             'static const Text164Group text164_groups[4]={']
    for gname, _, shadow in groups:
        g = report['groups'][gname]
        on = 0
        for i in g['lit_indices']:
            on |= 1 << i
        lines.append(' {%d,%d,{0,0},0x%08xu,0x%08xu}, /* %s, luminance >= %.4f */' % (
            g['face_index'], shadow, on & 0xffffffff, on >> 32, gname, g['threshold']))
    lines.append('};')
    lines.append('typedef struct { u16 offset; signed char ox,oy; u8 w,h,wpr,group; } Text164Mask;')
    lines.append('static const Text164Mask text164_masks[TEXT164_COUNT]={')
    for e in entries:
        assert e['w'] < 256 and e['h'] < 256 and e['offset'] < 65536 and -128 <= e['ox'] < 128 and -128 <= e['oy'] < 128
        lines.append(' {%d,%d,%d,%d,%d,%d,%d}, /* %s */' % (
            e['offset'], e['ox'], e['oy'], e['w'], e['h'], e['wpr'], group_ids[e['group']], e['name']))
    lines.append('};')
    lines.append('static const u32 text164_words[%d]={' % len(words))
    for i in range(0, len(words), 8):
        lines.append(' ' + ','.join('0x%08xu' % w for w in words[i:i + 8]) + ',')
    lines.append('};')
    (RT / 'native_text164_data.h').write_text('\n'.join(lines) + '\n')

    # ----------------------------------------------- native_hud164_data.h
    # Remove name and label pixels (assets 29..48) from hud45_words.
    first = min(a['src_offset'] for a in hud)
    last = max(a['src_end'] for a in hud)
    assert all(int(e[0]) < first or int(e[0]) >= last or 29 <= i <= 49 for i, e in enumerate(hud_table))
    delta = last - first
    assert delta % 4 == 0
    body_text, old_words = carray(hud_text, 'hud45_words')
    start_word, end_word = first // 4, last // 4
    # rewrite words: keep #ifdef layout by rewriting only the leading plain block
    plain_part, sep, tail = body_text.partition('#ifdef RT151_TINY_BARS')
    plain_words = [int(x.rstrip('uU'), 0) for x in re.findall(r'0x[0-9a-fA-F]+u?', plain_part)]
    kept = plain_words[:start_word] + plain_words[end_word:]
    new_body = '\n'.join(' ' + ','.join('0x%08xu' % w for w in kept[i:i + 8]) + ','
                         for i in range(0, len(kept), 8))
    new_body = '\n' + new_body + '\n' + sep + tail
    out = hud_text.replace(body_text, new_body, 1)

    def fix_offset(m):
        off = int(m.group(1))
        if first <= off < last:
            return '{0,'
        return '{%d,' % (off - delta if off >= last else off)
    table_text = out.split('hud45_assets[HUD45_ASSETS]={', 1)[1].split('};', 1)[0]
    new_table = re.sub(r'\{(\d+),(?=\d+,\d+,\d+,\d+,\d+,\d+,\{)', fix_offset, table_text)
    out = out.replace(table_text, new_table, 1)
    out = out.replace('/* Generated by make_coded143.py; exact source indices. */',
                      '/* Generated by make_text164.py from native_hud45_data.h: name/label pixels are 1-bit in native_text164_data.h. */', 1)
    report['bytes']['hud_words_removed'] = delta
    out = requantize_hud(out, report)
    (RT / 'native_hud164_data.h').write_text(out)

    # ------------------------------------------- native_announce164_data.h
    atext = (RT / 'native_announce52_data.h').read_text()
    head = atext.split('static const u32 announce52_words[]={', 1)[0]
    head = head.replace('/* Generated by make_announce52.py; exact source indices, packed 4-bit rows. */',
                        '/* Generated by make_text164.py: the v163 announcement layout table without its 4-bit pixels.\n'
                        '   offset/bytes/mask still describe the v163 data and are used only by RT52_CHECK. */', 1)
    (RT / 'native_announce164_data.h').write_text(head)

    report['sha256'] = {
        'native_text164_data.h': hashlib.sha256((RT / 'native_text164_data.h').read_bytes()).hexdigest(),
        'native_hud164_data.h': hashlib.sha256((RT / 'native_hud164_data.h').read_bytes()).hexdigest(),
        'native_announce164_data.h': hashlib.sha256((RT / 'native_announce164_data.h').read_bytes()).hexdigest()}
    (ROOT / 'text164_report.json').write_text(json.dumps(report, indent=1))
    print(json.dumps({'groups': report['groups'], 'bytes': report['bytes']}, indent=1))

if __name__ == '__main__':
    main()
