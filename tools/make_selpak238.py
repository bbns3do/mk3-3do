"""v238: the select screen's fighter files (drone202_assets/PSEL*.*) as one, SELECT/PSEL.PAK, in the order the select program
reads them (src/mksel.c rt202_drones_load), each on a 2,048-byte boundary. Header: 'PAK8', count, then per file a 16-byte
name, its offset and its size. usage: make_selpak238.py DIR OUT"""
import struct, sys
from pathlib import Path
ORDER = 'KANO SB JX IN SZ SW LI R1 R2 LAO TR SG ST LK'.split()


def make(src, out):
    src = Path(src); files = []
    for c in ORDER:
        for ext in ['BIN', 'CEL'] + ['C%02d' % k for k in range(64)]:
            f = src / ('PSEL%s.%s' % (c, ext))
            if f.is_file(): files.append(f)
    left = {f.name for f in src.glob('PSEL*.*')} - {f.name for f in files}
    if left: raise SystemExit('make_selpak238: not in the order: %s' % sorted(left))
    head = struct.pack('>2I', 0x50414b38, len(files)); body = b''; at = 2048
    for f in files:
        d = f.read_bytes(); head += f.name.encode().ljust(16, b'\0') + struct.pack('>2I', at, len(d)); d += bytes(-len(d) % 2048); body += d; at += len(d)
    if len(head) > 2048: raise SystemExit('make_selpak238: directory over 2,048 bytes')
    Path(out).write_bytes(head.ljust(2048, b'\0') + body); return len(files), at


if __name__ == '__main__': print('%d files, %d bytes' % make(*sys.argv[1:]))
