#!/usr/bin/env python3
"""v247: the boot picture, the title page and the attract pages (launch/title247.c), from the Win95 source; src/mkamode.c amode()
says which and in what order.

  python3 tools/make_title247.py [--preview DIR]

title247_assets/:
  BannerScreen   the 3DO's boot picture: black (see P_BBNS)
  PAGES.BIN      whole screens as the display stores them (tools/make_end246.py screen()), in the order of the P_ numbers
  TITLE.BIN      the letters that are drawn over a page and the voices, in END.BIN's form
  MUSOPT.BIN     FASTATTR.RAW (TRK_OPT_ATTRACT, track 5), the menus' tune, whole pieces of 32 KB so that it loops
  MUSATTR.BIN    SLOWATTR.RAW (TRK_ATTRACT, PlayStation track 4): mono SDX2, 22,050 Hz
launch/title247_ids.h"""
import argparse, re, struct, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / 'tools'))
import make_end246 as E, make_ladder241 as L, make_cont243 as C
A = E.ASM / 'attract'; REF = 'attract_reference/'; UP = 12       # the logo 12 rows higher than the original's: PRESS START goes under it
STORY = [('MKSTRY2', 'STORY2/MULTI', 'story2a'), ('MKSTRY2', 'STORY2/MULTI', 'story2b'), ('MKSTRY2', 'STORY2/MULTI', 'story2c'), ('MKSTRY3', 'STORY3/MULTI', 'story3a'), ('MKSTRY3', 'STORY3/MULTI', 'story3b'),
         ('MKSTRY3', 'STORY3/MULTI', 'story3c'), ('MKSTRY3', 'STORY3/MULTI', 'story3d'), ('MKKNSTRY', 'KANOSTOR/ESCAPE', 'storykn'), ('MKSZSTRY', 'SZSTORY/SUBROBO', 'storysz'), ('MKLKSTRY', 'LKSTORY/KANGKUNG', 'storylk')]
BIO = [('KANO/KANO', 'kano'), ('SONYA/SONYA', 'sonya'), ('JAX/JAX', 'jax'), ('INDIAN/INDI', 'ind'), ('SUBZERO/SUB', 'sub'), ('SWAT/COP', 'swat'), ('LIA/SIN', 'lia'), ('ROBO1/SEK', 'robo1'), ('ROBO2/CYRAX', 'robo2'), ('LAO/KUNG', 'lao'),
       ('TUSK/KAB', 'tusk'), ('FEMGORO/SHEVA', 'sg'), ('SHANG/SHANG', 'st'), ('LKANG/KANG', 'lk')]
CURSOR, RUB = 355, 386                                             # TS_P1_CURS (mkopt.c tsound(0x0c)); TS_DF_FROSTY (mkhstd.c tsound(0x1c))
NAMES = list(range(359, 373))                                    # triple_sndtab 0x28 ...: TS_SK_KANO to TS_SK_LKANG


def page(asm, tpg, mod, up=0, deep=None, mid=None):
    s = E.Scene(REF + asm + '.s', A / tpg); v = s.lab[mod + '_module']; o = np.zeros((240, 320), int)
    i = next(i for i, t in enumerate(v) if t.endswith('BMOD'))
    if deep is not None:                                    # only the blocks at this depth
        b = s.lab[s.lab[v[i]][3]]; n = [b[k:k + 5] for k in range(0, len(b), 5)]; n = [q for q in n[:E.num(s.lab[v[i]][2])] if E.num(q[2]) == deep]; s.lab[s.lab[v[i]][3]] = sum(n, []); s.lab[v[i]][2] = str(len(n))
    X, Y = E.s16(eval(v[i + 1]) & 0xffff), E.s16(eval(v[i + 2]) & 0xffff) - up
    if mid is not None:                                     # v272: the words (depth 70) with their middle here; in the source they stand up to 10 columns to its left
        m = s.lab[v[i]]; b = s.lab[m[3]]; n = [b[k:k + 5] for k in range(0, E.num(m[2]) * 5, 5)]; words = [q for q in n if E.num(q[2]) == 70]; assert 1 <= len(words) <= 2
        s.lab[m[3]] = sum(words, []); m[2] = str(len(words)); z = np.zeros((240, 320), int); s.plane(z, v[i], X, Y); c = np.nonzero(z.any(0))[0]; dx = round(mid - (int(c[0]) + int(c[-1])) / 2)
        n = [[str(E.num(q[0]) + dx), *q[1:]] if E.num(q[2]) == 70 else q for q in n]; s.lab[m[3]] = sum(n, []); m[2] = str(len(n))
        print(mod, 'words', int(c[0]), int(c[-1]), 'moved', dx)
    s.plane(o, v[i], X, Y); return o

