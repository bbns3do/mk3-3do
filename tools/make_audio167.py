#!/usr/bin/env python3
"""Build the v167 match sound bank (Graveyard, Sub-Zero vs Kung Lao).

Reads the Win95 LCD banks (index + 16-bit mono PCM at 15,625 Hz) and
MK3SOUND.LST (names and the PlayStation per-sample rates), keeps the sounds
the match triggers during play, resamples each to its PlayStation rate and
encodes it as 3DO ADP4 (Intel/DVI 4:1 ADPCM).

Output file (big-endian):
  u32 magic 'S167', u32 count, u32 data_offset, u32 nibble_order
  count x { u16 id, u8 priority, u8 flags, u16 rate, u16 pad,
            u32 offset (from data_offset), u32 bytes }
  ADP4 data, each sound 4-byte aligned.
flags bit0 = event sound (end of round / finisher): not resident; offset and
bytes refer to the events file, where each sound starts on a 2048-byte block
and is read into one shared slot when the game asks for it.
"""
import argparse, glob, hashlib, json, os, re, struct, sys
import numpy as np
from scipy.signal import resample_poly
from fractions import Fraction

BANKS = ['WIN95GLB', 'rand', 'skgrave', 'subzero', 'kunglao']
# not used on this stage (street knock-through)
UNUSED = {'TS_EXP_ST1', 'TS_EXP_ST2'}
# The Graveyard end sting stays resident: it plays at round end right before
# the winner line, and both must sound (one event slot).
EVENT = {'WAV_TRK_SK_FIGHT', 'WAV_TRK_SUBZERO_WINS', 'WAV_TRK_LAO_WINS',
         'TS_SUBZERO_MERCY', 'TS_LAO_MERCY', 'TS_SK_FATALITY', 'TS_SK_ANIMALITY', 'TS_SK_BABALITY',
         'TS_SK_FRIEND', 'TS_ANIM_BONUS', 'TS_FATAL_START', 'TS_SK_FIN_HIM', 'TS_SK_FIN_HER'}

def priority(name):
    """Higher wins. A new sound takes the lowest-priority voice if that voice's
    priority is not higher than its own."""
    if name.startswith(('TS_SK_', 'WAV_TRK', 'TS_DF_', 'TUNE_END')) or name in ('TS_DANGER',):
        return 6          # announcer
    if name.startswith('ST_'):
        return 5          # special moves
    if name.startswith('GS_DEATH') or name.startswith('GS_SHOOK') or name.startswith('GS_WST'):
        return 5          # big voice reactions
    if name.startswith(('RSND_BSM', 'RSND_MSM', 'RSND_BB', 'RSND_BHT')):
        return 4          # big hits / blocks
    if name.startswith('GS_'):
        return 3          # grunts
    if name.startswith(('RSND_SM', 'RSND_SB', 'RSND_GND', 'TS_CROWD', 'TS_CLOCK', 'TS_P2')):
        return 3
    if name.startswith(('RSND_ROCK', 'RSND_SPLISH')):
        return 2
    return 1              # whooshes, footsteps

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
        73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
        449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
        2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
        9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]

def adp4_encode(x, high_first=True):
    """Intel/DVI IMA ADPCM, predictor and index start at 0."""
    pred, ix = 0, 0
    nib = []
    for s in x:
        step = STEP[ix]
        d = int(s) - pred
        code = 0
        if d < 0:
            code = 8; d = -d
        diff = step >> 3
        if d >= step: code |= 4; d -= step; diff += step
        step >>= 1
        if d >= step: code |= 2; d -= step; diff += step
        step >>= 1
        if d >= step: code |= 1; diff += step
        pred = pred - diff if code & 8 else pred + diff
        pred = max(-32768, min(32767, pred))
        ix = max(0, min(88, ix + IDX[code & 7]))
        nib.append(code)
    if len(nib) & 1: nib.append(0)
    out = bytearray()
    for i in range(0, len(nib), 2):
        a, b = nib[i], nib[i + 1]
        out.append((a << 4 | b) if high_first else (b << 4 | a))
    return bytes(out)

def adp4_decode(data, high_first=True):
    pred, ix = 0, 0
    out = []
    for byte in data:
        for code in ((byte >> 4, byte & 15) if high_first else (byte & 15, byte >> 4)):
            step = STEP[ix]
            diff = step >> 3
            if code & 4: diff += step
            if code & 2: diff += step >> 1
            if code & 1: diff += step >> 2
            pred = pred - diff if code & 8 else pred + diff
            pred = max(-32768, min(32767, pred))
            ix = max(0, min(88, ix + IDX[code & 7]))
            out.append(pred)
    return np.array(out, dtype=np.int32)

