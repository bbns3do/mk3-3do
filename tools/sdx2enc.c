/* SDX2 (3DO squareroot-delta-exact) encoder.
   Input: 16-bit little-endian interleaved PCM, C channels. Output: one signed
   byte per sample, same interleave.
   Decoder (per channel): if code is even, value = code*|code|*2; if odd,
   value = previous + code*|code|*2; values stay within 16 bits.
   usage: sdx2enc channels < in.pcm > out.sdx2 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sq(int c) { return c * (c < 0 ? -c : c) * 2; }

int main(int argc, char **argv)
{
    int ch = argc > 1 ? atoi(argv[1]) : 2, i, k;
    int prev[8] = {0};
    long n = 0;
    short in[8];
    signed char out[8];
    double err2 = 0;
    if (ch < 1 || ch > 8) return 2;
    while (fread(in, 2, ch, stdin) == (size_t)ch) {
        for (k = 0; k < ch; k++) {
            int t = in[k], best = 0, bestv = 0, bestd = 1 << 30;
            for (i = -128; i < 128; i++) {
                int v = (i & 1) ? prev[k] + sq(i) : sq(i);
                int d;
                if (v < -32768 || v > 32767) continue;
                d = v - t; if (d < 0) d = -d;
                if (d < bestd) { bestd = d; best = i; bestv = v; }
            }
            prev[k] = bestv;
            out[k] = (signed char)best;
            err2 += (double)bestd * bestd;
        }
        fwrite(out, 1, ch, stdout);
        n++;
    }
    fprintf(stderr, "frames %ld rms error %.1f\n", n, n ? __builtin_sqrt(err2 / (n * ch)) : 0.0);
    return 0;
}