def rayden():
    """v266: the source's picture is 218 rows, from row 16 on, with black above and below: here it is 240 high (and as much wider), and the
    words, 204 rows, stand in the middle beside it"""
    from PIL import Image
    s = E.Scene(REF + 'MKTITLE.s', A / 'TITLE/MULTI.TPG'); m = s.lab['raid2modBMOD']; b = s.lab[m[3]]; three = [b[k:k + 5] for k in range(0, 15, 5)]
    def some(blocks, x, y):
        s.lab[m[3]] = sum(blocks, []); s.lab['raid2modBMOD'][2] = str(len(blocks)); o = np.full((240, 320), -1); s.plane(o, 'raid2modBMOD', x, y); return o
    p = np.maximum(some(three[:2], -14, -8), 0)[:218, :124]; rgb = np.stack([p & 31, p >> 5 & 31, p >> 10 & 31], -1).astype(np.float32); w = round(124 * 240 / 218)
    big = np.stack([np.asarray(Image.fromarray(rgb[..., c]).resize((w, 240), Image.BICUBIC)) for c in range(3)], -1)
    o = np.zeros((240, 320), int); o[:, :w - 2] = E.tint(np.clip(big, 0, 31))[:, 2:]
    t = some(three[2:], -16, 2); o[t > 0] = t[t > 0]; return o

