#!/usr/bin/env python3
"""v216: one disc file per fatality overlay.

A fatality overlay was four to nine disc files (X.BIN: the code and tables; X.CEL: the frame
records; X.C00.. : the pixels), each opened with a size query and a read: 11 file accesses for
the FATALITY banner, up to 18 for a fighter's file. On a CD each access is a directory lookup and
a seek. The banner of a stage fatality is read in the middle of the animation (no load pause to
hide it in, and not enough free memory to read it earlier): 13-14 fields with no frame.

Packed, X.BIN holds all of it (rt_sys.c rt216_unpack, rt_gpu.c rt216_cels_mem):
  'F216', u32 bin_off, u32 bin_size, u32 cel_off, u32 cel_size, u32 nchunks,
  nchunks x (u32 off, u32 size), then the parts, each starting on a 16-byte boundary.
The overlay code keeps its own file name for its palette fixups (rt_fix.h).
"""
import struct
from pathlib import Path

MAGIC = b'F216'


def pack(binfile):
    binfile = Path(binfile)
    cel = binfile.with_suffix('.CEL')
    if not cel.exists(): return None
    chunks = []
    k = 0
    while binfile.with_suffix('.C%02d' % k).exists():
        chunks.append(binfile.with_suffix('.C%02d' % k).read_bytes()); k += 1
    h = cel.read_bytes()
    assert h[:2] == b'CE' and struct.unpack('>I', h[8:12])[0] == len(chunks), (binfile, 'chunk count')
    parts = [binfile.read_bytes(), h] + chunks
    head = 24 + 8 * len(chunks)
    off = (head + 15) & ~15; offs = []
    for p in parts:
        offs.append(off); off = (off + len(p) + 15) & ~15
    out = bytearray(off)
    struct.pack_into('>4sIIIII', out, 0, MAGIC, offs[0], len(parts[0]), offs[1], len(parts[1]), len(chunks))
    for i, c in enumerate(chunks): struct.pack_into('>II', out, 24 + 8 * i, offs[2 + i], len(c))
    for o, p in zip(offs, parts): out[o:o + len(p)] = p
    return bytes(out)


if __name__ == '__main__':
    import sys
    for f in sys.argv[1:]:
        b = pack(f); print(f, len(b) if b else 'no .CEL')
