"""v225: a fighter's combat bank (combat112_assets/<X>) from its converted frames (row110_assets/omit/<X>).

Lossless: every frame is re-packed (repack_stage153.optimal) and checked. The frames are put in chunks by
use, so a finisher can free the fight-only ones whole (rt_gpu.c rt216_keep):
  0..K-1   frames only fights draw
  K..      frames a finisher or the end of a match also draws (KEEP: the victory pose, the loser's reactions)
  32       frames no fight between the ported fighters draws (DEFER)
usage: make_combat225.py KANO MKKANO.PSX KANO.BIN --defer a_scared,a_back_broke"""
import argparse, runpy, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
from repack_stage62 import unpack_rows
from repack_stage153 import optimal
KEEP = 'stance walkf turn duck uppercut hit_lo hit_hi stumble dizzy knockdown getup sweep_fall legged zoomed shook victory thudd'.split()
CAP = 15600


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('name'); ap.add_argument('psx'); ap.add_argument('bin', type=Path); ap.add_argument('--defer', default='a_scared')
    ap.add_argument('--src', type=Path, default=Path('row110_assets/omit'))
    a = ap.parse_args(); src = R / a.src / a.name / (a.name + '.CEL')
    sys.argv = ['frames225.py', a.psx, str(a.bin), str(src)]
    g = runpy.run_path(str(R / 'tools/frames225.py'), run_name='x')
    h = src.read_bytes(); n, nc, ident = struct.unpack_from('>3I', h, 4)
    old = [src.with_suffix('.C%02d' % i).read_bytes() for i in range(nc)]
    kept = set(); deferred = set()
    for an, fr in g['A'].items():
        if an[2:] in KEEP or an.startswith(('a_fb_', 'a_afb_')): kept |= set(fr)
    for an in a.defer.split(','): deferred |= {f for f in g['A'][an] if g['use'][f] <= set(a.defer.split(','))}
    assert not kept & deferred
    groups = [[f for f in range(n) if f not in kept and f not in deferred], [f for f in range(n) if f in kept], sorted(deferred)]
    new = bytearray(h); chunks = {}; bounds = []; ci = 0; px = 0
    for gi, fs in enumerate(groups):
        if gi == 2: ci = 32
        elif gi: ci += 1
        bounds.append(ci); seen = {}; chunks[ci] = bytearray()
        for f in fs:
            at = 16 + 40 * f; loc, w, H = struct.unpack_from('>IHH', h, at)
            rows, used = unpack_rows(old[loc >> 24], loc & 0xffffff, w, H, 4); e = optimal(rows, 4)
            assert unpack_rows(e, 0, w, H, 4)[0] == rows; px += w * H
            if (w, H, e) in seen: struct.pack_into('>I', new, at, seen[w, H, e]); continue
            if len(chunks[ci]) + len(e) > CAP: ci += 1; assert ci < 32 or gi == 2; chunks[ci] = bytearray()
            seen[w, H, e] = ci << 24 | len(chunks[ci]); struct.pack_into('>I', new, at, seen[w, H, e]); chunks[ci] += e
    top = max(c for c in chunks if c < 32); struct.pack_into('>I', new, 8, top + 1)
    out = R / 'combat112_assets' / a.name; out.mkdir(exist_ok=True)
    for f in out.iterdir(): f.unlink()
    (out / (a.name + '.CEL')).write_bytes(new); (out / (a.name + '.BIN')).write_bytes(a.bin.read_bytes())
    for c, b in chunks.items(): (out / ('%s.C%02d' % (a.name, c))).write_bytes(b)
    print('%s: %d frames, %d pixels checked; fight-only chunks 0-%d (%d B), kept %d-%d (%d B), deferred %d B; keep mask 0x%08x' % (
        a.name, n, px, bounds[1] - 1, sum(len(b) for c, b in chunks.items() if c < bounds[1]), bounds[1], top,
        sum(len(b) for c, b in chunks.items() if bounds[1] <= c < 32), sum(len(b) for c, b in chunks.items() if c >= 32),
        sum(1 << c for c in range(bounds[1], top + 1))))


if __name__ == '__main__': main()