def wide(s): g = lambda c: E.T.glyph(1, c); return sum((g('H')[2] >> 1) if c == ' ' else g('2' if c == '1' else c)[2] for c in s)
def left(x, y, s): return at(x, y, s, 0)
def right(x, y, s): return at(x, y, s, 2)
def at(x, y, s, j):
    """a line of the small font (justify: 0 left, 2 right)"""
    a = E.T.lay(1, 0, 0, y, s); g = lambda c: E.T.glyph(1, c); H = g('H'); n = sum((H[2] >> 1) if c == ' ' else g('2' if c == '1' else c)[2] for c in s); d = n // 2 + x - (n if j else 0)
    return [(px + d, py, p) for px, py, p in a]

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--preview'); ap.add_argument('--squashsnd', default='/home/claude/work/squashsnd215'); ap.add_argument('--sdx2enc', default='/home/claude/work/sdx2enc')
    ap.add_argument('--tool', default='/home/claude/devkit/3do-devkit-master/bin/tools/linux/3dt'); ap.add_argument('--track', default='/home/claude/mk3disc_raw/Mortal Kombat 3 (USA) (Track 04).bin'); a = ap.parse_args()
    O = R / 'title247_assets'; O.mkdir(exist_ok=True); E.add_font7(); txt = E.strings(); pg = []; H = []
    def add(name, o): H.append('#define P_%s %d' % (name, len(pg))); pg.append(o)
    logo = page('MKTITLE', 'TITLE/MULTI.TPG', 'title', UP); add('TITLE', logo)
    b = (A / 'TITLE/LEGAL.BMP').read_bytes(); off, = struct.unpack_from('<I', b, 10); w, h = struct.unpack_from('<ii', b, 18); assert (w, h, b[28]) == (320, 240, 8)
    pal = np.frombuffer(b, np.uint8, 1024, 54).reshape(256, 4).astype(int); ix = np.frombuffer(b, np.uint8, w * h, off).reshape(h, w)[::-1]; q = pal[ix] >> 3; add('LEGAL', q[..., 2] | q[..., 1] << 5 | q[..., 0] << 10)
    add('RAIDEN', rayden())
    s = E.Scene(REF + 'MKVERSE.s', A / 'VS/STEELVS.TPG'); o = np.zeros((240, 320), int); s.plane(o, 'STEELMODBMOD', -2, 7)          # print_rankings: mkmain.c factory_initials
    g = E.T.glyph(1, 'H'); step = 4 + g[3] + (g[3] >> 1); let = E.T.lay(1, 0, 160, 16, 'LONGEST WINNING STREAKS')
    # the names and the wins are drawn over it (launch/title247.c ranks()): launch/streak270.h has the ones it starts with
    for i in range(10): let += right(40, i * step + 40, '%d.' % (i + 1)) + right(264, i * step + 40, '  WINS IN A ROW')
    E.print_on(o, let, False); add('RANK', o); H.append('#define RANK_Y 40\n#define RANK_STEP %d\n#define RANK_NAME 60\n#define RANK_WINS %d' % (step, 264 - wide('  WINS IN A ROW')))
    o = page('MKCOIN', 'COIN/MK3COIN.TPG', 'coin'); E.print_on(o, E.T.lay(0, -1, 160, 96, 'KREDITS 5')[:7], True); E.print_on(o, E.T.lay(0, -1, 160, 210, 'PRESS START'), True); add('KREDITS', o)      # coin_page; v265: the number is drawn over it
    for k, (x, y, z) in enumerate(STORY): add('STORY%d' % k, page(x, 'STORY/%s.TPG' % y, z, mid=159.5))
    # v248: the start screen: the kredits page's stone and logo without its words, and the bare stone (its tiles are at depth 64)
    add('STONE', page('MKCOIN', 'COIN/MK3COIN.TPG', 'coin')); add('PLAIN', page('MKCOIN', 'COIN/MK3COIN.TPG', 'coin', deep=64))
    for k, (y, z) in enumerate(BIO): add('BIO%d' % k, page('MKBIODT', 'BIO/%sBIO.TPG' % y, z + 'bio', mid=204))      # (the stone goes from 102 to 306)
    own = sorted((R / 'title247_reference').glob('boot.*')); boot = logo
    if own:
        from PIL import Image
        i = Image.open(own[0]).convert('RGB'); k = min(320 / i.width, 240 / i.height); i = i if i.size == (320, 240) else i.resize((round(i.width * k), round(i.height * k)), Image.LANCZOS)
        c = Image.new('RGB', (320, 240)); c.paste(i, ((320 - i.width) // 2, (240 - i.height) // 2)); boot = E.tint(np.asarray(c).astype(float) * 31 / 255)
    add('BBNS', boot)
    # mkhstd.c enter_initials: the red gradient, the words, the alphabet and the rub
    for k in (1, 2):
        o = np.zeros((240, 320), int); E.Scene('end_reference/MKGRAD.s', E.ASM / 'attract/GRADIENT/GRADIENT.TPG').plane(o, 'redmodBMOD', -14, -8); E.print_on(o, E.T.lay(1, 0, 160, 23, txt['txt_p%d_enter' % k]), True); E.print_on(o, E.T.lay(1, 0, 160, 200, txt['txt_enter_your']), True)
        for i, ch in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ-'): E.print_on(o, E.T.lay(0, -1, 74 + 20 * (i % 9), 80 + 21 * (i // 9), ch), False)
        add('INIT%d' % k, o)
    (O / 'PAGES.BIN').write_bytes(b''.join(E.screen(o) for o in pg))
    old = (R / 'title247_reference/BannerScreen.head').read_bytes(); assert old[:9] == b'\x01APPSCRN\0' and len(old) == 24
    # v251: the console draws its boot picture as it reads it, from the top down: that one is black, and the title program shows the real
    # one at once, faded in and out (P_BBNS; the logo's page without a title247_reference/boot.png, .jpg ...)
    data = old + bytes(153600)
    (O / 'BannerScreen').write_bytes(data + bytes(64))        # the last 64 bytes: its signature
    subprocess.run([a.tool, 'sign-file', '--replace', '--write', str(O / 'BannerScreen')], check=True, stdout=subprocess.DEVNULL)
    p = E.Pack(); H.append('#define T_START %d' % p.text(1, 0, 160, 214, 'PRESS START', True, 'text'))
    q = [p.text(1, 0, E.SCX(0xc8), E.SCY(0x70), txt[n], False, 'text') for n in ('txt_quote1', 'txt_quote3', 'txt_quote4')]; H.append('#define T_QUOTE %d' % q[0]); assert q == [q[0], q[0] + 1, q[0] + 2]
    # v248: the letters of the menus (the 15 point font), white, then gold; the sliders' three colours
    let = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+'; first = len(p.pic); wd = []
    plus = np.zeros((9, 9), np.uint8); plus[3:6, :] = 3; plus[:, 3:6] = 3
    for gold in (0, 1):
        for ch in let:
            pix = E.T.pix(0, ch) if ch != '+' else np.pad(plus, ((3, 0), (1, 1))); rgb, m, X, Y = E.T.draw([(0, 0, pix)], True)
            if gold: rgb = rgb * np.array([1.0, .82, .12], np.float32)
            i = p.pic and p.picture(p.flat(np.where(m, E.tint(rgb), -1), X, Y, 'text'))
            if not gold: wd.append((E.T.glyph(0, '2' if ch == '1' else ch)[2] if ch != '+' else pix.shape[1]) - 1)
    H.append('#define G_WHITE %d\n#define G_GOLD %d\nstatic const char g_c[] = "%s";\nstatic const u8 g_w[%d] = {%s};' % (first, first + len(let), let, len(let), ','.join(map(str, wd))))
    H.append('#define B_BLACK %d      /* 8 x 8 of one colour: black, white, gold */' % p.picture(p.flat(np.zeros((8, 8), int) + 0x0421, 0, 0, 'text')))
    p.picture(p.flat(np.zeros((8, 8), int) + 0x7fff, 0, 0, 'text')); p.picture(p.flat(np.zeros((8, 8), int) + (31 | 25 << 5 | 4 << 10), 0, 0, 'text'))
    p.picture(p.flat(np.zeros((8, 8), int) + (31 | 16 << 5), 0, 0, 'text'))      # and boxme's orange
    # v265: the kredits page's number, 1 to 8, where the 5 was
    x5, y5, _ = E.T.lay(0, -1, 160, 96, 'KREDITS 5')[7]; q = []
    for k in range(1, 9):
        rgb, m, X, Y = E.T.draw([(x5, y5, E.T.pix(0, str(k)))], True); q.append(p.picture(p.flat(np.where(m, E.tint(rgb), -1), X, Y, 'text')))
    H.append('#define T_KRED %d       /* and on: the number 1 to 8 on the kredits page */' % q[0]); assert q == list(range(q[0], q[0] + 8))
    # the winning streaks: the table's letters and numbers, and the initials as they are entered
    def one(a): rgb, m, X, Y = E.T.draw(a, False); return p.picture(p.flat(np.where(m, E.tint(rgb), -1), X, Y, 'text'))
    abc = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'; q = [one(left(0, 0, c)) for c in abc + '0123456789']; H.append('#define T_SMALL %d      /* A to Z, 0 to 9, and how wide each is */\nstatic const u8 r_w[36] = {%s};' % (q[0], ','.join(str(wide(c)) for c in abc + '0123456789')))
    q = [one(E.T.lay(0, -1, 0, 0, c)) for c in abc]; H.append('#define T_BIG %d' % q[0])
    C.A.BANKS[:] = ['buyin']; rub = C.A.load_match(C.WIN + '/lcd', C.WIN + '/MK3SOUND.LST')[RUB]; C.A.BANKS[:] = ['select']; bank = C.A.load_match(C.WIN + '/lcd', C.WIN + '/MK3SOUND.LST'); bank[RUB] = rub
    for n in NAMES + [352, CURSOR, RUB]:
        e = bank[n]; x = e['pcm'].astype(np.float64); r = e['rate']
        f = min(64, len(x)); x[-f:] *= np.linspace(1, 0, f); x = np.concatenate([np.clip(np.rint(x), -32768, 32767), np.zeros(16 + (-(len(x) + 16)) % 4)]).astype('<i2')
        p.snd.append((subprocess.run([a.squashsnd], input=x.tobytes(), capture_output=True, check=True).stdout, r))
    H += ['#define S_NAME 0', '#define S_BELL 14', '#define S_CURSOR 15', '#define S_RUB 16', '#define S_COUNT 17', '#define WIN_BYTES %d' % (R / 'hidden252_assets/MUSPAGE.BIN').stat().st_size]; size = p.write(O / 'TITLE.BIN')
    x = np.fromfile(a.track, '<i2').reshape(-1, 2)[88200:].astype(np.float64).mean(1); m = C.tune(x, a.sdx2enc); m += bytes(-len(m) % 32768); (O / 'MUSATTR.BIN').write_bytes(m); H.append('#define TUNE_BYTES %d' % len(m))
    x = np.fromfile(a.track.replace('04', '05'), '<i2').reshape(-1, 2)[88200:].astype(np.float64).mean(1); m2 = C.tune(x, a.sdx2enc); q = len(m2) // 32768 * 32768; tail = np.frombuffer(m2[q:], np.int8).astype(int)
    print('the options tune: %.1f s, %d bytes cut from its end (loudest %d of 32767)' % (len(m2) / 22050, len(m2) - q, int((2 * tail * tail).max()) if len(tail) else 0)); (O / 'MUSOPT.BIN').write_bytes(m2[:q]); H.append('#define OPT_BYTES %d' % q)
    (R / 'launch/title247_ids.h').write_text('/* tools/make_title247.py: pages of PAGES.BIN, pictures and sounds of TITLE.BIN */\n' + '\n'.join(H) + '\n')
    print('%d pages, TITLE.BIN %d bytes, tune %d bytes %.1f s; rates %s' % (len(pg), size, len(m), len(m) / 22050, [r for _, r in p.snd]))
    if a.preview:
        import cv2
        rgb = lambda o: (np.stack([o >> 10 & 31, o >> 5 & 31, o & 31], -1) * 8 * (o >= 0)[..., None]).astype(np.uint8); cv2.imwrite(a.preview + '/title.png', np.hstack([rgb(o) for o in pg[:5]]))

if __name__ == '__main__': main()
