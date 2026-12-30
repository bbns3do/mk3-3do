/* v215: 3DO's SDX2 encoder (SquashSnd 1.2, twotoone.c, The 3DO Company 1993), mono only,
   as a filter: 16-bit little-endian mono PCM on stdin, one signed byte per sample on stdout.
   encode(), decode() and helpEncode() and the first-sample rule are SquashSnd's, unchanged.
   Source: the devkit's examples/original/Portfolio 1.2/Streaming_1.9a7/StreamTools/Source/SquashSnd_1.2.
   usage: squashsnd215 < in.pcm > out.sdx2  (prints max and mean error on stderr) */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define ABS(a) ((((a) < 0)) ? -(a) : (a))
#define dc(v) ((((short)v) * (short)(ABS (v))) << 1)

static short decode (long CurSamp, long PrevSamp)
{
  if ((CurSamp)&1)
    return (PrevSamp + dc (CurSamp));
  else
    return (dc (CurSamp));
}
static signed char helpEncode (long CurSamp)
{
  long neg; signed char EncSamp;
  neg = 0;
  if (CurSamp < 0) { neg = 1; CurSamp = -CurSamp; }
  EncSamp = sqrt ((float)(CurSamp >> 1));
  return (neg ? -EncSamp : EncSamp);
}
static signed char encode (long CurSamp, long PrevSamp)
{
  signed char Exact, Delta; long temp;
  Exact = helpEncode (CurSamp);
  Exact = Exact & ~1;
  temp = ABS (CurSamp - decode (Exact, PrevSamp));
  if (ABS (CurSamp - decode (Exact + 2, PrevSamp)) < temp) Exact += 2;
  else if (ABS (CurSamp - decode (Exact - 2, PrevSamp)) < temp) Exact -= 2;
  if (ABS (CurSamp - PrevSamp) > 32767) return Exact;
  Delta = helpEncode (CurSamp - PrevSamp);
  Delta = Delta | 1;
  temp = ABS (CurSamp - decode (Delta, PrevSamp));
  if (temp > 30000)
    {
      Delta = ((Delta < 0) ? (Delta + 2) : (Delta - 2));
      temp = ABS (CurSamp - decode (Delta, PrevSamp));
    }
  if (ABS (CurSamp - decode (Delta + 2, PrevSamp)) < temp) Delta += 2;
  else if (ABS (CurSamp - decode (Delta - 2, PrevSamp)) < temp) Delta -= 2;
  if (ABS (CurSamp - decode (Exact, PrevSamp)) < ABS (CurSamp - decode (Delta, PrevSamp))) return Exact;
  else return Delta;
}
int main (void)
{
  unsigned char b[2]; long ix = 0, prev = 0, err, maxerr = 0; double sum = 0;
  while (fread (b, 1, 2, stdin) == 2)
    {
      short CurSamp = (short)(b[0] | b[1] << 8); signed char CompSamp;
      if (ix) CompSamp = encode ((long)CurSamp, prev);
      else { CompSamp = helpEncode ((long)CurSamp); CompSamp &= ~1; }   /* force literal first time */
      putchar ((unsigned char)CompSamp);
      err = ABS ((long)CurSamp - decode ((long)CompSamp, prev)); if (err > maxerr) maxerr = err; sum += err;
      prev = (long)decode ((long)CompSamp, prev); ix++;
    }
  fprintf (stderr, "squashsnd215: %ld samples, max error %ld, mean %.1f\n", ix, maxerr, ix ? sum / ix : 0.0);
  return 0;
}
