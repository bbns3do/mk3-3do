#!/usr/bin/env python3
"""v224: the fighters' babality and animality sound banks (the PlayStation's bsubzero / bkunglao,
asubzero / akunglao), as tools/fat_snd216.py builds the fatality ones: resident ADP4 sounds in the
v167 bank format, priority 5, plus an SDX2 copy of each (tools/fat_snd220.py) for the SDX2 voice.
The runtime (rt_snd167.c) loads the winner's at the finisher's start and adds the sounds the arena
bank lacks.

  python3 -I tools/fin_snd224.py --outdir audio216_assets
"""
import argparse, json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fat_snd216 as f216
import fat_snd220 as f220
import make_audio167 as m

EXTRA = {'FASG224': {'rand': ['TS_EXP_ST1', 'TS_EXP_ST2']}}   # v227: the stung victim explodes (FX_LASER_EXPLODE)
from who228 import WHO
BANKS = {   # output stem: Win95 bank, ids kept (None: all); v228: every fighter's babality (the poof, the cry) and animality
    **{'FB%s224' % w.code: ('b' + w.bank, None) for w in WHO.values()}, **{'FA%s224' % w.code: ('a' + w.bank, None) for w in WHO.values()},
    'FCOM224': ('asubzero', {432}),   # every finisher: the winner's tone at its end (TS_WINS_TONE, in no arena bank)
}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--outdir', required=True)
    ap.add_argument('--max-rate', type=int, default=11025); a = ap.parse_args()
    report = {}
    for stem, (bank, keep) in BANKS.items():
        blob, rep = f216.build(f220.s2.LCD, f220.s2.LST, bank, EXTRA.get(stem, {}), a.max_rate)
        if keep:   # only these ids, the data laid out again
            magic, n, doff, order = struct.unpack('>4sIII', blob[:16]); ents = []; data = bytearray()
            for k in range(n):
                sid, pr, fl, rate, pad, off, nb = struct.unpack('>HBBHHII', blob[16 + 16 * k:32 + 16 * k])
                if sid in keep:
                    while len(data) % 4: data.append(0)
                    ents.append((sid, pr, fl, rate, len(data), nb)); data += blob[doff + off:doff + off + nb]
            blob = struct.pack('>4sIII', b'S167', len(ents), 16 + 16 * len(ents), order) + b''.join(
                struct.pack('>HBBHHII', sid, pr, fl, rate, 0, off, nb) for sid, pr, fl, rate, off, nb in ents) + bytes(data)
            rep = [r for r in rep if r['id'] in keep]
        open(os.path.join(a.outdir, stem + '.BIN'), 'wb').write(blob)
        magic, n, doff, order = struct.unpack('>4sIII', blob[:16]); snd = f220.sounds_of([bank, *EXTRA.get(stem, {})]); ents = []
        for k in range(n):
            sid, pr, fl, rate, pad, off, nb = struct.unpack('>HBBHHII', blob[16 + 16 * k:32 + 16 * k])
            ents.append((sid, pr, rate, f220.encode(snd[sid], rate)))
        sb = f220.bank(ents); open(os.path.join(a.outdir, stem + 'S.BIN'), 'wb').write(sb)
        report[stem] = dict(bank=bank, adp4=len(blob), sdx2=len(sb), sounds=rep)
        print(stem, bank, len(blob), 'B ADP4,', len(sb), 'B SDX2:', ', '.join('%d %s' % (r['id'], r['name']) for r in rep))
    json.dump(report, open(os.path.join(a.outdir, 'fin_snd224_report.json'), 'w'), indent=1)


if __name__ == '__main__':
    main()
