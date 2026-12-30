"""v209: mark the sounds of a bank (SND*.BIN, with its EV*.BIN) that end near silence.

A stopped or finished DSP voice keeps putting out its last value, so since v204 a voice's
mixer gains step down to 0 (16 TweakKnob calls, about 0.7 ms of CPU in the emulator) before
the voice is stopped and reused. When the sound it played has finished and its last decoded
values are near 0, the held value is silent and the ramp does nothing audible: such entries
get flags bit 1, and rt/rt_snd167.c skips the ramp for a finished voice that played one.

A voice cut while it still plays always gets the ramp.

Usage (the build calls mark() on the disc's banks after the pre-roll):
  python3 -I tools/quiet209.py SND.BIN [EV.BIN]   prints how many entries would be marked
"""
import struct, sys

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
        5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
        27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
QUIET = 64          # |value| at most this (of 32767, -54 dB) counts as silence
TAIL = 4            # the last few decoded values


def tail(data, high_first):
    """the last TAIL decoded values of an ADP4 stream (from predictor 0, index 0)"""
    pred, ix, last = 0, 0, []
    for byte in data:
        for code in ((byte >> 4, byte & 15) if high_first else (byte & 15, byte >> 4)):
            step = STEP[ix]
            diff = step >> 3
            if code & 4: diff += step
            if code & 2: diff += step >> 1
            if code & 1: diff += step >> 2
            pred = pred - diff if code & 8 else pred + diff
            pred = -32768 if pred < -32768 else 32767 if pred > 32767 else pred
            ix = ix + IDX[code & 7]
            ix = 0 if ix < 0 else 88 if ix > 88 else ix
            last.append(pred)
            if len(last) > TAIL: last.pop(0)
    return last


def mark(snd, ev=b''):
    """returns (new bank, marked, total)"""
    mg, n, base, lo = struct.unpack('>4sIII', snd[:16])
    assert mg == b'S167', mg
    out = bytearray(snd); marked = total = 0; memo = {}
    for i in range(n):
        p = 16 + 16 * i
        sid, pr, fl, rate, pad, off, nb = struct.unpack('>HBBHHII', snd[p:p + 16])
        fl &= ~2
        if nb:
            total += 1
            key = (fl & 1, off, nb)
            if key not in memo:
                data = ev[off:off + nb] if fl & 1 else snd[base + off:base + off + nb]
                t = tail(data, lo == 0) if len(data) == nb else [32767]
                memo[key] = bool(t) and max(abs(v) for v in t) <= QUIET
            if memo[key]: fl |= 2; marked += 1
        out[p + 3] = fl
    return bytes(out), marked, total


if __name__ == '__main__':
    s = open(sys.argv[1], 'rb').read(); e = open(sys.argv[2], 'rb').read() if len(sys.argv) > 2 else b''
    _, m, t = mark(s, e)
    print('%s: %d of %d sounds end quiet' % (sys.argv[1], m, t))
