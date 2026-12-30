"""Stage music from the user's soundtrack files, which have no "Fight!" (v190).

The PlayStation tracks open with Shao Kahn's "Fight!" over the first 1.46 s
of music, so v167-v189 skipped that much of each tune.  The supplied versions
(FLAC, 44.1 kHz) have the same music without the call but are album edits:
slightly later start, other levels, a longer arrangement and a fade-out.

For each one this:
  * aligns it with the PlayStation track (cross-correlation over 3..23 s) and
    trims the extra lead-in, so the music starts when it did on the disc;
  * matches the level to the PlayStation track (least squares over 3..30 s),
    so the music/effects balance in the game stays as tuned;
  * finds a seamless loop before the fade: the longest lag L where the track
    repeats sample for sample (splice error under -40 dB), spliced as late as
    it can be, so the repeating part holds as much music as possible;
  * resamples the whole tune to 22,050 Hz with a tiny rate change (at most
    0.2 %, about 3 cents) so the loop is a whole number of 8 KiB chunks
    (the stream loops on chunk boundaries), and puts both ends on chunks;
  * optionally mixes in a stage ambient loop (see make_music167.py);
  * encodes SDX2 and records the loop offset and gain scale in
    rt/music190.h for the runtime.

usage: make_music190.py <flac> <ps1 track.bin> <out.bin> --tag GRAVE --encoder sdx2enc [--ambient-*]
"""
import argparse, json, os, re, subprocess, sys
from pathlib import Path
import numpy as np
from scipy.signal import fftconvolve, resample_poly, resample
from scipy.fft import next_fast_len

SR = 44100
CHUNK_FRAMES = 4096          # 8 KiB of 2-byte (half-stereo SDX2) frames at 22,050 Hz


def decode(path):
    r = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(path), '-f', 's16le', '-ac', '2', '-ar', str(SR), '-'],
                       capture_output=True, check=True).stdout
    return np.frombuffer(r, '<i2').reshape(-1, 2).astype(np.float64)


def align(ref, x):
    """offset (samples, x = ref shifted later by it) and gain ref/x"""
    a = ref.mean(1)[::4]; b = x.mean(1)[::4]; sr = SR / 4
    seg = a[int(3 * sr):int(23 * sr)]
    c = fftconvolve(b[:int(40 * sr)], seg[::-1], 'valid')
    k = int(np.argmax(c)) * 4 - 3 * SR
    best = None
    for d in range(k - 8, k + 9):                     # refine at full rate
        P = ref[3 * SR:23 * SR, 0]; X = x[3 * SR + d:23 * SR + d, 0]
        v = float((P * X).sum() / np.sqrt((P * P).sum() * (X * X).sum()))
        if best is None or v > best[0]:
            best = (v, d)
    d = best[1]
    n = min(len(ref), len(x) - d, 30 * SR)
    P = ref[3 * SR:n]; X = x[3 * SR + d:n + d]
    g = float((P * X).sum() / (X * X).sum())
    resid = 10 * np.log10(((P - g * X) ** 2).mean() / (P ** 2).mean())
    return d, g, best[0], float(resid)


