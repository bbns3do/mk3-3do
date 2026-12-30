"""v259: the console's own ADPCM arithmetic (tools/adp4_259.c, built here with gcc into the temporary directory)."""
import ctypes, hashlib, os, subprocess, tempfile
from pathlib import Path
import numpy as np
_L = None


def lib():
    global _L
    if _L is None:
        s = Path(__file__).with_name('adp4_259.c'); d = Path(tempfile.gettempdir()) / ('adp4_259_%s.so' % hashlib.sha1(s.read_bytes()).hexdigest()[:10])
        if not d.exists():
            t = '%s.%d' % (d, os.getpid()); subprocess.run(['gcc', '-O2', '-shared', '-fPIC', '-w', '-o', t, str(s)], check=True); os.replace(t, d)
        _L = ctypes.CDLL(str(d))
    return _L


def decode(b, high_first=True):
    """codes that turn over, what the stream means, what the console plays"""
    n = len(b) * 2; m = np.zeros(n, np.int16); g = np.zeros(n, np.int16)
    k = lib().adp4_decode2(bytes(b), len(b), 1 if high_first else 0, m.ctypes.data, g.ctypes.data); return k, m, g


def encode(x, high_first=True):
    x = np.ascontiguousarray(x, np.int16); assert len(x) % 2 == 0; o = ctypes.create_string_buffer(len(x) // 2)
    assert lib().adp4_encode2(x.ctypes.data, len(x), 1 if high_first else 0, o) == 0; return o.raw


def fix(b, high_first=True):
    """a stream the console plays as it was meant; a good one comes back as it is"""
    k, m, g = decode(b, high_first)
    return bytes(b) if k == 0 and np.abs(m.astype(int) - g).max(initial=0) <= 256 else encode(m, high_first)
