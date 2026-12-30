"""v216 (the user's call: mono music, 3 ADP4 + 1 SDX2 voices): rebuild an arena's sound bank
(audio167_assets/SND*.BIN, S167 format) with chosen sounds encoded by 3DO's own SDX2 encoder
(tools/squashsnd215.c, SquashSnd 1.2) in place of this project's ADP4, which pops on them.

Unlike tools/sdx2sound215.py (v215 test, appends), the converted sounds' ADP4 data is dropped
and the data region is laid out again, so a sound costs only what SDX2 adds (2:1 against 4:1).
Entries that share one data block (the bank stores some sounds once for several ids) stay
shared. Event entries (flags 1: their data is in the EV file) are left alone. A converted
entry gets flags bit 2 (4): the runtime (RT215_SDX2) plays it on the SDX2 voice.

The source is the Win95 bank, resampled to the entry's rate as tools/make_audio167.py does.
usage: sdx2bank216.py BANK.BIN OUT.BIN --stage-bank skgrave NAME [NAME ...] [--report R.json]
"""
import argparse, json, struct, subprocess, sys
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_audio167
from make_audio167 import load_match, resample, adp4_decode

LCD = '/home/claude/mk3src_raw/source_windows_final_7_29_96/sound/lcd'
LST = '/home/claude/mk3src_raw/source_windows_final_7_29_96/sound/MK3SOUND.LST'
ENC = str(Path(__file__).resolve().parent.parent.parent.parent / 'work' / 'squashsnd215')


def sdx2_encode(x, enc):
    return subprocess.run([enc], input=x.astype('<i2').tobytes(), capture_output=True, check=True).stdout


def convert(raw, names, stage_bank, enc=ENC, lcd=LCD, lst=LST, banks=None):
    magic, n, data_off, order = struct.unpack('>4sIII', raw[:16])
    assert magic == b'S167'
    make_audio167.BANKS[:] = banks or ['WIN95GLB', 'rand', stage_bank, 'subzero', 'kunglao']
    sounds = load_match(lcd, lst)
    if names == ['ALL']:   # every sound of the bank (the select program: all its voices SDX2)
        names = sorted(set(sounds[struct.unpack('>H', raw[16 + 16 * k:18 + 16 * k])[0]]['name'] for k in range(n)
                           if not raw[16 + 16 * k + 3] & 1 and struct.unpack('>H', raw[16 + 16 * k:18 + 16 * k])[0] in sounds))
    want = set(names)
    ents = [list(struct.unpack('>HBBHHII', raw[16 + 16 * k:32 + 16 * k])) for k in range(n)]
    blocks = {}   # (off, nb) -> dict(names, convert, src entry)
    for e in ents:
        eid, pr, fl, rate, pad, off, nb = e
        if fl & 1: continue
        b = blocks.setdefault((off, nb), dict(names=[], conv=False, ent=e))
        nm = sounds[eid]['name'] if eid in sounds else None
        b['names'].append(nm)
        if nm in want:
            assert not fl & 4, '%s is already SDX2' % nm
            b['conv'] = True
    found = set(x for b in blocks.values() for x in b['names'] if x in want)
    missing = want - found
    assert not missing, 'not in this bank: %s' % sorted(missing)
    for b in blocks.values():
        if b['conv'] and not all(x in want for x in b['names']):
            raise SystemExit('these share one data block, convert them together: %s' % b['names'])
    data = bytearray(); newloc = {}; report = []
    for (off, nb), b in sorted(blocks.items()):
        while len(data) % 4: data.append(0)
        at = len(data)
        if b['conv']:
            eid, pr, fl, rate, pad, _, _ = b['ent']
            x = resample(sounds[eid]['pcm'], rate)
            x = np.concatenate([x, np.zeros(16, np.int32)]); x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
            enc_b = sdx2_encode(x, enc)
            data += enc_b; newloc[(off, nb)] = (at, len(enc_b), True)
            report.append(dict(names=b['names'], rate=rate, adp4_bytes=nb, sdx2_bytes=len(enc_b)))
        else:
            data += raw[data_off + off:data_off + off + nb]; newloc[(off, nb)] = (at, nb, False)
    out = bytearray(raw[:16])
    for e in ents:
        eid, pr, fl, rate, pad, off, nb = e
        if not fl & 1:
            at, nb2, conv = newloc[(off, nb)]
            off, nb = at, nb2
            if conv: fl |= 4
        out += struct.pack('>HBBHHII', eid, pr, fl, rate, pad, off, nb)
    assert len(out) == data_off, 'unexpected bank layout (entries end at %d, data at %d)' % (len(out), data_off)
    out += data
    return bytes(out), report


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bank'); ap.add_argument('out'); ap.add_argument('names', nargs='+')
    ap.add_argument('--stage-bank', required=True); ap.add_argument('--encoder', default=ENC); ap.add_argument('--report')
    a = ap.parse_args()
    raw = Path(a.bank).read_bytes()
    out, rep = convert(raw, a.names, a.stage_bank, a.encoder)
    Path(a.out).write_bytes(out)
    print('%s: %d -> %d bytes (%+d)' % (Path(a.out).name, len(raw), len(out), len(out) - len(raw)))
    for r in rep: print(' ', r)
    if a.report: Path(a.report).write_text(json.dumps(dict(bytes=(len(raw), len(out)), sounds=rep), indent=1))


if __name__ == '__main__':
    main()
