"""v260: decodeadpcm.dsp with more data cells than its table needs. The voices loaded after it get the cells behind them, so the 29 cells
0x173-0x18f are used by nothing (one of 0x18a-0x18e is bad in one FZ-1 tested). The program and its table stay as they are."""
import struct, sys
from pathlib import Path
SKIP = 29          # 0x190 - 0x173


def widen(b, extra=SKIP):
    b = bytearray(b); i = b.index(b'DRSC'); n = struct.unpack('>I', b[i + 4:i + 8])[0]; at = [k for k in range(i + 8, i + 8 + n, 16) if struct.unpack('>2I', b[k:k + 8]) == (2, 89)]
    assert len(at) == 1, 'not the decodeadpcm.dsp this was made for'
    b[at[0] + 4:at[0] + 8] = struct.pack('>I', 89 + extra); return bytes(b)


if __name__ == '__main__': Path(sys.argv[2]).write_bytes(widen(Path(sys.argv[1]).read_bytes()))
