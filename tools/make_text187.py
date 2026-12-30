"""White combat text with the arcade's antialiased edges back (v187).

v164 stored every text asset as a 1-bit mask, which made each lit pixel the
flat face colour, including the dark grey edge pixels that the original used
to soften the slanted letters.  This keeps that 1-bit layout for every asset
except the ones the build's fighters can show; those become coded 2-bit
masks:

  0  transparent
  1  level 1 (a darker grey from the group's own palette)
  2  level 2
  3  the group's face colour

Levels 1 and 2 are the two palette entries that best fit the edge pixels
(weighted RGB distance, with level 3 fixed to the face).  The runtime reads
all three from the live palette, so fades and flashes still apply.  The
shadow pass draws the same 2-bit mask with every level in the shadow colour,
so the shadow keeps its v164 shape.

Groups 0-3 are the v164 groups (1-bit); groups 4-7 are their 2-bit twins.
The 1-bit masks are made by make_text164's own code and must come out
byte-identical to rt/native_text164_data.h.

  python3 tools/make_text187.py [--fighters subzero,lao]

Outputs rt/native_text187_data.h and text187_report.json.
"""
from pathlib import Path
import importlib.util, json, re, sys, itertools

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / 'rt'
spec = importlib.util.spec_from_file_location('mt', ROOT / 'tools' / 'make_text164.py')
mt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mt)

# MK3 fighter order (src/mkgame.h FT_*); names are HUD assets 29 + index,
# "X WINS" announcements are matched by text.
FIGHTERS = {'kano': (0, 'KANO'), 'sonya': (1, 'SONYA'), 'jax': (2, 'JAX'), 'nightwolf': (3, 'NIGHTWOLF'),
            'subzero': (4, 'SUB-ZERO'), 'stryker': (5, 'STRYKER'), 'sindel': (6, 'SINDEL'),
            'sektor': (7, 'SEKTOR'), 'cyrax': (8, 'CYRAX'), 'lao': (9, 'KUNG LAO'), 'kabal': (10, 'KABAL'),
            'sheeva': (11, 'SHEEVA'), 'shangtsung': (12, 'SHANG TSUNG'), 'liukang': (13, 'LIU KANG'),
            'smoke': (14, 'SMOKE'), 'noob': (17, 'NOOB SAIBOT'), 'motaro': (15, 'MOTARO'), 'shaokahn': (16, 'SHAO KAHN')}


def dist2(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b))


def levels(assets, palette, face, shadow):
    """lv1, lv2 (palette indices) and the index -> level map for a group."""
    used = {}
    for a in assets:
        for r in a['rows']:
            for ix in r:
                if ix and ix != shadow:
                    used[ix] = used.get(ix, 0) + 1
    cands = sorted(used, key=lambda i: mt.lum(palette[i]))
    frgb = mt.rgb(palette[face])
    best = None
    for l1, l2 in itertools.combinations(cands, 2):
        reps = (mt.rgb(palette[l1]), mt.rgb(palette[l2]), frgb)
        cost = sum(n * min(dist2(mt.rgb(palette[i]), r) for r in reps) for i, n in used.items())
        if best is None or cost < best[0]:
            best = (cost, l1, l2)
    _, l1, l2 = best
    if mt.lum(palette[l1]) > mt.lum(palette[l2]):
        l1, l2 = l2, l1
    reps = (mt.rgb(palette[l1]), mt.rgb(palette[l2]), frgb)
    level = {i: 1 + min(range(3), key=lambda k: dist2(mt.rgb(palette[i]), reps[k])) for i in used}
    return l1, l2, level


def render2(a, grid, ids, shadow, bg):
    """luminance image of a 2-bit asset drawn the runtime's way"""
    h, w = len(grid), len(grid[0])
    img = [[bg] * w for _ in range(h)]
    pal = a['palette']
    if shadow:
        sL = mt.lum(pal[shadow])
        for y in range(h):
            for x in range(w):
                if grid[y][x] and y + 1 < h and x + 1 < w:
                    img[y + 1][x + 1] = sL
    for y in range(h):
        for x in range(w):
            if grid[y][x]:
                img[y][x] = mt.lum(pal[ids[grid[y][x] - 1]])
    return img


def err2(a, grid, ids, shadow):
    total = 0.0
    for bg in mt.BACKGROUNDS:
        o = mt.render_original(a, bg)
        m = render2(a, grid, ids, shadow, bg)
        total += sum(abs(o[y][x] - m[y][x]) for y in range(len(o)) for x in range(len(o[0])))
    return total / len(mt.BACKGROUNDS)


