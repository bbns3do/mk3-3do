"""v205: put a short pre-roll in front of every sample of a sound bank (SND*.BIN) and its event
file (EV*.BIN).

Why: when a voice starts, the audio folio writes the DSP's FIFO head from the CPU (dsphResetFIFO,
"to reduce pops"); on the hardware the DSP's next FIFO read returns that word (0). 4DO, 5DO and
Opera before June 2026 return a random word instead (libfreedo DSP.c: fastrand()), which the
ADPCM decoder takes as four random codes. They push its step index up by as much as 32, and the
sample's first milliseconds then decode at many times their size: a pop on every sound start
(simulated on this bank: median error 17,000, often clipping), and an offset of thousands
for the rest of the sound.

The pre-roll is N codes alternating 0 and 8 (+0 and -0). From the true start state (predictor 0,
index 0) they decode to exact silence, so the hardware and fixed emulators hear nothing but a
few milliseconds of delay. From any garbage state each code lowers the index by one and the
alternating signs cancel the predictor drift, so by the end of the pre-roll the decoder is back
in step: with 64 codes the worst start error over 300 simulated random words is 216 (4-code
word) / 487 (8-code word), against 44,000 without.

Usage: python3 -I tools/preroll205.py SND.BIN EV.BIN OUT_SND OUT_EV [codes]   (EV may be '-')
"""
import struct, sys


def preroll_bytes(codes, high_first):
    assert codes % 2 == 0
    return bytes([0x08 if high_first else 0x80]) * (codes // 2)


turned = [0, 0]   # v259: sounds with codes that turn over in the console's decoder, all ADPCM sounds seen


def _fit(b, high_first):   # v259: tools/adp4_259.py
    import adp4_259
    turned[0] += adp4_259.decode(b, high_first)[0] > 0; turned[1] += 1
    return adp4_259.fix(b, high_first)


def convert(snd, ev, codes=64):
    mg, n, base, lo = struct.unpack('>4sIII', snd[:16])
    assert mg == b'S167', mg
    pre = preroll_bytes(codes, lo == 0)
    ents = [list(struct.unpack('>HBBHHII', snd[16 + 16 * i:32 + 16 * i])) for i in range(n)]
    # resident samples: the same (offset, length) may be shared by several ids
    res = sorted({(e[5], e[6]) for e in ents if not e[2] & 1 and e[6]})
    data = bytearray(); where = {}
    end = 0
    sdx2 = {(e[5], e[6]) for e in ents if e[2] & 4}   # v215: SDX2 sounds (flags bit 2): their silence is byte 0
    for off, ln in res:
        assert off >= end, 'overlapping samples'
        where[(off, ln)] = len(data)
        d = snd[base + off:base + off + ln]
        data += bytes(len(pre)) + d if (off, ln) in sdx2 else pre + _fit(d, lo == 0)
        data += bytes((-len(data)) % 4)
        end = off + ln
    evdata = bytearray(); evwhere = {}
    evs = sorted({(e[5], e[6]) for e in ents if e[2] & 1 and e[6]})
    for off, ln in evs:
        evwhere[(off, ln)] = len(evdata)
        evdata += pre + _fit(ev[off:off + ln], lo == 0)
        evdata += bytes((-len(evdata)) % 2048)
    for e in ents:
        if not e[6]: continue
        key = (e[5], e[6])
        e[5] = (evwhere if e[2] & 1 else where)[key]
        e[6] += len(pre)
    out = bytearray(snd[:16])
    for e in ents: out += struct.pack('>HBBHHII', *e)
    out += snd[16 + 16 * n:base] + data
    return bytes(out), (bytes(evdata) if evs else ev)


if __name__ == '__main__':
    a = sys.argv[1:]
    codes = int(a[4]) if len(a) > 4 else 64
    snd = open(a[0], 'rb').read(); ev = open(a[1], 'rb').read() if a[1] != '-' else b''
    s2, e2 = convert(snd, ev, codes)
    open(a[2], 'wb').write(s2)
    if a[1] != '-': open(a[3], 'wb').write(e2)
    print('%s: %d -> %d bytes; %s: %d -> %d bytes (pre-roll %d codes)' % (a[0], len(snd), len(s2), a[1], len(ev), len(e2), codes))
