#!/usr/bin/env python3
"""v243: the continue screen's and the GAME OVER page's files (rt/rt_cont243.inc).

  python3 tools/make_cont243.py [--out cont243_assets] [--preview DIR]

Doors: attract/BUYIN/MKBUYIN.TPG and .MOD (buyin_reference), palette BUYIN_p. Text: src/mktext.c's fonts, laid out as stringer()
and strnglen() do. GAME OVER: the Pit's background as do_background(BKGD_PIT_MOD) shows it (data/mkpit.s, its planes centred),
with the 15-point text. Sounds: buyin.lcd 353 and 354, gameover.lcd 435; the tune is BUYIN.RAW, PlayStation track 8 (the number in
the comment beside TRK_BUYIN in mksound.h).

CONT.BIN and OVER.BIN (big-endian): 'CN43', count, count * {u32 offset, u32 bytes, u16 w, u16 h, u32 rate}; each record starts on a
2048-byte block, so each can be read into memory of its own. Pictures: rate 6 = coded 6-bit rows (palette first record), 16 = plain
16-bit rows (0 = see-through). BUYIN.BIN, OVERT.BIN: mono SDX2, 22,050 Hz, whole 4096-byte chunks."""
import argparse, re, struct, subprocess, sys
from pathlib import Path
import numpy as np
from scipy.signal import resample_poly
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import make_ladder241 as L
import make_audio167 as A
WIN = '/home/claude/mk3src_raw/source_windows_final_7_29_96/sound'

# ---------------------------------------------------------------- text
class Text:
    def __init__(s):
        import make_text164 as mt
        s.idx = mt.font_index(); t = (ROOT / 'src/mktext.c').read_text(errors='replace'); s.f = {}
        for num, name, macro in ((0, 'font15_panel_info', 'FONT15'), (2, 'font7N_panel_info', 'FONT7N')):
            b = t[t.index('FNTTPAGE ' + name):]; b = b[:b.index('};')]
            s.f[num] = [tuple(map(int, x)) for x in re.findall(r'\{%s_XOFF\+(\d+),%s_YOFF\+(\d+),(\d+),(\d+)\}' % (macro, macro), b)]
            assert len(s.f[num]) == 0x5d - 0x20, (name, len(s.f[num]))
        s.pal = np.zeros((16, 3), np.float32)
        for i, c in enumerate(mt.WHITE_P[:16]): s.pal[i] = (c & 31, (c >> 5) & 31, (c >> 10) & 31)
    def glyph(s, font, c): return s.f[font][ord(c) - 0x21]
    def pix(s, font, c):
        u, v, w, h = s.glyph(font, c); return np.array([[s.idx(v + j, u + i) for i in range(w)] for j in range(h)], np.uint8).reshape(h, w)
    def lay(s, font, spacing, x, y, string):
        """centred: each letter's place, stringer()'s way"""
        g = lambda c: s.glyph(font, c); H = g('H'); sx, sy = (8, 16) if font == 0 else (H[2] >> 1, H[3] + (H[3] >> 1)); out = []
        for k, line in enumerate(string.split('\r')):
            n = sum(spacing + (sx if c == ' ' else g('2' if c == '1' else c)[2]) for c in line); px = x - n // 2
            for c in line:
                if c == ' ': px += sx + spacing; continue
                out.append((px, y + k * sy, s.pix(font, c))); px += spacing + g('2' if c == '1' else c)[2]
        return out
    def draw(s, letters, shadow=True):
        """(rgb, mask, left, top) of the letters with their black copies one pixel right and down behind them"""
        x0 = min(a[0] for a in letters); y0 = min(a[1] for a in letters)
        W = max(a[0] + a[2].shape[1] for a in letters) + 1 - x0; H = max(a[1] + a[2].shape[0] for a in letters) + 1 - y0
        rgb = np.zeros((H, W, 3), np.float32); m = np.zeros((H, W), bool)
        for d in ((1, 0) if shadow else (0,)):
            for x, y, p in letters:
                q = p != 0; a = slice(y - y0 + d, y - y0 + d + p.shape[0]); b = slice(x - x0 + d, x - x0 + d + p.shape[1])
                rgb[a, b][q] = 0 if d else s.pal[p][q]; m[a, b] |= q
        return rgb, m, x0, y0

