"""v225: the arena sound banks without the fighters' own sounds, and a bank for each voice group and
each fighter, so a match loads only its two fighters' sounds (rt/rt_snd167.c s225_add).

  SND<ST>.BIN / EV<ST>.BIN   the arena's bank (audio167_assets/sdx2_216) less the fighters' resident sounds;
                             every roster fighter's announcer lines (<X> wins, <X> shows mercy) stay in EV
  V<group>.BIN               a voice group (grunts, screams): JH (Sub-Zero, Kung Lao), EB (Kano ...), SG (Sheeva)
  D<group>.BIN               its death scream: only finishers play it, so it loads as one starts
  X<group>.BIN               its yell while shaken: only Kano's shake (and Cyrax's net) plays it, so it loads
                             for that fighter's opponent
  S<fighter>.BIN             the fighter's special moves; the ones in SDX2 play on the SDX2 voice
  L<fighter>.BIN             v228: the same all in ADPCM (half the size), for a match short of memory (rt_snd167.c s228_tight)
The sounds already in the arena banks are copied byte for byte.
usage: python3 -I tools/fighter_snd225.py"""
import json, struct, sys, wave
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
import make_audio167 as m
from sdx2bank216 import sdx2_encode, ENC, LCD, LST

# fighter: (Win95 bank, output name, voice group, SDX2 special moves)
from who228 import WHO
ROSTER = [(w.bank, w.code, w.voice, w.sdx2) for k, w in sorted(WHO.items(), key=lambda x: (x[0] not in ('subzero', 'lao', 'kano', 'sheeva'), x[1].ft))]
ROSTER.append(('motaro', 'MO', 'MO', ()))   # v244: no voices of his own kind; his "wins" line only in the Balcony's bank (the Soul's)
ROSTER.append(('skfight', 'SK', 'HN', ('ST_SK_SHOULDER', 'ST_SK_PHOTON', 'ST_SK_KLANG1', 'ST_SK_KLANG2')))   # v245: Shao Kahn: a voice group of his own; his speeches in his arena's bank
BOSS = {'motaro', 'skfight'}
SPEECH = {'ST_SK_NEVER_WIN'}; DEATH = {'TS_DEATH_QUAKE'}   # v245: his fifth speech is with the others (EVKAHN); the quake belongs to his death
BOSS_LINES = {'motaro': ('SNDSOUL.BIN',), 'skfight': ()}   # v228: all fifteen
MAX_RATE = 11025


def bank(b):
    m.BANKS[:] = [b]; return m.load_match(LCD, LST)


def ents(b):
    n, base, order = struct.unpack('>III', b[4:16])
    return base, order, [list(struct.unpack('>HBBHHII', b[16 + 16 * k:32 + 16 * k])) for k in range(n)]


def write(path, es, order, get):
    """es: entries; get(e) -> the sample's bytes. Entries sharing (off, nb, tag) share data."""
    data = bytearray(); at = {}; out = b''
    for e in es:
        sid, pr, fl, rate, pad, off, nb = e[:7]
        if not fl & 1:
            d = get(e); key = (d, rate, fl & 4)
            if key not in at:
                data += bytes((-len(data)) % 4); at[key] = len(data); data += d
            off, nb = at[key], len(d)
        out += struct.pack('>HBBHHII', sid, pr, fl, rate, pad, off, nb)
    b = struct.pack('>4sIII', b'S167', len(es), 16 + 16 * len(es), order) + out + bytes(data)
    path.write_bytes(b); return len(b)


def enc_adp4(s, rate, high):
    x = m.resample(s['pcm'], rate); x = np.concatenate([x, np.zeros(16, np.int32)])
    x = np.concatenate([x, np.zeros((-len(x)) % 8, np.int32)]); return x


