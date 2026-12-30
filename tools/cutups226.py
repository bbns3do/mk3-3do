#!/usr/bin/env python3
"""v226: LAOF1 (Kung Lao's hat slice) with the cut-in-half pieces of the roster's fighters only.

The Win95 file holds the pieces of all 12 bodies; v216 kept Sub-Zero's and Kung Lao's and pointed every
other victim at Sub-Zero's, so Kano (v225) turned into Sub-Zero. Add a fighter's prefix to KEEP when he
joins (tools/roster225.py), rebuild LAOF1 and copy the new lines to rt/rt_fix.h.

usage: cutups226.py chr_laof1.s OUT.s     (chr_laof1.s: masm2arm --overlay of ASM/LAO/LAOF1.ASM)
"""
import re, sys
KEEP = ('KN', 'SZ', 'KL', 'SH')    # Kano, Sub-Zero, Kung Lao, Sheeva
FALLBACK = 'SZ'                    # what an absent victim's entry points at
PIECE = re.compile(r'([A-Z]{2})CUT(?:UP)?1[A-D]?')
out = []; skip = False; dropped = set()
lines = open(sys.argv[1]).read().split('\n')
for l in lines:
    if l and not l[0].isspace():               # a label: starts or ends a skipped block
        m = PIECE.match(l)
        skip = bool(m) and m[1] not in KEEP
        if skip: dropped.add(m[1])
    elif skip and l.split()[:1] == ['AREA']: skip = False
    if skip: continue
    m = re.match(r'\s+IMPORT\s+([A-Z]{2})CUT_P', l)
    if m and m[1] not in KEEP: continue
    m = re.match(r'\s+DCDU\s+([A-Z]{2})CUT(UP)?1-', l)
    if m and m[1] not in KEEP: l = re.sub(r'[A-Z]{2}CUT(UP)?1-', FALLBACK + 'CUTUP1-', l)
    out.append(l)
open(sys.argv[2], 'w').write('\n'.join(out))
print('kept', KEEP, 'dropped', sorted(dropped))