# ---------------------------------------------------------------- the kombat kodes' messages (v252)
KODES = """THROWING DISABLED|BLOCKING DISABLED|PLAYER 1 HALF POWER|PLAYER 2 HALF POWER|DARK KOMBAT|QUASI-RANDPER KOMBAT|HOLD FLIPPERS DURING CASINO RUN|PLAYER 1 QUARTER POWER|
PLAYER 2 QUARTER POWER|YOU ARE ENTERING THE LAND OF RELLIM|WINNER OF THIS ROUND BATTLES MOTARO|WINNER OF THIS ROUND BATTLES SHAO KAHN|WINNER OF THIS ROUND BATTLES NOOB SAIBOT|
NO FEAR = EB BUTTON, SKYDIVE, MAX COUNTDOWN|NO POWERBARS|FAST UPPERCUT RECOVERY ENABLED|UNLIMITED RUN|PSYCHO KOMBAT|THERE IS NO KNOWLEDGE THAT IS NOT POWER|WINNER OF THIS ROUND BATTLES SMOKE|
COMBO SYSTEM DISABLED|SUPER RUN JUMPS|SPECIAL MOVES DISABLED|PLAYER 1 INFLICTS HALF DAMAGE|PLAYER 2 INFLICTS HALF DAMAGE|INFLICT HALF DAMAGE|REGENERATING POWERBARS|SUPER ENDURANCE|REAL KOMBAT""".replace('\n', '').split('|')
def sting(tool):
    """v273: TS_PLAY_BUY, "player buys in" (src/mksound.c 3b): in no Win95 bank, its recording is COOLTEND.WAV"""
    import wave
    w = wave.open(WIN + '/wav-aif/COOLTEND.WAV'); assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (15625, 1, 2)
    x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(np.float64); x[-64:] *= np.linspace(1, 0, 64)
    x = np.concatenate([np.zeros(32), clip(x), np.zeros(32 + (-(len(x) + 64)) % 8)]).astype(np.int16); return bytes(squash(x, tool))