def main():
    out = R / 'audio225_assets'; out.mkdir(exist_ok=True)
    F = {b: bank(b) for b, *_ in ROSTER}; rand = set(bank('rand'))
    own = {i for f in F.values() for i, x in f.items() if x['name'].startswith(('GS_', 'ST_', 'WAV_TRK_', 'TS_DF')) or x['name'].endswith('_MERCY')} - rand
    common = {i for f in F.values() for i in f} - rand - own      # (stabs, klangs: in the arenas' banks if the first fighters needed them, else with the fighter)
    islines = lambda n: n.startswith('WAV_TRK_') or n.endswith('_MERCY')
    src = {}; report = {}
    LAUGH2 = [i for i, x in bank('rand').items() if x['name'] == 'TS_SK_LAUGH2'] or [i for i, x in bank('skgrave').items() if x['name'] == 'TS_SK_LAUGH2']; LAUGH2 = LAUGH2[0]
    for p in sorted((R / 'audio167_assets/sdx2_216').glob('SND*.BIN')):
        if p.name == 'SNDSEL.BIN': continue
        b = p.read_bytes(); base, order, es = ents(b)
        extra = {}; ev = bytearray((R / 'audio167_assets' / p.name.replace('SND', 'EV')).read_bytes())
        for e in es:
            if e[0] in own and not e[2] & 1:
                d = b[base + e[5]:base + e[5] + e[6]]
                assert src.setdefault(e[0], (e, d))[1] == d, ('differs between arenas', e[0])
        keep = [e for e in es if e[2] & 1 or e[0] not in own]; have = {e[0] for e in es}
        for bk, *_ in ROSTER:                                 # the new fighters' announcer lines
            if bk in BOSS and p.name not in BOSS_LINES[bk]: continue
            for s in F[bk].values():
                if s['id'] in have or not islines(s['name']): continue
                rate = s['rate']; d = m.adp4_encode(enc_adp4(s, rate, order == 0), order == 0)
                if len(d) > 18600: rate = rate * 18560 // len(d); d = m.adp4_encode(enc_adp4(s, rate, order == 0), order == 0); assert len(d) <= 18656, len(d)   # v228: Nightwolf's: the player's slot (S167_SLOT) is 18,688 B
                keep.append([s['id'], m.priority(s['name']), 1, rate, 0, len(ev), len(d)]); ev += d + bytes(-len(d) % 2048)
        if p.name == 'SNDKAHN.BIN':
            s = next(x for x in F['skfight'].values() if x['name'] == 'ST_SK_NEVER_WIN'); d = m.adp4_encode(enc_adp4(s, s['rate'], order == 0), order == 0); assert len(d) <= 18656
            # v245: his death (src/mkend.c shao_kahn_death_fx). MK3LIST.TXT: "RSND_BSM2 ;also loads TS_SK_LAST_HIT": one recording, two numbers
            hit = next(e for e in keep if e[0] == 149); extra[420] = b[base + hit[5]:base + hit[5] + hit[6]]; keep.append([420, 7, *hit[2:5], 0, hit[6]])
            pool = {**bank('rand'), **bank('skspcial'), **F['skfight'], **bank('fsmoke')}
            for i in (348, 349, 425, 426):        # the street's boom, the quake, his scream
                x = pool[i]; rate = min(x['rate'], MAX_RATE); extra[i] = m.adp4_encode(enc_adp4(x, rate, order == 0), order == 0); keep.append([i, 7 if i == 426 else 6, 0, rate, 0, 0, len(extra[i])])
            keep = [e for e in keep if e[0] != s['id']] + [[s['id'], 6, 1, s['rate'], 0, len(ev), len(d)]]; ev += d + bytes(-len(d) % 2048)
        if p.name in ('SNDSUBW.BIN', 'SNDBANK.BIN', 'SNDSOUL.BIN', 'SNDBELL.BIN'):   # v273: where a floor breaks: src/boom273.h
            x = bank('rand')[348]; assert 415 not in {e[0] for e in keep}
            d = m.adp4_encode(enc_adp4(x, MAX_RATE, order == 0), order == 0)
            keep.append([415, 6, 1, MAX_RATE, 0, len(ev), len(d)]); ev += d + bytes(-len(d) % 2048)
        if p.name == 'SNDSOUL.BIN':                          # v226: Noob's Dorfen uses the Soul's bank: "It's official. You suck."
            # two recordings: "It's official" (SKOFFICL.WAV, in no Win95 bank) and "You suck" (SKYOUSUK.WAV, sound 385),
            # one after the other at full length: the first one's own decay is the pause
            s = dict(next(x for x in bank('smokecod').values() if x['name'] == 'TS_SK_ITS_OFFICIAL'))
            w = wave.open(str(Path(LCD).parent / 'wav-aif/SKOFFICL.WAV')); assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (s['rate'], 1, 2)
            s['pcm'] = np.concatenate([np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(np.int32), np.asarray(s['pcm']).astype(np.int32)])
            d = m.adp4_encode(enc_adp4(s, s['rate'], order == 0), order == 0)
            keep.append([s['id'], 7, 1, s['rate'], 0, len(ev), len(d)]); ev += d + bytes(-len(d) % 2048)
        if p.name == 'SNDGRAVE.BIN':                         # as the Bridge: Shao Kahn's long laugh streams
            for e in keep:
                if e[0] == LAUGH2 and not e[2] & 1:
                    d = b[base + e[5]:base + e[5] + e[6]]; e[2] |= 1; e[5] = len(ev); ev += d + bytes(-len(d) % 2048)
        keep.sort(key=lambda e: e[0])
        n = write(out / p.name, keep, order, lambda e: extra.get(e[0]) or b[base + e[5]:base + e[5] + e[6]])
        (out / p.name.replace('SND', 'EV')).write_bytes(ev)
        report[p.name] = dict(before=len(b), after=n, events=len(ev))
    # fighters and voice groups
    def entry(s, sdx):
        if s['id'] in src: return src[s['id']][0], src[s['id']][1]
        rate = min(s['rate'], MAX_RATE); x = enc_adp4(s, rate, True)
        if s['name'] in sdx: return [s['id'], m.priority(s['name']), 4, rate, 0, 0, 0], sdx2_encode(x, ENC)
        return [s['id'], m.priority(s['name']), 0, rate, 0, 0, 0], m.adp4_encode(x, True)
    def entry228(s):
        rate = min(s['rate'], MAX_RATE); return [s['id'], m.priority(s['name']), 0, rate, 0, 0, 0], m.adp4_encode(enc_adp4(s, rate, True), True)
    groups = {}
    mates = {}                                                # v228: the robots' speech, sparks...: once, with their voices
    for bk, nm, g, sdx in ROSTER: mates.setdefault(g, []).append(set(F[bk]))
    shared = {g: set.intersection(*v) if len(v) > 1 else set() for g, v in mates.items()}
    for bk, nm, g, sdx in ROSTER:
        spec = {}
        for s in F[bk].values():
            if s['name'] in SPEECH | DEATH: continue
            if islines(s['name']) or s['name'].startswith('TS_DF'): 
                if s['name'].startswith('TS_DF') and s['id'] in src: spec[s['id']] = entry(s, sdx)
                continue
            e = entry(s, sdx)
            if s['name'].startswith('GS_DEATH'): groups.setdefault('D' + g, {})[s['id']] = e
            elif s['name'].startswith('GS_SHOOK'): groups.setdefault('X' + g, {})[s['id']] = e
            elif s['name'].startswith('GS_'): groups.setdefault('V' + g, {})[s['id']] = e
            elif s['id'] in shared[g]: groups.setdefault('V' + g, {})[s['id']] = e
            else: spec[s['id']] = e
        by_id = {s['id']: s for s in F[bk].values()}
        if bk == 'skfight':                                   # "ST_SK_LAUGH2 ;also loads ST_SK_LAUGH1" (MK3LIST.TXT): the same recording
            by_id[333] = dict(by_id[334], id=333); spec[333] = ([333, *spec[334][0][1:]], spec[334][1])
        groups['S' + nm] = spec          # v228: the same with every sound ADPCM: for a match short of memory
        groups['L' + nm] = {i: entry228(by_id[i]) if e[0][2] & 4 else e for i, e in spec.items()}
    for nm, d in groups.items():
        es = [d[i][0] for i in sorted(d)]; by = {i: d[i][1] for i in d}
        report[nm] = dict(bytes=write(out / (nm + '.BIN'), es, 0, lambda e: by[e[0]]), sounds=len(es), sdx2=[e[0] for e in es if e[2] & 4])
    (out / 'fighter_snd225_report.json').write_text(json.dumps(report, indent=1))
    for k, v in report.items(): print(k, v)


if __name__ == '__main__': main()
