#!/usr/bin/env python3
"""v216: the fighters' fatality sound banks (the PlayStation's fsubzero / fkunglao).

The original loads a fighter's fatality bank when a fatality starts
(PsxSoundLoadFighter1Fatality). This builds the same banks for the 3DO in the
v167 bank format (resident ADP4 sounds, see make_audio167.py); rt_snd167.c
loads the winner's at the fatality and adds the sounds the arena bank lacks.

Sub-Zero's bank also carries the two explosion sounds his shatter blow uses
(TS_EXP_ST1/2, in the PlayStation's always-loaded rand bank but left out of the
arena banks as street-only sounds).

  python3 -I tools/fat_snd216.py <Win95 sound/lcd> <MK3SOUND.LST> --outdir audio216_assets
"""
import argparse, json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import make_audio167 as m

from who228 import WHO
EXP = {'rand': ['TS_EXP_ST1', 'TS_EXP_ST2']}
# the explosions of the rand bank, for the finishers that play them
FIGHTERS = {'F%s216.BIN' % w.code: ('f' + w.bank, EXP if k in ('subzero', 'kano', 'robo1', 'robo2', 'smoke', 'swat', 'tusk', 'indian', 'sonya', 'jax') else {}) for k, w in WHO.items()}   # v228
FIGHTERS['FSB216.BIN'] = (FIGHTERS['FSB216.BIN'][0], dict(EXP, skpit=['TS_PIT_MACH2']))   # Sonya's crushing bubble: the Pit machine's sound
ALWAYS_THERE = {278}   # in every arena bank already (Kung Lao's hat throw)
PRIORITY = 5           # with the special moves: nothing in a fatality should lose its voice to a footstep


def build(lcd, lst, bank, extra, max_rate):
    m.BANKS[:] = [bank]
    sounds = dict(m.load_match(lcd, lst))
    for b, names in extra.items():
        m.BANKS[:] = [b]
        for sid, s in m.load_match(lcd, lst).items():
            if s['name'] in names: sounds[sid] = s
    data = bytearray(); by_hash = {}; ents = []; rep = []
    for sid in sorted(sounds):
        if sid in ALWAYS_THERE: continue
        s = sounds[sid]
        rate = min(s['rate'], max_rate)
        key = (s['hash'], rate)
        if key not in by_hash:
            x = m.resample(s['pcm'], rate)
            x = np.concatenate([x, np.zeros(16, np.int32)])
            x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
            enc = m.adp4_encode(x, True)
            by_hash[key] = (len(data), len(enc))
            data += enc + bytes((-len(enc)) % 4)
        off, nb = by_hash[key]
        ents.append((sid, PRIORITY, 0, rate, off, nb))
        rep.append(dict(id=sid, name=s['name'], bank=s['bank'], rate=rate, bytes=nb,
                        seconds=round(len(s['pcm']) / 15625, 3)))
    hdr = struct.pack('>4sIII', b'S167', len(ents), 16 + 16 * len(ents), 0)
    tab = b''.join(struct.pack('>HBBHHII', sid, pr, fl, rate, 0, off, nb) for sid, pr, fl, rate, off, nb in ents)
    return hdr + tab + bytes(data), rep


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('lcd_dir'); ap.add_argument('lst')
    ap.add_argument('--outdir', required=True)
    ap.add_argument('--max-rate', type=int, default=11025, help='as the arena banks')
    a = ap.parse_args()
    os.makedirs(a.outdir, exist_ok=True)
    report = {}
    for fn, (bank, extra) in FIGHTERS.items():
        blob, rep = build(a.lcd_dir, a.lst, bank, extra, a.max_rate)
        open(os.path.join(a.outdir, fn), 'wb').write(blob)
        report[fn] = dict(bytes=len(blob), sounds=rep)
        print(fn, len(blob), 'bytes,', len(rep), 'sounds:', ', '.join('%d %s' % (r['id'], r['name']) for r in rep))
    json.dump(report, open(os.path.join(a.outdir, 'fat_snd216_report.json'), 'w'), indent=1)


if __name__ == '__main__':
    main()