def pack2(grid, w):
    wpr = max(2, (2 * w + 31) // 32)
    out = []
    for r in grid:
        row = [0] * wpr
        for x, v in enumerate(r):
            if v:
                row[x >> 4] |= v << (30 - 2 * (x & 15))
        out += row
    return wpr, out


def main():
    fighters = 'subzero,lao'
    if '--fighters' in sys.argv:
        fighters = sys.argv[sys.argv.index('--fighters') + 1]
    sel = [FIGHTERS[f.strip().replace('-', '')] for f in fighters.split(',')]
    aa_wins = {name + ' WINS' for _, name in sel}
    aa_names = {29 + ft for ft, _ in sel}

    announce, _, _ = mt.announce_assets()
    digits, _ = mt.combo_digits()
    hud, _, _ = mt.hud_assets()
    names = [a for a in hud if a['group'] == 'name']
    labels = [a for a in hud if a['group'] == 'label']
    groups = [('announce', announce, 1), ('digit', digits, 1), ('name', names, 0), ('label', labels, 1)]

    def absent(gname, a):
        """text of a fighter who is not in the build: never shown"""
        if gname == 'announce':
            return a['name'].endswith(' WINS') and a['name'] not in aa_wins
        if gname == 'name':
            return a['asset'] not in aa_names
        return False

    def is_aa(gname, a):
        if gname == 'announce':
            return not a['name'].endswith(' WINS') or a['name'] in aa_wins
        if gname == 'name':
            return a['asset'] in aa_names
        return True

    entries, words, blank = [], [], None
    report = {'fighters': fighters, 'groups': {}, 'assets': []}
    gtab = [None] * 8
    for gi, (gname, assets, shadow) in enumerate(groups):
        face, threshold, lit, _ = mt.choose(assets, shadow)
        l1, l2, level = levels(assets, assets[0]['palette'], face, shadow)
        on1 = sum(1 << i for i in lit)
        on2 = sum(1 << i for i in level)
        gtab[gi] = (face, shadow, 0, 0, on1, '%s, 1-bit, luminance >= %.4f' % (gname, threshold))
        gtab[gi + 4] = (face, shadow, l1, l2, on2, '%s, 2-bit, levels %d,%d,%d' % (gname, l1, l2, face))
        report['groups'][gname] = dict(face=face, shadow=shadow, threshold=threshold, lit=sorted(lit),
                                       level1=l1, level2=l2, level_of={str(k): v for k, v in sorted(level.items())})
        for a in assets:
            aa = is_aa(gname, a)
            full1 = [[1 if ix in lit else 0 for ix in r] for r in a['rows']]
            e1 = mt.error(a, full1, face, shadow)
            if absent(gname, a):
                if blank is None:
                    blank = len(words)
                    words += [0, 0]
                entries.append(dict(offset=blank, ox=0, oy=0, w=1, h=1, wpr=2, group=gi, name=a['name'] + ' (absent: blank)'))
                report['assets'].append(dict(group=gname, name=a['name'], bpp=0, bytes=0))
                continue
            if aa:
                full = [[level.get(ix, 0) if ix != shadow else 0 for ix in r] for r in a['rows']]
                cx, cy, w, h, grid = mt.crop(full)
                wpr, data = pack2(grid, w)
                e2 = err2(a, full, (l1, l2, face), shadow)
                for y in range(h):          # round trip
                    for x in range(w):
                        assert (data[y * wpr + (x >> 4)] >> (30 - 2 * (x & 15))) & 3 == grid[y][x]
            else:
                cx, cy, w, h, grid = mt.crop(full1)
                wpr, data = mt.pack1(grid, w)
                e2 = None
            entries.append(dict(offset=len(words), ox=a['ox'] + cx, oy=a['oy'] + cy, w=w, h=h, wpr=wpr,
                                group=gi + (4 if aa else 0), name=a['name']))
            words += data
            report['assets'].append(dict(group=gname, name=a['name'], bpp=2 if aa else 1, w=w, h=h,
                                         bytes=len(data) * 4, error_1bit=round(e1, 3),
                                         error_2bit=None if e2 is None else round(e2, 3)))

    # the 1-bit masks must match v164 exactly
    old = (RT / 'native_text164_data.h').read_text()
    _, old_words = mt.carray(old, 'text164_words')
    old_masks = re.findall(r'\{(\d+),(-?\d+),(-?\d+),(\d+),(\d+),(\d+),(\d+)\}, /\* (.*?) \*/', old)
    assert len(old_masks) == len(entries)
    for e, (off, ox, oy, w, h, wpr, g, name) in zip(entries, old_masks):
        if e['name'].endswith('(absent: blank)'):
            continue
        assert name == e['name']
        if e['group'] < 4:
            n = int(h) * int(wpr)
            assert (int(ox), int(oy), int(w), int(h), int(wpr), int(g)) == (e['ox'], e['oy'], e['w'], e['h'], e['wpr'], e['group']), name
            assert old_words[int(off):int(off) + n] == words[e['offset']:e['offset'] + n], name

    n1 = sum(1 for e in entries if e['group'] < 4 and not e['name'].endswith('(absent: blank)'))
    report['bytes'] = dict(words_v164=len(old_words) * 4, words_v187=len(words) * 4,
                           masks_2bit=len(entries) - n1, masks_1bit=n1)

    lines = ['/* Generated by tools/make_text187.py from the exact v163 text assets (fighters %s). */' % fighters,
             '/* Coded masks: groups 0-3 are v164 1-bit face masks, groups 4-7 their 2-bit twins',
             '   (1,2 = palette indices lv[0],lv[1]; 3 = face).  The runtime adds the shadow pass at +1,+1. */',
             '#define TEXT187_AA 1',
             '#define TEXT187_FIGHTERS "%s"' % fighters,
             '#define TEXT164_ANNOUNCE 0', '#define TEXT164_DIGITS %d' % len(announce),
             '#define TEXT164_NAMES %d' % (len(announce) + len(digits)),
             '#define TEXT164_LABELS %d' % (len(announce) + len(digits) + len(names)),
             '#define TEXT164_COUNT %d' % len(entries),
             '#define TEXT187_BPP2(m) ((m)->group>=4)',
             '/* face/shadow/lv are source palette indices; on = source indices drawn lit. */',
             'typedef struct { u8 face,shadow,lv[2]; u32 on_lo,on_hi; } Text164Group;',
             'static const Text164Group text164_groups[8]={']
    for face, shadow, l1, l2, on, note in gtab:
        lines.append(' {%d,%d,{%d,%d},0x%08xu,0x%08xu}, /* %s */' % (face, shadow, l1, l2, on & 0xffffffff, on >> 32, note))
    lines.append('};')
    lines.append('typedef struct { u16 offset; signed char ox,oy; u8 w,h,wpr,group; } Text164Mask;')
    lines.append('static const Text164Mask text164_masks[TEXT164_COUNT]={')
    for e in entries:
        assert e['w'] < 256 and e['h'] < 256 and e['offset'] < 65536 and -128 <= e['ox'] < 128 and -128 <= e['oy'] < 128
        lines.append(' {%d,%d,%d,%d,%d,%d,%d}, /* %s */' % (e['offset'], e['ox'], e['oy'], e['w'], e['h'],
                                                          e['wpr'], e['group'], e['name']))
    lines.append('};')
    lines.append('static const u32 text164_words[%d]={' % len(words))
    for i in range(0, len(words), 8):
        lines.append(' ' + ','.join('0x%08xu' % w for w in words[i:i + 8]) + ',')
    lines.append('};')
    out = Path(sys.argv[sys.argv.index('--out') + 1]) if '--out' in sys.argv else None     # v228: one program's text, somewhere else
    (out or RT / 'native_text187_data.h').write_text('\n'.join(lines) + '\n')
    if not out: (ROOT / 'text187_report.json').write_text(json.dumps(report, indent=1))
    aa = [x for x in report['assets'] if x['bpp'] == 2]
    print('absent fighters\' text blank: %d' % sum(1 for x in report['assets'] if x['bpp'] == 0))
    print('masks: %d 2-bit, %d 1-bit; words %d bytes (v164 %d)' % (len(aa), n1, len(words) * 4, len(old_words) * 4))
    print('mean luminance error of the 2-bit assets: 1-bit %.3f -> 2-bit %.3f' % (
        sum(x['error_1bit'] for x in aa) / len(aa), sum(x['error_2bit'] for x in aa) / len(aa)))
    for g, v in report['groups'].items():
        print('  %-8s levels %d,%d,%d (shadow %d)' % (g, v['level1'], v['level2'], v['face'], v['shadow']))


if __name__ == '__main__':
    main()