def full_level_end(x):
    m = x.mean(1)
    env = np.array([np.sqrt((m[i:i + SR] ** 2).mean()) for i in range(0, len(m) - SR, SR // 2)])
    full = np.median(env[10:-20])
    return next(i for i in range(len(env) - 1, 0, -1) if env[i] > 0.7 * full) * 0.5


def splice_err(x, a, b, w=2 * SR):
    A = x[a - w:a + w]; B = x[b - w:b + w]
    return float(10 * np.log10(((A - B) ** 2).mean() / (A ** 2).mean() + 1e-12))


def find_loop(x, fade):
    """(A, B) in samples: x repeats exactly with lag B-A; B as late as possible"""
    d = resample_poly(x.mean(1), 1, 4); sr = SR / 4   # low-passed: plain [::4] aliases, and a lag of 4k+2 samples then scores only ~0.9
    lags = {}
    for A in np.arange(2.0, 80.0, 1.0):
        w = d[int(A * sr):int((A + 3) * sr)]; lo = int((A + 10) * sr); hi = int((fade - 4) * sr)
        if hi - lo < len(w):
            continue
        seg = d[lo:hi]
        c = fftconvolve(seg, w[::-1], 'valid')
        en = np.sqrt(fftconvolve(seg ** 2, np.ones(len(w)), 'valid')) * np.linalg.norm(w) + 1
        nc = c / en
        for k in np.nonzero(nc > 0.97)[0]:
            L = (lo + k) / sr - A
            lags.setdefault(round(L, 1), []).append((A, int(round(L * SR))))
    best = None
    end = int((fade - 3) * SR)
    for L1, starts in lags.items():
        # exact lag at full rate
        A0 = int(min(starts)[0] * SR); L = min(starts)[1]
        ref = x[A0:A0 + 3 * SR, 0]
        win = x[A0 + L - 400:A0 + L + 3 * SR + 400, 0]
        L = L - 400 + int(np.argmax(np.correlate(win, ref, 'valid')))
        if L < 20 * SR:
            continue
        # latest clean splice: B = A + L at or before the fade
        for B in range(end, A0 + L, -SR // 4):
            if splice_err(x, B - L, B) < -40:
                break
        else:
            continue
        e = splice_err(x, B - L, B)
        if e < -40 and (best is None or L > best[2] + SR or (abs(L - best[2]) <= SR and B > best[1])):   # longest cycle, then latest splice
            best = (B - L, B, L, e)
    if best is None:
        raise SystemExit('no seamless loop found')
    return best


def ambient_events(y, w, A, B, every, db):
    """v191: the ambient sample now and then, quieter than the music: one
    whole sample (0.5 s fade-in, 1 s fade-out) every ~`every` seconds, `db` below
    the tune's RMS. The spacing divides the loop [A, B) evenly and the events
    sit on A + k*spacing, so the pattern is the same each time round."""
    w = w.copy()                                   # the sample is a loop cut at full level: let each gust swell and die away
    fi, fo = int(0.5 * 22050), int(1.0 * 22050)
    w[:fi] *= np.sin(np.linspace(0, np.pi / 2, fi)) ** 2; w[-fo:] *= np.cos(np.linspace(0, np.pi / 2, fo)) ** 2
    L = B - A
    m = max(1, round(L / (every * 22050)))
    step = L / m
    assert step >= len(w), 'spacing shorter than the sample'
    music_rms = float(np.sqrt((y[:B] ** 2).mean()))
    wind_rms = float(np.sqrt((w ** 2).mean()))
    gain = music_rms * 10 ** (db / 20) / wind_rms
    amb = np.zeros(len(y))
    k0 = -int(A // step)
    starts = []
    for k in range(k0, m):
        s0 = int(round(A + k * step))
        if s0 < 0 or s0 + len(w) > B:
            continue
        amb[s0:s0 + len(w)] += w; starts.append(s0)
    return y + gain * amb[:, None], dict(spacing_s=step / 22050, events=len(starts), gain=gain, level_db=db,
                                          music_rms=music_rms)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('flac'); ap.add_argument('ps1'); ap.add_argument('out')
    ap.add_argument('--tag', required=True, help='name used in rt/music190.h (GRAVE, ROOF ...)')
    ap.add_argument('--encoder', required=True)
    ap.add_argument('--header', default=str(Path(__file__).resolve().parents[1] / 'rt' / 'music190.h'))
    ap.add_argument('--report')
    ap.add_argument('--mono', action='store_true', help='v216: mono SDX2 (the runtime\'s S216_MONO); loop offsets are then frames')
    ap.add_argument('--ambient-lcd'); ap.add_argument('--ambient-lst'); ap.add_argument('--ambient-bank')
    ap.add_argument('--ambient-sym', default='windloop'); ap.add_argument('--ambient-ticks', type=int, default=200)
    ap.add_argument('--ambient-gain', type=float, default=20480 / 12893)
    ap.add_argument('--ambient-every', type=float, help='v191: one whole sample about every N seconds (instead of the game\'s restart every --ambient-ticks)')
    ap.add_argument('--ambient-db', type=float, default=-10.0, help='v191: the sample\'s level against the tune\'s RMS, in dB')
    a = ap.parse_args()

    x = decode(a.flac)
    ref = np.fromfile(a.ps1, '<i2').reshape(-1, 2)[150 * 588:].astype(np.float64)   # INDEX 01
    off, g, corr, resid = align(ref, x)
    if off > 0:
        x = x[off:]
    fade = full_level_end(x)
    A, B, L, err = find_loop(x, fade)

    # resample so the loop is a whole number of chunks
    n = round(L / 2 / CHUNK_FRAMES)
    # exact ratio by FFT resampling (a rational polyphase filter would need
    # factors near a million; limit_denominator was off by ~40 samples a loop)
    ratio = n * CHUNK_FRAMES / L                                    # output frames per input sample
    # an input length that is a whole number of loops makes the output length
    # (k * n chunks) and so the resampled loop exactly n chunks long
    pad = SR                                                        # silence ahead: FFT resampling wraps around
    k = -(-(len(x) + pad) // L)
    nin = k * L; nout = k * n * CHUNK_FRAMES
    xp = np.concatenate([np.zeros((pad, 2)), x, np.zeros((nin - len(x) - pad, 2))])
    y = np.stack([resample(xp[:, c], nout) for c in (0, 1)], 1)
    p0 = int(round(pad * ratio))
    y = y[p0:p0 + int(len(x) * ratio)] * g
    rate_change = ratio * 2 - 1
    A_out = (A + pad) * ratio - p0
    A_al = int(np.floor(A_out / CHUNK_FRAMES)) * CHUNK_FRAMES   # earlier, not later: the splice was the latest clean one
    B_al = A_al + n * CHUNK_FRAMES
    if B_al > len(y):
        A_al -= CHUNK_FRAMES; B_al -= CHUNK_FRAMES
    y = y[:B_al]
    err_out = splice_err(np.concatenate([y, y[A_al:A_al + 3 * 22050]]), A_al, B_al, w=22050)

    scale_q8 = 256
    amb_info = None
    if a.ambient_bank:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import make_audio167 as M
        M.BANKS = [a.ambient_bank]
        snd = [v for v in M.load_match(a.ambient_lcd, a.ambient_lst).values() if v['sym'] == a.ambient_sym][0]
        w = resample_poly(snd['pcm'].astype(np.float64), 22050 * 4, 15625 * 4)
        period = round(a.ambient_ticks / 60 * 22050)
        if a.ambient_every:
            y, amb_info = ambient_events(y, w, A_al, B_al, a.ambient_every, a.ambient_db)
        else:
            amb = np.zeros(len(y))
            for s0 in range(0, len(y), period):
                seg = w[:min(period, len(y) - s0)]; amb[s0:s0 + len(seg)] = seg
            y = y + a.ambient_gain * amb[:, None]
            amb_info = dict(restart_ticks=a.ambient_ticks, gain=a.ambient_gain)
    peak = float(np.abs(y).max())
    if peak > 32000:
        scale_q8 = int(np.ceil(peak / 32000 * 256))
        y = y * 256 / scale_q8
    if a.mono:   # v216: both channels mixed, one SDX2 channel (1 byte a frame; the stream's chunks are 4 KiB)
        y = y.mean(1)
    y = np.clip(np.round(y), -32768, 32767).astype('<i2')
    ch = 1 if a.mono else 2
    r = subprocess.run([a.encoder, str(ch)], input=y.tobytes(), capture_output=True, check=True)
    Path(a.out).write_bytes(r.stdout)
    loop_bytes = A_al * ch
    assert len(r.stdout) == B_al * ch and loop_bytes % (4096 * ch) == 0 and len(r.stdout) % (4096 * ch) == 0

    info = dict(tag=a.tag, flac=os.path.basename(a.flac), lead_trim_s=off / SR, level_gain=g, align_corr=corr,
                align_resid_db=resid, full_level_until_s=fade, src_loop_s=[A / SR, B / SR],
                loop_from_out_s=A_al / 22050, end_out_s=B_al / 22050, loop_s=n * CHUNK_FRAMES / 22050, splice_db=err, splice_out_db=err_out, rate_change=rate_change,
                peak=peak, scale_q8=scale_q8, bytes=len(r.stdout), loop_bytes=loop_bytes,
                ambient=amb_info if a.ambient_bank else None)
    print(json.dumps(info))
    if a.report:
        Path(a.report).write_text(json.dumps(info, indent=1))
    # header: one line per tag
    hp = Path(a.header)
    lines = hp.read_text().splitlines() if hp.exists() else [
        '/* generated by tools/make_music190.py: loop start (bytes) and gain scale (/256) of each v190 tune */']
    lines = [l for l in lines if not re.match(r'#define M190_%s_(LOOP|SCALE) ' % a.tag, l)]
    lines += ['#define M190_%s_LOOP %d' % (a.tag, loop_bytes), '#define M190_%s_SCALE %d' % (a.tag, scale_q8)]
    hp.write_text('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