def load_match(lcd_dir, lst_path):
    lst = open(lst_path, errors='replace').read()
    blocks = {s.lower(): body for _, s, body in
              re.findall(r'LOADLIST_START\(\s*(\w+),\s*(\w+)\s*\)(.*?)LOADLIST_END', lst, re.S)}
    files = {os.path.basename(p).lower(): p for p in glob.glob(os.path.join(lcd_dir, '*.lcd'))}
    sounds = {}          # id -> dict
    for bank in BANKS:
        b = open(files[bank.lower() + '.lcd'], 'rb').read()
        n = struct.unpack_from('<i', b, 0)[0]
        ents = [struct.unpack_from('<iii', b, 4 + 12 * i) for i in range(n)]
        seqs = re.findall(r'ID\(\s*([^,]+?)\s*,\s*(\w+)\s*\).*?VAG\(\s*\d+,\s*\w+,\s*(\w+)\s*\).*?VAG_RATE\(\s*(\d+)\s*\)',
                          blocks[bank.lower()], re.S)
        assert len(seqs) == n, (bank, len(seqs), n)
        for k, (sid, size, off) in enumerate(ents):
            if size <= 0: continue
            name, sym, rate = seqs[k][1], seqs[k][2].lower(), int(seqs[k][3]) or 15625
            if rate == 15624: rate = 15625
            pcm = np.frombuffer(b[off:off + size], '<i2').astype(np.int32)
            h = hashlib.sha1(pcm.tobytes()).hexdigest()
            if sid in sounds:
                assert sounds[sid]['hash'] == h, ('id with two different samples', sid, name)
                continue
            sounds[sid] = dict(id=sid, name=name, sym=sym, bank=bank, rate=rate, pcm=pcm, hash=h)
    return sounds

def resample(pcm, rate):
    if rate == 15625: return pcm
    f = Fraction(rate, 15625).limit_denominator(4000)
    y = resample_poly(pcm.astype(np.float64), f.numerator, f.denominator)
    return np.clip(np.round(y), -32768, 32767).astype(np.int32)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('lcd_dir'); ap.add_argument('lst')
    ap.add_argument('--out', required=True); ap.add_argument('--report', required=True)
    ap.add_argument('--low-first', action='store_true', help='nibble order: low nibble first')
    ap.add_argument('--max-rate', type=int, default=0, help='cap the rate of resident sounds (Hz); events keep theirs')
    ap.add_argument('--events', required=True, help='event sound file (2048-byte aligned sounds)')
    ap.add_argument('--stage-bank', default='skgrave', help='stage sound bank (skgrave, skbridge)')
    ap.add_argument('--event-extra', action='append', default=[], help='also stream this sound from the events file')
    ap.add_argument('--rate-cap', action='append', default=[], help='NAME=HZ: lower rate cap for one resident sound')
    ap.add_argument('--banks', nargs='+', help='v202: these banks only (the select screen: select)')
    ap.add_argument('--drop', action='append', default=[], help='v189: leave this sound out (e.g. TS_WIND, mixed into the music instead)')
    a = ap.parse_args()
    high = not a.low_first
    BANKS[2] = a.stage_bank
    if a.banks: BANKS[:] = a.banks
    sounds = load_match(a.lcd_dir, a.lst)
    # identical samples under different ids share data
    data = bytearray(); by_hash = {}; entries = []; report = []
    evdata = bytearray(); ev_hash = {}
    for sid in sorted(sounds):
        s = sounds[sid]
        if s['name'] in UNUSED or s['name'] in a.drop: continue
        ev = s['name'] in EVENT or s['name'] in a.event_extra
        off = nbytes = 0
        if ev:
            key = (s['hash'], s['rate'])
            if key not in ev_hash:
                x = resample(s['pcm'], s['rate'])
                x = np.concatenate([x, np.zeros(16, np.int32)])
                x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
                enc = adp4_encode(x, high)
                ev_hash[key] = (len(evdata), len(enc))
                evdata += enc + bytes((-len(enc)) % 2048)
            off, nbytes = ev_hash[key]
        else:
            if a.max_rate and s['rate'] > a.max_rate: s['rate'] = a.max_rate
            for rc in a.rate_cap:
                nm, hz = rc.split('=')
                if s['name'] == nm and s['rate'] > int(hz): s['rate'] = int(hz)
            key = (s['hash'], s['rate'])
            if key not in by_hash:
                x = resample(s['pcm'], s['rate'])
                x = np.concatenate([x, np.zeros(16, np.int32)])
                x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)])
                enc = adp4_encode(x, high)
                by_hash[key] = (len(data), len(enc))
                data += enc
            off, nbytes = by_hash[key]
        entries.append((sid, priority(s['name']), 1 if ev else 0, s['rate'], off, nbytes))
        report.append(dict(id=sid, name=s['name'], sym=s['sym'], bank=s['bank'], rate=s['rate'],
                           priority=priority(s['name']), event=ev, offset=off, bytes=nbytes,
                           seconds=round(len(s['pcm']) / 15625, 3)))
    hdr = struct.pack('>4sIII', b'S167', len(entries), 16 + 16 * len(entries), 0 if high else 1)
    tab = b''.join(struct.pack('>HBBHHII', sid, pr, fl, rate, 0, off, nb) for sid, pr, fl, rate, off, nb in entries)
    blob = hdr + tab + bytes(data)
    open(a.out, 'wb').write(blob)
    open(a.events, 'wb').write(bytes(evdata))
    slot = max([e[5] for e in entries if e[2]] or [0])   # v202: the select bank has no event lines
    assert slot <= 20480, 'event line larger than the runtime slot (S167_SLOT)'
    print('events file', len(evdata), 'largest event', slot, 'slot', (slot + 2047) // 2048 * 2048)
    json.dump(dict(file_bytes=len(blob), data_bytes=len(data), entries=len(entries),
                   resident=sum(1 for e in entries if not e[2]), events=sum(1 for e in entries if e[2]),
                   max_id=max(e[0] for e in entries), sounds=report), open(a.report, 'w'), indent=1)
    print('entries', len(entries), 'data', len(data), 'file', len(blob), 'max id', max(e[0] for e in entries))

if __name__ == '__main__':
    main()
