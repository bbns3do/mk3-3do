#!/usr/bin/env python3
"""v226: stops the build if a fighter on the roster lacks his own art as a finisher's victim or winner.

Why: files and tables cut down to the fighters of their day keep working when a fighter joins, with somebody
else's art. Kung Lao's hat slice (v216: Sub-Zero's and Kung Lao's pieces, every other victim -> Sub-Zero's)
turned Kano into Sub-Zero. No frame is missing, so the missing-frame counters don't see it.

Adding a fighter to tools/roster225.py ROSTER makes this list what he still needs. A finisher file that isn't in
REVIEWED stops the build too: look at how it picks the victim's art, then add it. Afterwards, look at every
finisher with the new fighter as the victim, not only as the winner.

usage: check_roster226.py     (also called by tools/build_windows.py)
"""
import re, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
from roster225 import ROSTER, FT

# prefix: the art's two letters; dir and name: his finisher files; scared: his palette in ochar_scared_pals
import who228
WHO = {k: (w.art, w.dir, w.base, w.scar) for k, w in who228.WHO.items()}
CUT = {k: w.cut for k, w in who228.WHO.items()}     # the letters of their pieces in the hat slice
# fighters the game never finishes, nor lets finish (mkmain.c is_finish_him_allowed): nothing to check
NONE = ('noob', 'motaro', 'shaokahn')
# how each finisher file picks the victim's art
REVIEWED = {
    'LAO/LAOF1': 'cutups',             # ochar_cutups: the pieces of each victim (all of them again since v228)
    # one file per victim: the flesh, the skeleton and the skin (Sheeva), the skin (Kano, Smoke's bombs), the face (Sindel)
    'SHEEVA/SGF1': 'per opponent', 'KANO/KANOF1': 'per opponent', 'ROBO3/RB3F1': 'per opponent', 'LIA/LIAF': 'per opponent',
    # the winner's own frames, generic parts, or the Win95 file's images of all 13 bodies (*NAIL, *BZZ, *CUTUP, *FLOAT, BH*)
}


def c_table(text, name, defined):
    """the entries of the first C table `name`, taking the #ifdef sides of `defined`"""
    m = re.search(r'\*?%s\[\]\s*=\s*\{(.*?)\};' % name, text, re.S); on = [True]; out = []
    for l in m[1].split('\n'):
        s = l.strip()
        if s.startswith('#ifdef'): on.append(s.split()[1] in defined)
        elif s.startswith('#ifndef'): on.append(s.split()[1] not in defined)
        elif s.startswith('#else'): on[-1] = not on[-1]
        elif s.startswith('#endif'): on.pop()
        elif all(on): out += re.findall(r'\w+', re.sub(r'/\*.*?\*/|//.*', '', s))
    return out


