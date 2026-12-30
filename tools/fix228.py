"""v228: rt/rt_fix.h, the list of words in the fighters' files that point at a palette in the program.
  fix228.py --merge fix_*.txt   put the lines tools/make_fighter228.py and make_finisher228.py wrote into rt/rt_fix.h
                                (all lines of a file named there replace its old ones)
  text(roster)                  rt_fix.h for one program: only the lines its fighters can need, so the palettes of
                                the others aren't linked (tools/build_windows.py)"""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from who228 import WHO
F = R / 'rt/rt_fix.h'; LINE = re.compile(r'\{ "((?:\\\\|[^"\\])+)", (\d+), (\w+) \}')
HEAD = '/* words in the fighters\' files that point at palettes of the program, patched after loading (tools/fix228.py) */\n'
BIG = dict(BHBLADE_P=None, BHINDIA_P='indian', BHJAX_P='jax', BHKANO_P='kano', BHLAO_P='lao', BHLIA_P='lia', BHLIU_P='liukang', BHRDROB_P='robo1', BHSHGOR_P='sheeva',
           BHSMROB_P='smoke', BHSWAT_P='swat', BHSZERO_P='subzero', BHTSANG_P='shang', BHTUSK_P='tusk', BHYLROB_P='robo2')   # Kabal's inflated heads


def lines(t): return [(m[1].replace('\\\\', '\\'), int(m[2]), m[3]) for m in LINE.finditer(t)]


def render(ls):
    return HEAD + ''.join('extern unsigned short %s[];\n' % p for p in sorted({p for *_, p in ls})) + '#define RT_FIXUPS \\\n' + \
        ''.join('  { "%s", %d, %s },\\\n' % (f.replace('\\', '\\\\'), o, p) for f, o, p in ls) + '\n'


def wanted(f, p, roster):
    d, n = f.split('\\'); n = n[:-4]
    if d == 'FXDATA': return True
    if d == 'MOTARO': return 'motaro' in roster      # v244
    if d == 'SHAOKAHN': return 'shaokahn' in roster  # v245
    who = next((k for k, w in WHO.items() if w.dir == d), None)
    if who is None or who not in roster: return False
    m = re.fullmatch(r'(KANOF1|SGF1|RB3F1|LIAF)([A-Z]{2})', n)
    if m and not any(WHO[r].art == m[2] for r in roster if r in WHO): return False
    m = re.fullmatch(r'([A-Z]{2})CUT_P', p)
    if m: return any(WHO[r].cut == m[1] for r in roster if r in WHO)
    if BIG.get(p): return BIG[p] in roster
    return True


def text(roster):
    r = set(roster) | ({'kano'} if 'noob' in roster else set())      # Noob Saibot draws from Kano's files
    return render([l for l in lines(F.read_text()) if wanted(l[0], l[2], r)])


if __name__ == '__main__':
    new = []
    for a in sys.argv[2:]: new += lines(Path(a).read_text().replace('\\\\\\\\', '\\\\'))
    done = {f for f, *_ in new}; old = [l for l in lines(F.read_text()) if l[0] not in done]
    F.write_text(render(old + new)); print('rt_fix.h: %d lines kept, %d new, %d files' % (len(old), len(new), len({f for f, *_ in old + new})))
