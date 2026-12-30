"""v242: each arena's closing music (TUNE_END_*, mkmain.c winner_tunes) in the sound bank of every build that needs it.

The game plays it as a round ends without a finisher. The Balcony and Noob's Dorfen share the Soul Chamber's bank, which
has another arena's; the Temple's was read from the disc through the one slot that "<fighter> wins" takes a moment later.
All are resident here, and what a build never plays goes. After a knock-through the first arena's goes on playing, as in
the game: sound_module_load reads a match's sounds once, and sets sound_background with them."""
import struct
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent / 'audio225_assets'
SOURCE = {438: 'SUBW', 439: 'STRT', 440: 'BANK', 441: 'ROOF', 442: 'BRIG', 443: 'SOUL', 444: 'TEMP', 445: 'GRAVE', 446: 'PIT', 447: 'PORT'}
WANT = {'subway': (438,), 'street': (439,), 'bank': (440,), 'roof': (441,), 'tower': (446,), 'bridge': (442,), 'soul': (443,), 'bell': (441,),
        'temple': (444,), 'graveyard': (445,), 'pit': (446,), 'portal': (447,), 'nowall': (447,), 'kahn': (446,)}

def read(b):
    m, n, base, x = struct.unpack('>4sIII', b[:16]); assert m == b'S167' and base == 16 + 16 * n
    return [list(struct.unpack('>HBBHHII', b[16 + 16 * k:32 + 16 * k])) for k in range(n)], b[base:], x

def tune(i):
    e, d, _ = read((ROOT / ('SND%s.BIN' % SOURCE[i])).read_bytes()); r = next(x for x in e if x[0] == i)
    if r[2] & 1: d = (ROOT / ('EV%s.BIN' % SOURCE[i])).read_bytes()
    return [i, r[1], r[2] & ~1, r[3], r[4], 0, r[6]], d[r[5]:r[5] + r[6]]

def fix(bank, stage):
    want = WANT[stage]; ents, data, x = read(bank)
    if [e[0] for e in ents if 438 <= e[0] <= 447 and not e[2] & 1] == list(want): return bank, want
    keep = [(e, None if e[2] & 1 else data[e[5]:e[5] + e[6]]) for e in ents if not 438 <= e[0] <= 447] + [tune(i) for i in want]
    keep.sort(key=lambda p: p[0][0]); out = bytearray(); at = {}; tab = b''
    old = {id(p[0]): (p[0][5], p[0][6]) for p in keep}
    for e, d in keep:
        if d is not None:
            k = (old[id(e)], bytes(d))          # sounds stored once for several numbers stay so
            if k not in at: out += bytes(-len(out) % 4); at[k] = len(out); out += d
            e[5] = at[k]
        tab += struct.pack('>HBBHHII', *e)
    out += bytes(-len(out) % 4)
    return struct.pack('>4sIII', b'S167', len(keep), 16 + len(tab), x) + tab + bytes(out), want
