"""v216: the strike data (data/mkstk.s) for a build with only Sub-Zero and Kung Lao.

strike_tables has one entry per character; the other characters' entries point at
Sub-Zero's table instead, and every block no longer reachable from the exported tables
(strike_tables, combo_strike_table) is dropped. The kept blocks are byte-for-byte the same.
This saves about 4 KB of the fight program (the finishers' code needed the room).

usage: trimstk216.py data/mkstk.s OUT.s
"""
import re, sys
src, out = sys.argv[1], sys.argv[2]                              # and argv[3]: the program's fighters, comma separated
lines = open(src).read().split('\n')
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
import roster225   # v225: the build's fighters
KEEP = {roster225.FT[f]: roster225.STRIKES[f] for f in (sys.argv[3].split(',') if len(sys.argv) > 3 else roster225.ROSTER)}
# blocks: label -> (start, end) line ranges; a block runs to the next label
blocks = {}; order = []; cur = None
for i, l in enumerate(lines):
    if l and not l[0].isspace() and not l.startswith(';') and 'EQU' not in l:
        cur = l.split()[0]; blocks[cur] = [i, None]; order.append(cur)
        if len(order) > 1: blocks[order[-2]][1] = i
blocks[order[-1]][1] = len(lines)
# the table: replace entries
s, e = blocks['strike_tables']; k = 0
for i in range(s + 1, e):
    t = lines[i].split()
    if len(t) == 2 and t[0] == 'DCDU':
        if k not in KEEP: lines[i] = '\tDCDU\t%s' % sorted(KEEP.values())[0]
        k += 1
# reachability over label references
def refs(name):
    s, e = blocks[name]
    body = '\n'.join(lines[s + 1:e])
    return {r for r in re.findall(r'\b([A-Za-z_]\w*)\b', body) if r in blocks and r != name}
seen = set(); todo = ['strike_tables', 'combo_strike_table']
# a block with no label of its own between (ALIGN-only) stays with its owner
while todo:
    n = todo.pop()
    if n in seen: continue
    seen.add(n); todo += list(refs(n))
keep = [True] * len(lines)
for n in order:
    if n not in seen and n not in ('strike_tables', 'combo_strike_table'):
        s, e = blocks[n]
        for i in range(s, e): keep[i] = False
# the area header, EXPORTs and END are before the first label or are not inside a dropped block
text = '\n'.join(l for l, kp in zip(lines, keep) if kp)
if '\tEND' not in text: text += '\n\tEND\n'
open(out, 'w').write(text)
print('trimstk216: kept %d of %d blocks' % (len(seen), len(order)))
