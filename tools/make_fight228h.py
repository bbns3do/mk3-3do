#!/usr/bin/env python3
"""v228: rt/fight228.h from the reports of tools/make_fighter228.py (run it after rebuilding a bank)"""
import json
from pathlib import Path
R = Path(__file__).resolve().parents[1]; W = Path('/home/claude/work/f228')
def kb(d, s):   # what the bank takes in a fight: the chunks below 32, 16 bytes each for the allocator, records of 24 bytes
    n = 0
    for f in (R / 'combat112_assets' / d).glob(s + '.C*'):
        if f.suffix == '.CEL': n += 16 + 24 * int.from_bytes(f.read_bytes()[4:8], 'big')
        elif int(f.suffix[2:]) < 32: n += f.stat().st_size + 16
    return (n + 1023) // 1024


OLD = {0: ('KANO', 'KANO', 1, 0x03ff0000, 0x03ff0000, 0x300), 11: ('SHEEVA', 'SHEEVA', 0, 0x07fe0000, 0x07fe0000, 0x1800)}   # tools/make_combat225.py
rows = {k: '  {%d,%d,"%s","%s",0x%08xul,0x%08xul,0x%08xul,%d},' % (k, n, d, s, m, l, r, kb(d, s)) for k, (d, s, n, m, l, r) in OLD.items()}
from make_fighter228 import WHO
for w, (d, src, ft, _) in WHO.items():
    r = json.loads((W / ('rep_%s.json' % w)).read_text())
    rows[ft] = '  {%d,%d,"%s","%s",0x%08xul,0x%08xul,0x%08xul,%d},' % (ft, len(list((R / 'combat112_assets' / d).glob('*.C3?'))), d, src.split('/')[1], r['mask'], r['lose'], r['run'], kb(d, src.split('/')[1]))
(R / 'rt/fight228.h').write_text("""/* tools/make_fight228h.py: the fighters' banks but Sub-Zero's and Kung Lao's: number, files of frames no fight draws
   (C32), folder, name, the chunks a finisher draws the winner from, the loser, the chunks of the run (Kabal's second fatality), KB in a fight */
""" + '\n'.join(rows[k] for k in sorted(rows)) + '\n')
print({'SUBZERO': kb('SUBZERO', 'SUBZERO'), 'LAO': kb('LAO', 'LAO')}, '(in rt/rt_fight228.inc by hand)')
