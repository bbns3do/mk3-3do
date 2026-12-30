#!/usr/bin/env python3
"""Build SOUND/MUSGRAVE.BIN: the Graveyard music for v167 streaming.

Source: the PlayStation disc's audio track that its file table names
BIN/GRAVEYAR.RAW (track 27 on the USA disc). Skips the 2-second pregap,
resamples 44.1 kHz -> 22.05 kHz stereo, and encodes SDX2 (one byte per sample,
L/R interleaved). The length is trimmed to a whole number of 8 KiB stream
chunks so the loop wraps on a chunk boundary.
usage: make_music167.py track27.bin out.bin --encoder sdx2enc

v189: --ambient-* mixes a stage's ambient loop into the music, as the game
plays it on a sound-effect voice: the sample (stored at 15,625 Hz in the Win95
sound banks) restarted every --ambient-ticks game ticks (60 per second), at
--ambient-gain times the music's PCM scale (effect gain / music gain in the
mixer; 20480/12893 for a centred effect at full volume against the fight music
level). If the sum would clip, everything is scaled down; the scale is printed
as a Q8 factor for the runtime to raise the track's gain by (m_tracks scale).
"""
import argparse, subprocess, numpy as np
from scipy.signal import resample_poly
ap = argparse.ArgumentParser()
ap.add_argument('track'); ap.add_argument('out'); ap.add_argument('--encoder', required=True)
ap.add_argument('--chunk', type=int, default=8192)
ap.add_argument('--mono', action='store_true', help='v216: mono SDX2 (1 byte a frame; same frames as the stereo file)')
ap.add_argument('--ambient-lcd'); ap.add_argument('--ambient-lst'); ap.add_argument('--ambient-bank')
ap.add_argument('--ambient-sym', default='windloop'); ap.add_argument('--ambient-ticks', type=int, default=200)
ap.add_argument('--ambient-gain', type=float, default=20480 / 12893)
ap.add_argument('--ambient-every', type=float); ap.add_argument('--ambient-db', type=float, default=-10.0)
a = ap.parse_args()
x = np.fromfile(a.track, '<i2').reshape(-1, 2)[150 * 588:].astype(np.float64)   # INDEX 01: 150 sectors of 588 frames
y = np.stack([resample_poly(x[:, c], 1, 2) for c in (0, 1)], 1)
scale_q8 = 256
if a.ambient_bank:
    import sys, os
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import make_audio167 as M
    M.BANKS = [a.ambient_bank]
    snd = [v for v in M.load_match(a.ambient_lcd, a.ambient_lst).values() if v['sym'] == a.ambient_sym][0]
    w = resample_poly(snd['pcm'].astype(np.float64), 22050 * 4, 15625 * 4)   # stored at 15,625 Hz
    period = round(a.ambient_ticks / 60 * 22050)
    if a.ambient_every:                          # v191: now and then, quieter; this tune loops over the whole file
        from make_music190 import ambient_events
        n = len(y) - len(y) % (a.chunk // 2)
        y = y[:n]
        y, info = ambient_events(y, w, 0, n, a.ambient_every, a.ambient_db)
        print('ambient events', info)
    else:
        amb = np.zeros(len(y))
        for s0 in range(0, len(y), period):          # restarted on the same voice: each start cuts the last one
            seg = w[:min(period, len(y) - s0)]; amb[s0:s0 + len(seg)] = seg
        y = y + a.ambient_gain * amb[:, None]
    peak = np.abs(y).max()
    if peak > 32000:
        scale_q8 = int(np.ceil(peak / 32000 * 256))   # runtime gain x scale_q8/256
        y = y * 256 / scale_q8
    print('ambient %s: %d samples, restart every %d, gain %.4f, peak %d, runtime gain scale %d/256' % (
        snd['name'], len(w), period, a.ambient_gain, int(peak), scale_q8))
y = np.clip(np.round(y), -32768, 32767).astype('<i2')
frames = len(y) - len(y) % (a.chunk // 2)
y = y[:frames]
if a.mono:   # v216: both channels mixed, one SDX2 channel
    y = np.clip(np.round(y.astype(np.float64).mean(1)), -32768, 32767).astype('<i2')
r = subprocess.run([a.encoder, '1' if a.mono else '2'], input=y.tobytes(), capture_output=True, check=True)
open(a.out, 'wb').write(r.stdout)
print('seconds %.2f bytes %d %s' % (frames / 22050, len(r.stdout), r.stderr.decode().strip()))