def cutup_table(b):
    """ochar_cutups in LAOF1.BIN: the file's one run of 15 offsets that fall on 5-word piece lists"""
    w = struct.unpack('>%dI' % (len(b) // 4), b); hits = []
    for i in range(len(w) - 15):
        t = w[i:i + 15]
        if all(v and v % 4 == 0 and v + 20 <= len(b) and w[v // 4 + 4] == 0 and all(0 < x < len(b) for x in w[v // 4:v // 4 + 4])
               and len(set(w[v // 4:v // 4 + 4])) == 4 for v in t): hits.append(t)
    return hits


def problems(roster=ROSTER, root=ROOT):
    bad = []; A = root / 'finish216_assets'
    known = [w for w in roster if w in WHO]
    main = (root / 'src/mkmain.c').read_text(errors='replace'); main = main[main.index('WORD is_finish_him_allowed(void)'):]
    for w in roster:
        if w in NONE:
            if main[:main.index('\n}')].count('case FT_%s:' % dict(shaokahn='SK').get(w, w.upper())) != 2: bad.append('%s: Finish Him is allowed with him, and he has no finisher art' % w)
        elif w not in WHO: bad.append('%s: not in tools/check_roster226.py WHO (his art prefix, finisher files, scared palette)' % w)
    # his own files
    for w in known:
        p, d, n, _ = WHO[w]
        for k in ('BSA' if w == 'lia' else 'FBSA'):
            if not (A / d / (n + k + '.BIN')).exists(): bad.append('%s: no %s/%s%s.BIN' % (w, d, n, k))
    # every shipped file has been looked at
    for f in sorted(A.glob('*/*.BIN')):
        k = '%s/%s' % (f.parent.name, f.stem)
        if f.parent.name != 'FXDATA' and not any(k.startswith(w.dir + '/') for w in who228.WHO.values()): bad.append('%s.BIN: whose is it?' % k)
    # the hat slice
    fix = (root / 'rt/rt_fix.h').read_text(errors='replace')
    hits = cutup_table((A / 'LAO/LAOF1.BIN').read_bytes())
    if 'lao' in roster:
        if len(hits) != 1: bad.append('LAO/LAOF1.BIN: %d candidates for ochar_cutups' % len(hits))
        else:
            t = [hits[0][FT[w]] for w in known if CUT[w] != 'RB']
            for w in known:
                if t.count(hits[0][FT[w]]) > 1: bad.append('%s: cut up by the hat slice, he shows another fighter\'s pieces (tools/cutups226.py KEEP)' % w)
        for w in known:
            if w == 'smoke': continue             # (Sektor's pieces; cutup_correct_pal gives them his palette)
            if len(re.findall(r'LAOF1\.BIN",\s*\d+,\s*%sCUT_P' % CUT.get(w, WHO[w][0]), fix)) != 4: bad.append('%s: rt/rt_fix.h lacks his four %sCUT_P lines for LAOF1.BIN' % (w, CUT.get(w, WHO[w][0])))
    # files with one version per opponent
    for f, how in REVIEWED.items():
        if how == 'per opponent' and any(f.split('/')[0] == WHO[w][1] for w in known):
            for w in known:
                for e in ('BIN', 'CEL'):
                    if not (A / (f + WHO[w][0] + '.' + e)).exists(): bad.append('%s: no %s%s.%s (him as that finisher\'s victim)' % (w, f, WHO[w][0], e))
    # C tables cut down to the roster
    src = (root / 'src/mkfatal.c').read_text(errors='replace')
    pal = c_table(src, 'ochar_scared_pals', ('RT216_FINISH', 'RT225_ROSTER')) + ['']
    for w in known:
        if pal[FT[w]] != WHO[w][3]: bad.append('%s: scared with %s, not %s (src/mkfatal.c ochar_scared_pals)' % (w, pal[FT[w]], WHO[w][3]))
    body = src[src.index('void cutup_correct_pal(void)'):]; body = body[:body.index('\n}')]
    off = ' '.join(x for x in re.findall(r'#ifndef RT216_FINISH(.*?)#endif', body, re.S))
    for w, c in (('jax', 'FT_JAX'), ('smoke', 'FT_SMOKE'), ('robo2', 'FT_ROBO2')):
        if w in roster and c in off: bad.append('%s: his palette case is compiled out (src/mkfatal.c cutup_correct_pal)' % w)
    # the other lists of fighters
    h = (root / 'launch/roster225.h').read_text(); ch = {int(x) for x in re.findall(r'\{\s*(\d+)\s*,\s*"OPPONENT', h)}
    want = {FT[w] for w in roster if w not in NONE}     # (Noob is not picked: he comes with his arena)
    if not want <= ch: bad.append('launch/roster225.h lists fighters %s, the roster has %s' % (sorted(ch), sorted(want)))
    return bad


if __name__ == '__main__':
    r = tuple(sys.argv[1].split(',')) if len(sys.argv) > 1 else ROSTER
    b = problems(r); print('\n'.join(b) if b else 'roster %s: every finisher has their own art' % ', '.join(r)); sys.exit(bool(b))