def kodes(T, path, tool):
    """src/mkr1.c's messages in the order of round_1_jumps, each on a block: width, height, words a row, 0; sixteen colours; coded 4-bit rows"""
    out = bytearray(); assert len(KODES) == 29; wide = 0
    for s in KODES:
        for sp in (2, 1, 0):
            rgb, m, x, y = T.draw(T.lay(2, sp, 160, 0, s))
            if m.shape[1] <= 304: break
        v = L.rgb16(rgb, m); h, w = v.shape; wide = max(wide, w); c = sorted(set(v.ravel()) - {0}); assert len(c) < 16, len(c)
        ix = np.zeros((h, (w + 7) // 8 * 8), np.uint8)
        for i, k in enumerate(c): ix[:, :w][v == k] = i + 1
        d = struct.pack('>4H', w, h, ix.shape[1] // 8, 0) + struct.pack('>16H', *(([0] + [int(k) for k in c]) + [0] * 16)[:16]) + (ix[:, ::2] << 4 | ix[:, 1::2]).tobytes()
        assert len(d) <= 2048, (s, len(d)); out += d + bytes(2048 - len(d))
    # v273: src/mkmain.c barge_in_message (data/mktextdt.s txt_p1_entered, pf_entered): 2 bits: 1 the black copy behind, 2 the letters, whose one colour flashes
    for n in (1, 2):
        let = T.lay(0, 0, 160, 0, 'PLAYER %d HAS ENTERED\rTHE TOURNAMENT !' % n); rgb, m, x, y = T.draw(let); h, w = m.shape; ix = np.zeros((h, (w + 15) // 16 * 16), np.uint8); ix[:, :w][m] = 1
        for a, b, p in let: ix[b - y:b - y + p.shape[0], a - x:a - x + p.shape[1]][p != 0] = 2
        d = struct.pack('>4H', w, h, ix.shape[1] // 16, 2) + struct.pack('>16H', 0, 1, 31, *[0] * 13) + (ix[:, ::4] << 6 | ix[:, 1::4] << 4 | ix[:, 2::4] << 2 | ix[:, 3::4]).tobytes()
        assert len(d) <= 2048, len(d); out += d + bytes(2048 - len(d))
    s = sting(tool); assert len(out) == 31 * 2048; (ROOT / 'rt/sting273.h').write_text('#define STING273_BYTES %d   /* tools/make_cont243.py: CONT/KODE.BIN, from block 31 on */\n#define STING273_RATE 15625\n' % len(s)); out += s + bytes(-len(s) % 2048)
    path.write_bytes(out); return len(out), 'bytes, the widest %d' % wide

# ---------------------------------------------------------------- doors
def doors(art):
    pages = L.tpg(ROOT / 'buyin_reference/MKBUYIN.TPG'); assert len(pages) == 3
    t = (ROOT / 'buyin_reference/MKBUYIN.MOD').read_text(errors='replace').replace('\r', '')
    def table(n):
        b = t[t.index('\n' + n + ':') + len(n) + 2:].split(';CNOP')[0]
        return [[int(x[:-1], 16) if x.endswith('H') else int(x) for x in re.split(r',\s*', m.strip())] for m in re.findall(r'DW\s+(.*)', b)]
    hdr = table('mkbuyin_HDR'); res = {}
    for name, blk, keep, x0 in (('TOP', 'buyintop_BLK', lambda z: z != 100, 15), ('RIM', 'buyintop_BLK', lambda z: z == 100, 15), ('BOTTOM', 'buyinbot_BLK', lambda z: True, 18)):
        im = np.zeros((200, 400), np.uint8)
        for _, (x, y, z, f, h) in sorted(((i, b) for i, b in enumerate(table(blk)) if keep(b[2])), key=lambda e: (e[1][2], e[1][1], -e[0])):
            p, u, v, w, hh = hdr[h]; assert f == 0
            c = pages[p][v:v + hh, u:u + w]; q = c != 0; im[y:y + hh, x:x + w][q] = c[q]
        im = im[:, x0:x0 + 320]; r = np.flatnonzero(im.any(1)); im = im[r[0]:r[-1] + 1]; res[name] = (im, int(r[0]))
    assert max(int(a.max()) for a, _ in res.values()) < 32
    return res, art.pal('BUYIN_p')

def pack6(im):
    h, w = im.shape; assert w % 16 == 0
    bits = np.unpackbits(im[:, :, None], axis=2)[:, :, 2:].reshape(h, -1); return np.packbits(bits, axis=1).tobytes()

# ---------------------------------------------------------------- the Pit
def pit(text):
    lab = L.labels(ROOT / 'data/mkpit.s'); pal = L.labels(ROOT / 'data/mkpalrgb.s'); pages = L.tpg(ROOT / 'pit_reference/MULTI.TPG'); num = L.num
    hdr = [num(x) for x in lab['throne2x_HDR']]; clt = pal['MKTHRONE_CLT']; can = np.zeros((240, 320, 3), np.float32)
    def colours(n):
        v = pal.get(n) or lab[n]; k = num(v[0]); a = np.zeros((256, 3), np.float32)
        for i, x in enumerate(v[1:k + 1]): x = num(x); a[i] = (x & 31, (x >> 5) & 31, (x >> 10) & 31)
        return a
    s16 = lambda v: v - 65536 if v > 32767 else v; mod = lab['pit_module']; at = {}
    for i, t in enumerate(mod):
        if re.fullmatch(r'MKPIT\dBMOD', t) and t not in at: at[t] = [s16(eval(x)) for x in mod[i + 1:i + 3]]
    assert at['MKPIT1BMOD'] == [24, -30], at
    for plane in ('MKPIT4BMOD', 'MKPIT3BMOD', 'MKPIT2BMOD', 'MKPIT1BMOD'):      # dlists_pit, back to front
        m = lab[plane]; world = (num(m[0]) - 320) // 2; b = [num(x) for x in lab[m[3]]]; ox, oy = at[plane]
        for i in sorted(range(num(m[2])), key=lambda i: (b[i * 5 + 2], b[i * 5 + 1], -i)):
            x, y, z, f, h = b[i * 5:i * 5 + 5]; p, u, v, w, hh = hdr[h * 5:h * 5 + 5]; c = pages[p][v:v + hh, u:u + w]
            if f & 0x10: c = c[:, ::-1]
            if f & 0x20: c = c[::-1]
            sx, sy = x + ox - world, y + oy; a, b2, e, g = max(0, sx), max(0, sy), min(320, sx + w), min(240, sy + hh)
            if a >= e or b2 >= g: continue
            c = c[b2 - sy:g - sy, a - sx:e - sx]; q = c != 0; can[b2:g, a:e][q] = colours(clt[f >> 8])[c][q]
    rgb, m, x, y = text.draw(text.lay(0, -1, 160, 74, 'GAME OVER')); h, w = m.shape; can[y:y + h, x:x + w][m] = rgb[m]
    return can

# ---------------------------------------------------------------- sound
def squash(x, tool, *arg): return subprocess.run([tool, *arg], input=x.astype('<i2').tobytes(), capture_output=True, check=True).stdout
def clip(x): return np.clip(np.rint(x), -32768, 32767)
def door_sounds(tool):
    A.BANKS[:] = ['buyin']; t = A.load_match(WIN + '/lcd', WIN + '/MK3SOUND.LST'); out = []
    # v257: both in SDX2 on one voice (the closing was ADPCM without tools/preroll205.py's lead-in: static on the user's FZ-1). The
    # doors close for 66 fields: the slam takes the closing's place then and has the rest of it mixed in; both quieter by the same
    # factor so that the sum fits, and C243_GAIN makes up for it
    a, b = (t[i]['pcm'].astype(np.float64) for i in (353, 354)); r = t[353]['rate']; assert r == t[354]['rate']
    m = b.copy(); rest = a[r * 66 // 60:]; m[:len(rest)] += rest; k = min(1, 32000 / max(np.abs(a).max(), np.abs(m).max()))
    for x in (a * k, m * k):
        f = min(64, len(x)); x[-f:] *= np.linspace(1, 0, f)
        x = np.concatenate([np.zeros(32), clip(x), np.zeros(32 + (-(len(x) + 64)) % 8)]).astype(np.int16)
        out.append((bytes(squash(x, tool)), 0, r))
    out.append(int(np.ceil(256 / k)))
    return out
def tune(x, tool):
    x = resample_poly(x, 1, 2); f = min(1100, len(x)); x[-f:] *= np.linspace(1, 0, f)
    x = np.concatenate([clip(x), np.zeros(2205 + (-(len(x) + 2205)) % 4096)]); return squash(x, tool, '1')

def write(path, recs):
    d = struct.pack('>4sI', b'CN43', len(recs)); at = 2048; body = b''
    for b, w, h, r in recs: d += struct.pack('>IIHHI', at + len(body), len(b), w, h, r); body += b + bytes(-len(b) % 2048)
    path.write_bytes(d + bytes(2048 - len(d)) + body); return 2048 + len(body)

def raw16(rgb, mask):
    a = L.rgb16(rgb, mask); a = np.pad(a, ((0, 0), (0, a.shape[1] & 1))); return a.astype('>u2').tobytes(), rgb.shape[1], rgb.shape[0], 16

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=str(ROOT / 'cont243_assets')); p.add_argument('--preview')
    p.add_argument('--track', default='/home/claude/mk3disc_raw/Mortal Kombat 3 (USA) (Track 08).bin')
    p.add_argument('--squashsnd', default='/home/claude/work/squashsnd215'); p.add_argument('--sdx2enc', default='/home/claude/work/sdx2enc'); a = p.parse_args()
    o = Path(a.out); o.mkdir(exist_ok=True); art = L.Art(); T = Text(); d, pal = doors(art); recs = []; ids = []; places = []
    q = L.rgb16(pal[:32].astype(np.float32)[None], np.arange(32)[None] > 0)[0]; recs.append((q.astype('>u2').tobytes(), 32, 1, 0)); ids.append('PAL')
    for n in ('TOP', 'RIM', 'BOTTOM'): im, y = d[n]; recs.append((pack6(im), 320, im.shape[0], 6)); ids.append(n); places.append((n, 0, y))
    *snd, gain = door_sounds(a.squashsnd)
    for n, (s, adp4, rate) in zip(('CLOSE', 'SLAM'), snd): recs.append((s, adp4, 0, rate)); ids.append(n)
    msg = T.draw(T.lay(2, 2, 84, 155, 'PLAYER 1') + T.lay(0, -1, 84, 168, 'PRESS START\rTO KONTINUE')); recs.append(raw16(*msg[:2])); ids.append('MSG'); places.append(('MSG',) + msg[2:])
    for k in range(9): m = T.draw(T.lay(2, 2, 84, 200, 'KREDITS %d' % k)); recs.append(raw16(*m[:2])); ids.append('KRED%d' % k); places.append(('KRED%d' % k,) + m[2:])
    for k in range(10): m = T.draw([(77, 212, T.pix(0, str(k)))], False); recs.append(raw16(*m[:2])); ids.append('NUM%d' % k)
    # v251: player 2's side, and PRESS START TO JOIN IN for whoever is not in (mkbuyin.c get_buyin_msg): places for player 1's side, all but MSG2 are used on both
    for n, head, s in (('MSG2', 'PLAYER 2', 'PRESS START\rTO KONTINUE'), ('JOIN', 'PLAYER 1', 'PRESS START\rTO\rJOIN IN'), ('JOIN2', 'PLAYER 2', 'PRESS START\rTO\rJOIN IN')):
        m = T.draw(T.lay(2, 2, 84, 155, head) + T.lay(0, -1, 84, 168, s)); recs.append(raw16(*m[:2])); ids.append(n); places.append((n,) + m[2:])
    places.append(('NUM', 77, 212)); size = write(o / 'CONT.BIN', recs)
    page = pit(T); osize = write(o / 'OVER.BIN', [raw16(page[y:y + 60], np.ones((60, 320), bool)) for y in range(0, 240, 60)])
    x = np.fromfile(a.track, '<i2').reshape(-1, 2)[88200:].astype(np.float64).mean(1); b = tune(x, a.sdx2enc); (o / 'BUYIN.BIN').write_bytes(b)
    A.BANKS[:] = ['gameover']; e = A.load_match(WIN + '/lcd', WIN + '/MK3SOUND.LST')[435]; assert e['rate'] == 44100
    g = tune(e['pcm'].astype(np.float64), a.sdx2enc); (o / 'OVERT.BIN').write_bytes(g)
    (ROOT / 'rt/cont243_ids.h').write_text('/* tools/make_cont243.py: records of CONT.BIN, and where its pictures go before the world\'s place (6, 4) is taken off */\n' +
        '#define C243_GAIN %d   /* the door sounds, 256: as the fight\'s */\n' % gain + ''.join('#define C243_%s %d\n' % (n, i) for i, n in enumerate(ids)) + ''.join('#define C243_%s_X %d\n#define C243_%s_Y %d\n' % (n, x, n, y) for n, x, y in places))
    print('CONT.BIN', size, 'bytes,', len(recs), 'records; OVER.BIN', osize, '; BUYIN.BIN %d bytes %.1f s; OVERT.BIN %d bytes %.1f s' % (len(b), len(b) / 22050, len(g), len(g) / 22050))
    print('KODE.BIN', kodes(T, o / 'KODE.BIN', a.squashsnd))
    if a.preview:
        import cv2
        c = np.full((240, 320, 3), 128, np.float32)
        def put(im, x, y, m):
            h, w = m.shape
            for j in range(h):
                for i in range(w):
                    if m[j, i] and 0 <= y + j < 240 and 0 <= x + i < 320: c[y + j, x + i] = im[j, i] * 8
        for n, dy in (('BOTTOM', 101 - 4 - 6 + 3), ('RIM', -19 - 4 + 6 + 3), ('TOP', -19 - 4 + 6 + 3)): im, y = d[n]; put(pal[im].astype(np.float32), 0, y + dy, im != 0)
        for m in (msg, T.draw(T.lay(2, 2, 84, 200, 'KREDITS 4')), T.draw([(77, 212, T.pix(0, '9'))], False)): put(m[0], m[2] - 6, m[3] - 4 - 6 + 3, m[1])
        cv2.imwrite(a.preview + '/cont.png', cv2.resize(np.hstack([c, page * 8])[:, :, ::-1].astype(np.uint8), None, fx=2, fy=2, interpolation=0))
