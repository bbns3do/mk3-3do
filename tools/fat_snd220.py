#!/usr/bin/env python3
"""v220 (the user's call): SDX2 copies of the finisher sounds, so a fatality can use the SDX2 voice
as a fourth voice once the match is over.

The SDX2 voice plays only SDX2 data, and there is one of it, so the finisher sounds keep their ADP4
copies (audio216_assets/F*216.BIN, the Pit's sting in the events file) and also get an SDX2 copy:
the runtime (rt_snd167.c s167_play) plays a sound's SDX2 copy when the SDX2 voice is free, else the
ADP4 copy on an ADP4 voice, as before.

  FSZ220S.BIN   every sound of FSZ216.BIN, SDX2 (Sub-Zero's fatality bank)
  FLAO220S.BIN  every sound of FLAO216.BIN, SDX2 (Kung Lao's)
  FSTNG220.BIN  TS_FATAL_START (the fatality sting, an event line in the arena banks), SDX2

S167 format (tools/make_audio167.py); every entry has flags bit 2 (SDX2). Encoded from the Win95
sounds with 3DO's SquashSnd encoder (tools/sdx2bank216.py), at the ADP4 copies' rates.

  python3 -I tools/fat_snd220.py --outdir audio216_assets
"""
import argparse, json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import make_audio167 as m
import sdx2bank216 as s2

STING = 434            # TS_FATAL_START
STING_RATE = 12500     # as the arena banks carry it (make_audio167: its own rate, under the 11025 cap? no: events keep theirs)


def sounds_of(banks):
    m.BANKS[:] = banks
    return dict(m.load_match(s2.LCD, s2.LST))


def bank(entries):
    """entries: (id, priority, rate, sdx2 bytes)"""
    data = bytearray(); ents = []
    for sid, pr, rate, enc in entries:
        while len(data) % 4: data.append(0)
        ents.append((sid, pr, 4, rate, len(data), len(enc))); data += enc
    hdr = struct.pack('>4sIII', b'S167', len(ents), 16 + 16 * len(ents), 0)
    tab = b''.join(struct.pack('>HBBHHII', sid, pr, fl, rate, 0, off, nb) for sid, pr, fl, rate, off, nb in ents)
    return hdr + tab + bytes(data)


def encode(s, rate):
    x = m.resample(s['pcm'], rate)
    x = np.concatenate([x, np.zeros(16, np.int32)]); x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
    return s2.sdx2_encode(x, s2.ENC)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--outdir', required=True); a = ap.parse_args()
    report = {}
    from fat_snd216 import FIGHTERS
    for src, out, banks in [(f, f.replace('216.', '220S.'), [bk, *x]) for f, (bk, x) in FIGHTERS.items()]:   # v228
        raw = open(os.path.join(a.outdir, src), 'rb').read()
        magic, n, doff, order = struct.unpack('>4sIII', raw[:16]); assert magic == b'S167'
        snd = sounds_of(banks); ents = []; rep = []
        for k in range(n):
            sid, pr, fl, rate, pad, off, nb = struct.unpack('>HBBHHII', raw[16 + 16 * k:32 + 16 * k])
            enc = encode(snd[sid], rate); ents.append((sid, pr, rate, enc))
            rep.append(dict(id=sid, name=snd[sid]['name'], rate=rate, adp4=nb, sdx2=len(enc)))
        blob = bank(ents); open(os.path.join(a.outdir, out), 'wb').write(blob)
        report[out] = dict(bytes=len(blob), sounds=rep); print(out, len(blob), 'bytes,', len(rep), 'sounds')
    snd = sounds_of(['rand']); s = snd[STING]; assert s['name'] == 'TS_FATAL_START'
    enc = encode(s, STING_RATE); blob = bank([(STING, 2, STING_RATE, enc)])
    open(os.path.join(a.outdir, 'FSTNG220.BIN'), 'wb').write(blob)
    report['FSTNG220.BIN'] = dict(bytes=len(blob), rate=STING_RATE); print('FSTNG220.BIN', len(blob), 'bytes')
    json.dump(report, open(os.path.join(a.outdir, 'fat_snd220_report.json'), 'w'), indent=1)


if __name__ == '__main__':
    main()
