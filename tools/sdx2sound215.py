"""v215 test: re-encode chosen sounds of a built sound bank (S167 format) with 3DO's own
SDX2 encoder (tools/squashsnd215.c, from SquashSnd 1.2) instead of this project's ADP4.

The sound is taken again from the Win95 bank, resampled to its rate exactly as
tools/make_audio167.py does, encoded 2:1 SDX2 and appended to the bank's data. Its entry
gets flags bit 2 (4): the runtime (RT215_SDX2) plays it on a voice with dcsqxdvarmono.dsp.
The old ADP4 data stays where it is (unused). Prints the error of both encodings.

usage: sdx2sound215.py BANK.BIN OUT.BIN <Win95 sound/lcd> <MK3SOUND.LST> --encoder squashsnd215 NAME [NAME ...]
"""
import argparse, json, struct, subprocess, sys
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_audio167
from make_audio167 import load_match, resample, adp4_decode


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bank'); ap.add_argument('out'); ap.add_argument('lcd'); ap.add_argument('lst')
    ap.add_argument('--encoder', required=True); ap.add_argument('--banks', nargs='+', default=['select'], help='the Win95 banks the sounds come from (as make_audio167.py --banks)')
    ap.add_argument('names', nargs='+')
    a = ap.parse_args()
    make_audio167.BANKS[:] = a.banks
    raw = bytearray(Path(a.bank).read_bytes())
    magic, n, data_off, order = struct.unpack('>4sIII', raw[:16])
    assert magic == b'S167'
    sounds = load_match(a.lcd, a.lst); byname = {s['name']: (sid, s) for sid, s in sounds.items()}
    report = []
    for name in a.names:
        sid, s = byname[name]
        for k in range(n):
            e = 16 + 16 * k
            eid, pr, fl, rate, pad, off, nb = struct.unpack('>HBBHHII', raw[e:e + 16])
            if eid != sid: continue
            assert not fl & 1, '%s: an event sound' % name
            x = resample(s['pcm'], rate)
            x = np.concatenate([x, np.zeros(16, np.int32)]); x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
            r = subprocess.run([a.encoder], input=x.astype('<i2').tobytes(), capture_output=True, check=True)
            enc = r.stdout
            # decode both to compare (SDX2 as the hardware does: 16-bit wrap as in SquashSnd's decode)
            prev = 0; dec = []
            for c in np.frombuffer(enc, np.int8).astype(int):
                d = c * abs(c) * 2
                v = prev + d if c & 1 else d
                v = ((v + 32768) & 0xffff) - 32768; dec.append(v); prev = v
            dec = np.array(dec)
            old = adp4_decode(bytes(raw[data_off + off:data_off + off + nb]), order == 0)[:len(x)]
            def snr(y): return 10 * np.log10((x.astype(float) ** 2).sum() / max(1.0, ((x - y[:len(x)]).astype(float) ** 2).sum()))
            while len(raw) % 4: raw.append(0)
            at = len(raw) - data_off; raw += enc + bytes((-len(enc)) % 4)
            raw[e:e + 16] = struct.pack('>HBBHHII', eid, pr, fl | 4, rate, pad, at, len(enc))
            report.append(dict(name=name, id=sid, rate=rate, samples=len(x), adp4_bytes=nb, sdx2_bytes=len(enc),
                               snr_adp4_db=round(snr(old), 1), snr_sdx2_db=round(snr(dec), 1),
                               max_err_adp4=int(np.abs(x - old[:len(x)]).max()), max_err_sdx2=int(np.abs(x - dec).max())))
            print(report[-1], r.stderr.decode().strip())
    Path(a.out).write_bytes(bytes(raw))


if __name__ == '__main__':
    main()
