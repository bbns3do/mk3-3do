/* MK3 3DO port, v247: MK3TIT, the title page and the attract pages, until Start is pressed.

     MK3TIT <n>    0: the disc has just started; 1: after GAME OVER or the ending; 2 (v248): the start screen at once;
                   4: only the initials. I<n>: first the initials of a winning streak (controller * 1000 + wins); H<n>: the table
   v248: Start brings up the start screen: START GAME, and the OPTIONS (launch/menu248.h); its tune is TRK_OPT_ATTRACT.
   src/mkamode.c, in its order and times (ticks of a field): the title and the legal page once, then for ever amode()'s loop:
   raiden_intro, quote, title_page, print_rankings, coin_page, amode_story 0-9 with coin_bio_fight's kredits and biography between
   them. After a game gover_amode_entry begins with the rankings. The demonstration fights of coin_bio_fight are not here.
   New: PRESS START under the title. The original's tune (TRK_ATTRACT) starts with Rayden's page and plays to its end.

   Files (tools/make_title247.py): TITLE/PAGES.BIN, a page read while the one before is up; TITLE.BIN, MUSATTR.BIN.
   Made from launch/end246.c: picture, disc, sound and tick are its code. */
#include "types.h"
#include "hardware.h"
#include "kernel.h"
#include "mem.h"
#include "io.h"
#include "graphics.h"
#include "displayutils.h"
#include "controlpad.h"
#include "event.h"
#include "msgport.h"
#include "audio.h"
#include "blockfile.h"
#include "string.h"
#include "stdlib.h"
#define SET248_LEVELS
#include "set248.h"
#include "save248.h"
#include "streak270.h"
static Hi270 hi;                                   /* the longest winning streaks */
#include "title247_ids.h"

/* for test runs: magic, page, tick of the page, pictures shown, ticks, ticks not drawn, errors, last error, sounds, free DRAM,
   ticks spent waiting for a page, music read too late, music pieces, pages shown, rounds of the loop */
volatile u32 title247[16] = {0x544C3732};
#define ERR(c, e) do { if ((s32)(e) < 0) { title247[6]++; title247[7] = (u32)(((c) << 24) | ((e) & 0xffffff)); } } while (0)

#include "menu248.h"
typedef struct { u32 pix, plut; s16 x, y; u16 w, h, pad, bits; u32 zero; } Cel;
typedef struct { u16 first, n; } Pic;
typedef struct { u32 off, bytes, rate; } Snd;
static u8 *art; static s32 art_size; static Cel *celr; static Pic *pic; static u16 *script; static Snd *snd;
/* ---------------------------------------------------------------- picture */
static ScreenContext sc;
static Item vram_io = -1, vbl_io = -1;
#define NCEL 320
static CCB cel[NCEL]; static int ncel;
#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED)
static u8 *buffer(int n) { return (u8 *)sc.sc_Bitmaps[n]->bm_Buffer; }

/* a picture's cels at x, y; flipped: mirrored about x; plut: other colours for its first cel, the next 32 for the second ... */
static void show(int n, int x, int y, int flip, u16 *plut)
{
  int i;
  for (i = 0; i < pic[n].n; i++) {
    const Cel *r = &celr[pic[n].first + i]; CCB *c; int X = flip ? x - r->x : x + r->x, Y = y + r->y, L = flip ? X - r->w : X;
    if (L >= 320 || L + r->w <= 0 || Y >= 240 || Y + r->h <= 0 || ncel >= NCEL) continue;
    c = &cel[ncel++];
    c->ccb_Flags = FLAGS; c->ccb_NextPtr = c + 1; c->ccb_SourcePtr = (CelData *)(art + r->pix); c->ccb_PLUTPtr = plut ? (void *)(plut + 32 * i) : (void *)(art + r->plut);
    c->ccb_XPos = X << 16; c->ccb_YPos = Y << 16;
    c->ccb_HDX = flip ? -(1 << 20) : 1 << 20; c->ccb_HDY = 0; c->ccb_VDX = 0; c->ccb_VDY = 1 << 16; c->ccb_HDDX = 0; c->ccb_HDDY = 0;
    c->ccb_PIXC = 0x1F001F00u;
    c->ccb_PRE0 = ((u32)(r->h - 1) << 6) | (r->bits == 4 ? PRE0_BPP_4 : PRE0_BPP_6);
    c->ccb_PRE1 = (u32)(r->w - 1) | PRE1_TLLSB_PDC0;
  }
}
/* v248: a box of one colour (B_BLACK and on) */
static void box(int n, int x, int y, int w, int h) { CCB *c = &cel[ncel]; show(n, x, y, 0, 0); if (&cel[ncel] != c) { c->ccb_HDX = (w << 20) >> 3; c->ccb_VDY = (h << 16) >> 3; } }
static int back = -1;                 /* what each picture starts from: a bitmap, or black */
static void clear(int n) { ERR(1, SetVRAMPages(vram_io, buffer(n), 0, sc.sc_NumBitmapPages, ~0)); }
static void ground(int n) { if (back < 0) clear(n); else ERR(1, CopyVRAMPages(vram_io, buffer(n), buffer(back), sc.sc_NumBitmapPages, ~0)); }
static void present(void)
{
  if (ncel) { cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[sc.sc_curScreen], cel); }
  ncel = 0; DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0); sc.sc_curScreen ^= 1;
  if (back < 0) WaitVBL(vbl_io, 1);                /* (the copy waits for the field that shows the new one, the clearing does not) */
  ground(sc.sc_curScreen); title247[3]++;
}
static void level(int n, int k)        /* bitmap n's colours at k/32 */
{
  u32 e[32]; int c;
  for (c = 0; c < 32; c++) { int v = (c * k) >> 5; v = (v << 3) | (v >> 2); e[c] = MakeCLUTColorEntry(c, v, v, v); }
  if (k >= 32) ResetScreenColors(sc.sc_Screens[n]); else SetScreenColors(sc.sc_Screens[n], e, 32);
}

/* ---------------------------------------------------------------- the disc: one read at a time, the music's first */
#define PIECE 32768
typedef struct { BlockFile b; Item rq; } DiscFile;       /* (a request belongs to its file) */
typedef struct { DiscFile *f; s32 at, left; u8 *to; int vram; } Job;
static Job jobs[12]; static int job_n; static u8 *bounce; static Item rq = -1; static int busy;    /* busy: 1 a job's piece, 2 the music's */
static DiscFile f_pages, f_end, f_attr, f_opt, f_win, *f_mus = &f_attr; static int have_mus;     /* v248: two tunes */
static void ask(DiscFile *f, s32 at, s32 n, u8 *to, int vram)
{
  Job *j = &jobs[job_n];
  if (job_n >= 12) { ERR(2, -1); return; }
  j->f = f; j->at = at; j->left = n; j->to = to; j->vram = vram; job_n++;
}
static int open_file(const char *name, DiscFile *f)
{
  if (OpenBlockFile((char *)name, &f->b) < 0) { ERR(3, -1); return 0; }
  f->rq = CreateBlockFileIOReq(f->b.fDevice, 0); if (f->rq < 0) { ERR(3, f->rq); return 0; }
  return 1;
}
static int fetch(DiscFile *f, u8 *to, s32 n, s32 at) { rq = f->rq; return AsynchReadBlockFile(&f->b, rq, to, n, at) >= 0; }

/* the music: 22,050 Hz mono SDX2, one byte a frame, four pieces that a looping sample plays round */
#define NCH 4
static u8 *ring; static Item mix = -1, mins = -1, matt = -1, msmp = -1, mlg = -1, mrg = -1; static int m_on;    /* 1 filling, 2 playing */
static u32 m_next, m_base, m_frames, m_frem, m_last, m_rate, m_rate8; static s32 m_size, m_gain;
static s32 m_off(u32 k) { return (s32)(f_mus == &f_opt ? k % (OPT_BYTES / PIECE) : k) * PIECE; }
static u32 m_pos(void)
{
  u32 now = GetAudioTime(), d = now - m_last; m_last = now;
  while (d) { u32 s = d > 64 ? 64 : d; d -= s; m_frem += s * 22050 * 256; m_frames += m_frem / m_rate8; m_frem %= m_rate8; }
  return m_frames;
}
static void m_level(int k) { if (mlg >= 0 && mrg >= 0) { TweakKnob(mlg, (m_gain * g_music >> 8) * k / 32); TweakKnob(mrg, (m_gain * g_music >> 8) * k / 32); } }
static void m_start(void)
{
  if (m_on != 1 || m_next < NCH || msmp < 0) return;
  matt = AttachSample(mins, msmp, NULL); if (matt < 0) { ERR(4, matt); m_on = 0; return; }
  m_last = GetAudioTime(); m_frames = m_frem = 0; ERR(5, StartInstrument(mins, NULL)); m_level(32); m_on = 2;
}
static void m_stop(void) { if (m_on == 2) { m_level(0); StopInstrument(mins, NULL); DetachSample(matt); matt = -1; } m_on = 0; }

static void piece_done(void)
{
  if (busy == 1) {
    Job *j = &jobs[0]; s32 n = j->left < PIECE ? j->left : PIECE; int i;
    if (j->vram) memcpy(j->to, bounce, n);
    j->to += n; j->at += n; j->left -= n;
    if (j->left <= 0) { job_n--; for (i = 0; i < job_n; i++) jobs[i] = jobs[i + 1]; }
  }
  else { m_next++; title247[12]++; }
  busy = 0;
}
static int music_wants(void)          /* 1: read the next piece now; -1: the music can wait for another read */
{
  u32 p;
  if (!m_on || !have_mus) return -1;
  if (m_on == 1) return m_next < NCH ? 1 : -1;
  p = m_pos();
  if (f_mus != &f_opt) {
  if (p + 1200 >= (u32)m_size) { m_stop(); return -1; }              /* it ends in silence: stopped before the ring comes round */
  if ((s32)(m_next * PIECE) >= m_size) return -1;                    /* all of it has been read */
  }
  if (p >= m_next * PIECE) { title247[11]++; m_next = p / PIECE + 1; }       /* it never came: the ring goes round once */
  if (p >= (m_next - NCH + 1) * PIECE + 1024) return 1;
  return m_next * PIECE - p > PIECE + PIECE / 2 ? -1 : 0;
}
static void disc(void)
{
  int w; IOReq *io;
  if (busy) {
    if (!CheckIO(rq)) return;
    io = (IOReq *)LookupItem(rq); if (io && io->io_Error < 0) ERR(6, io->io_Error);
    piece_done();
  }
  w = music_wants();
  if (w == 1) { if (fetch(f_mus, ring + (m_next % NCH) * PIECE, PIECE, m_off(m_next))) busy = 2; else ERR(7, -1); return; }
  if (w < 0 && job_n) { Job *j = &jobs[0]; if (fetch(j->f, j->vram ? bounce : j->to, ((j->left < PIECE ? j->left : PIECE) + 2047) & ~2047, j->at)) busy = 1; else { ERR(8, -1); job_n = 0; } }
}

/* ---------------------------------------------------------------- sound: three voices, and the music's */
#define NV 3
#define GAIN (0x5000 * g_sound >> 8)
static Item vins[NV], vatt[NV], vlg[NV], vrg[NV], smp[S_COUNT]; static u32 vend[NV]; static int snd_ok;
static void sound_open(void)
{
  int i; char n[12];
  if (OpenAudioFolio() < 0) return;
  mix = LoadInstrument("mixer8x2.dsp", 0, 100); if (mix < 0) { ERR(9, mix); return; }
  for (i = 0; i < NV; i++) {
    vins[i] = LoadInstrument("dcsqxdvarmono.dsp", 0, 100); if (vins[i] < 0) { ERR(10, vins[i]); return; }
    vatt[i] = -1;
    strcpy(n, "Input0"); n[5] = (char)('0' + i); ERR(11, ConnectInstruments(vins[i], "Output", mix, n));
    strcpy(n, "LeftGain0"); n[8] = (char)('0' + i); vlg[i] = GrabKnob(mix, n); strcpy(n, "RightGain0"); n[9] = (char)('0' + i); vrg[i] = GrabKnob(mix, n);
    if (vlg[i] < 0 || vrg[i] < 0) { ERR(12, -1); return; }
    TweakKnob(vlg[i], 0); TweakKnob(vrg[i], 0);
  }
  mins = LoadInstrument("dcsqxdhalfmono.dsp", 0, 100); if (mins < 0) { ERR(13, mins); return; }
  ERR(14, ConnectInstruments(mins, "Output", mix, "Input6")); ERR(14, ConnectInstruments(mins, "Output", mix, "Input7"));
  mlg = GrabKnob(mix, "LeftGain6"); mrg = GrabKnob(mix, "RightGain7"); if (mlg < 0 || mrg < 0) { ERR(15, -1); return; }
  TweakKnob(mlg, 0); TweakKnob(mrg, 0); m_gain = 0x2000L * 0x6000 / 0x3cff;      /* as the other tunes */
  m_rate = GetAudioRate() >> 16; if (m_rate < 100) m_rate = 240; m_rate8 = (u32)GetAudioRate() >> 8; if (m_rate8 < 25600) m_rate8 = 240 << 8;      /* v248: with its fraction: the whole hertz alone ran 0.4 % fast, and from 44 seconds on pieces were read over before they had been heard (pops) */
  if (StartInstrument(mix, NULL) < 0) { ERR(16, -1); return; }
  snd_ok = 1;
}
static Item sample(u8 *at, s32 bytes, int loop)
{
  return CreateSampleVA(AF_TAG_ADDRESS, at, AF_TAG_NUMBYTES, bytes, AF_TAG_CHANNELS, 1, AF_TAG_WIDTH, 2, AF_TAG_FRAMES, bytes, AF_TAG_COMPRESSIONTYPE, ID_SDX2, AF_TAG_COMPRESSIONRATIO, 2,
                        loop ? AF_TAG_SUSTAINBEGIN : TAG_END, 0, AF_TAG_SUSTAINEND, bytes, TAG_END);
}
static void play(int s)
{
  int i, b = 0; u32 now;
  if (!snd_ok || !art) return;
  if (smp[s] <= 0) { smp[s] = sample(art + snd[s].off, (s32)snd[s].bytes, 0); if (smp[s] < 0) { ERR(17, smp[s]); return; } }
  now = GetAudioTime();
  for (i = 0; i < NV; i++) if ((s32)(vend[i] - now) < (s32)(vend[b] - now)) b = i;
  StopInstrument(vins[b], NULL); if (vatt[b] >= 0) DetachSample(vatt[b]);
  vatt[b] = AttachSample(vins[b], smp[s], NULL); if (vatt[b] < 0) { ERR(18, vatt[b]); return; }
  TweakKnob(vlg[b], GAIN); TweakKnob(vrg[b], GAIN);
  ERR(19, StartInstrumentVA(vins[b], AF_TAG_RATE, snd[s].rate * 0x8000u / 44100u, AF_TAG_AMPLITUDE, 0x7fff, TAG_END));
  vend[b] = now + snd[s].bytes * m_rate / snd[s].rate + 2; title247[8]++;
}
static void music_ready(void)
{
  if (!snd_ok || !have_mus || m_on || busy == 2) return;
  if (!ring) ring = (u8 *)AllocMem(NCH * PIECE, MEMTYPE_DRAM | MEMTYPE_AUDIO);
  if (!ring) { ERR(23, -1); return; }
  if (msmp < 0) msmp = sample(ring, NCH * PIECE, 1);
  if (msmp < 0) { ERR(24, msmp); return; }
  m_next = m_base = 0; m_on = 1;
}

/* ---------------------------------------------------------------- one tick */
static u32 due, pad, seed; static int skip, t;       /* t: ticks of this scene */
static u32 held[2];                                 /* the players' seven buttons, bits A, B, C, L, R, X, P */
static u32 raw[2];                                  /* and all of each controller */
static u32 seven(u32 b)
{
  static const u32 b7[7] = {ControlA, ControlB, ControlC, ControlLeftShift, ControlRightShift, ControlX, ControlStart}; u32 r = 0; int i;
  for (i = 0; i < 7; i++) if (b & b7[i]) r |= 1u << i;
  return r;
}
static void field(void)       /* what every tick does; skip: Start was pressed */
{
  u32 b = 0, was = pad;
  title247[4]++; due++; t++; title247[2] = (u32)t; seed = seed * 1103515245u + GrafBase->gf_VBLNumber + 12345;
  { u32 b2 = 0; DoControlPad(1, &b, ~0); if (DoControlPad(2, &b2, ~0) < 0) b2 = 0; held[0] = seven(b); held[1] = seven(b2); raw[0] = b; raw[1] = b2; b |= b2; }      /* v248: either player's */
  if ((menu248_means(&set_now, 0, held[0]) | menu248_means(&set_now, 1, held[1])) & 4) b |= ControlStart;       /* v249: the button that pauses is Start too */
  pad = b;
  if ((b & ControlStart) && !(was & ControlStart) ) skip = 1;
  disc();
}
static int late(void)         /* worked out, not drawn */
{
  int k = (s32)(GrafBase->gf_VBLNumber - due);
  if (k > 0 && k < 5) { title247[5]++; ncel = 0; return 1; }
  if (k >= 5) due = GrafBase->gf_VBLNumber;
  return 0;
}

/* ---------------------------------------------------------------- the pages */
#define PAGE 153600
static int slot[3] = {-1, -1, -1};                 /* the page in bitmaps 2, 3 and 4 */
static int want(int p)                             /* the bitmap page p is in; read first if it is not */
{
  int i, k;
  for (i = 0; i < 3; i++) if (slot[i] == p) return 2 + i;
  for (i = 0, k = -1; i < 3; i++) if (2 + i != back) k = i;      /* any but the one that shows */
  slot[k] = p; ask(&f_pages, (s32)p * PAGE, PAGE, buffer(2 + k), 1); return 2 + k;
}
static void both(int k) { level(0, k); level(1, k); }
/* high_score_text: the ten lines; what never changes of them is on the page */
#define RANKS -2
static int small(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' : 26 + c - '0'; }
static void ranks(void)
{
  int i, k, x, y;
  for (i = 0; i < 10; i++) {
    int w = hi.e[i].w, d[3], n = 0;
    y = RANK_Y + i * RANK_STEP;
    for (k = 0, x = RANK_NAME; k < 3; k++) { int c = small(hi.e[i].n[k]); show(T_SMALL + c, x, y, 0, 0); x += r_w[c]; }
    do { d[n++] = 26 + w % 10; w /= 10; } while (w);
    for (k = 0, x = RANK_WINS; k < n; k++) { x -= r_w[d[k]]; show(T_SMALL + d[k], x, y, 0, 0); }
  }
}
static void frame(int words)
{
  field(); if (late()) return;
  if (words >= 0) show(words, 0, 0, 0, 0); else if (words == RANKS) ranks();
  present();
}
/* page p (or a line of words on black) for n ticks, then six of black (smooth_black_retp); next is read meanwhile */
#define FADE 1
#define BLINK 2
static void page(int p, int n, int next, int how, int words)
{
  int b, i;
  if (skip) return;                                /* Start: nothing more is asked of the disc */
  b = p >= 0 ? want(p) : -1;
  while (job_n && !skip) { field(); title247[10]++; WaitVBL(vbl_io, 1); }
  back = b; ncel = 0; ground(sc.sc_curScreen); due = GrafBase->gf_VBLNumber; t = 0; title247[1] = (u32)(p >= 0 ? p : 100); title247[13]++;
  if (how & FADE) both(0);
  if (next >= 0) want(next);
  for (i = 0; i < n && !skip; i++) {
    if ((how & FADE) && i <= 32) both(i);
    frame(how & BLINK ? (i % 48 < 32 ? T_START : -1) : words);
  }
  both(32); back = -1; ncel = 0; ground(sc.sc_curScreen); present();
  for (i = 0; i < 6 && !skip; i++) frame(-1);
}
static void tune(void)                             /* from its beginning, if it is not playing */
{
  if (m_on == 2) return;
  music_ready(); while (m_on == 1 && m_next < NCH && !skip) { field(); title247[10]++; WaitVBL(vbl_io, 1); }
  m_start(); due = GrafBase->gf_VBLNumber;
}
static int randu(int n) { seed = seed * 1103515245u + 12345; return (int)((seed >> 16) % (u32)n); }
static int bio;
static int kredits(void) { int n = S248_KONT(&set_now); return T_KRED + (n > 8 ? 8 : n) - 1; }      /* v265: what a new game starts with */
static void kredits_bio(int next)                  /* coin_bio_fight, without the fight */
{
  page(P_KREDITS, 400, P_BIO0 + bio, 0, kredits());
  if (!skip) want(P_BIO0 + bio);
  if (!skip) { while (job_n && !skip) { field(); title247[10]++; WaitVBL(vbl_io, 1); } if (!skip) play(S_NAME + bio); }
  page(P_BIO0 + bio, 0x40 * 6, next, 0, -1);
  if (++bio > 13) bio = 0;
}
static void amode(int from)
{
  static const u8 told[5] = {3, 7, 8, 9, 10}; int g, i = 0;
  skip = 0;
  if (from == 0) {
    page(P_TITLE, 0x40 * 5, P_LEGAL, BLINK, -1); music_ready(); page(P_LEGAL, 0x40 * 5, P_RAIDEN, 0, -1);
  }
  while (!skip) {
    if (from != 1) {
      tune(); if (!skip) play(S_BELL);
      page(P_RAIDEN, 0x40 * 13, P_TITLE, 0, -1);
      page(-1, 0x40 * 4, P_TITLE, FADE, T_QUOTE + randu(3));
      page(P_TITLE, 0x40 * 5, P_RANK, BLINK, -1);
    }
    from = 2; page(P_RANK, 0x55 + 0x40 * 10, P_KREDITS, FADE, RANKS);
    page(P_KREDITS, 400, P_STORY0, 0, kredits());
    for (g = i = 0; g < 5; g++) {
      for (; i < told[g]; i++) page(P_STORY0 + i, 0x40 * 12, i + 1 < told[g] ? P_STORY0 + i + 1 : P_KREDITS, 0, -1);
      if (g == 4 && !skip) music_ready();                     /* its first pieces, for Rayden's page */
      kredits_bio(g < 4 ? P_STORY0 + i : P_RAIDEN);
    }
    if (!skip) title247[14]++;
  }
}
static void say(u32 what, u32 val)
{
  Item port = FindMsgPort("MK3V201"), rp, msg;
  if (port < 0) return;
  rp = CreateMsgPort(0, 0, 0); msg = rp >= 0 ? CreateSmallMsg(0, 0, rp) : -1;
  if (msg >= 0 && SendSmallMsg(port, msg, val, what) >= 0) WaitPort(rp, msg);
}
static void leave(void)
{
  int i, k;
  title247[1] = 99;
  if (snd_ok) { for (i = 7; i >= 0; i--) { for (k = 0; k < NV; k++) { TweakKnob(vlg[k], GAIN * i / 8); TweakKnob(vrg[k], GAIN * i / 8); } WaitVBL(vbl_io, 1); } for (k = 0; k < NV; k++) StopInstrument(vins[k], NULL); }
  m_stop(); if (mins >= 0) StopInstrument(mins, NULL);
  if (busy) { WaitIO(rq); busy = 0; }
  KillEventUtility(); DeleteBasicDisplay(&sc); say(0x42594521, 0); exit(0);
}

/* ---------------------------------------------------------------- v248: the start screen and the options (launch/menu248.h) */
static void letters(int x, int y, const char *s, int gold)
{
  for (; *s; s++) { int k = 0; while (g_c[k] && g_c[k] != *s) k++; if (!g_c[k]) { x += 7; continue; } show((gold ? G_GOLD : G_WHITE) + k, x, y, 0, 0); x += g_w[k]; }
}
static int wide(const char *s) { int n = 0, k; for (; *s; s++) { for (k = 0; g_c[k] && g_c[k] != *s; k++) ; n += g_c[k] ? g_w[k] : 7; } return n; }
static void menu_draw(const Menu248 *m)
{
  const u8 *l; const char *name = menu248_title(m); char v[24]; int n = menu248_rows(m, &l), i, y = m->page >= M248_PAD ? 48 : 54, dy = 18;
  if (m->page != M248_START) letters(160 - wide(name) / 2, m->page >= M248_PAD ? 20 : 26, name, 0);
  for (i = 0; i < n; i++) {
    int s = menu248_line(m, i, &name, v), g = i == m->row, Y = y + i * dy;
    if (m->page == M248_START) { letters(160 - wide(name) / 2, 128 + i * 26, name, g); continue; }
    letters(28, Y, name, g);
    if (s >= 0) { box(B_BLACK, 130, Y + 2, 106, 10); if (s) box(B_BLACK + 1 + g, 133, Y + 5, s, 4); letters(246, Y, v, g); }
    else if (*v) letters(m->page >= M248_PAD ? 170 : 200, Y, v, g);
  }
}
static void hush(void)                             /* the tune away in a quarter of a second */
{
  int i; if (m_on == 2) for (i = 28; i >= 0; i -= 4) { m_level(i); field(); WaitVBL(vbl_io, 1); }
  m_stop(); while (busy == 2) { field(); WaitVBL(vbl_io, 1); }
}
static void keep(const Menu248 *m) { set_now = m->set; set_now.sum = set248_sum(&set_now); if (!l248_save(&set_now)) title247[15]++; say(SET248_MSG, (u32)&set_now); }
/* -> 1: start the game; 0: nobody is there, on with the attract pages */
static int start_menu(void)
{
  static Menu248 m; int i, dirty = 0; u32 seen = 0; int st, pl;
  hush(); f_mus = &f_opt; music_ready(); back = -1;
  m.set = set_now; m.page = M248_START; m.row = 0; m.was = ~0u; m.result = m.sound = m.changed = m.asking = m.hold = 0;
  st = want(P_STONE); back = st; pl = want(P_PLAIN); while (job_n) { field(); WaitVBL(vbl_io, 1); }
  title247[1] = 200; title247[13]++; skip = 0; ncel = 0; t = 0; due = GrafBase->gf_VBLNumber; ground(sc.sc_curScreen);
  for (;;) {
    u32 dir;
    field(); skip = 0; if (m_on == 1 && m_next >= NCH) m_start();
    dir = (pad & ControlUp ? 1 : 0) | (pad & ControlDown ? 2 : 0) | (pad & ControlLeft ? 4 : 0) | (pad & ControlRight ? 8 : 0);
    menu248_tick(&m, dir, held[0], held[1], 0);
    if (dir | held[0] | held[1]) seen = 0; else seen++;
    if (m.changed) { m.changed = 0; dirty = 1; set_now = m.set; set248_levels(); if (m_on == 2) m_level(32); }
    if (m.sound) { play(S_CURSOR); m.sound = 0; }
    title247[1] = 200 + (u32)m.page; title247[14] = (u32)m.row;
    if (dirty && (m.page == M248_START || m.result)) { dirty = 0; keep(&m); due = GrafBase->gf_VBLNumber; }
    if (m.result == M248_GO) return 1;
    if (m.result || (m.page == M248_START && seen > 60 * 40)) break;
    if (late()) continue;
    menu_draw(&m); i = m.page == M248_START ? st : pl;
    if (i != back) { back = i; ground(sc.sc_curScreen); }
    present();
  }
  hush(); f_mus = &f_attr; back = -1; ncel = 0; ground(sc.sc_curScreen); present(); return 0;
}
/* ---------------------------------------------------------------- src/mkhstd.c: enter_initials, get_initial_proc, insert_entry */
static void keep_ranks(void) { hi.sum = set248_sum((const Set248 *)&hi); if (!l248_write(L270_FILE, &hi)) title247[15]++; say(HI270_MSG, (u32)&hi); }
static void initials(int who, int wins)
{
  static const u32 way[4] = {ControlUp, ControlDown, ControlLeft, ControlRight};
  int got[3], n = 0, at = 0, rep = 0, up = 0, i, done = 0; u8 name[3];
  if (who < 1 || who > 2 || wins < (int)hi.e[9].w) return;
  hush(); f_mus = &f_win; m_size = WIN_BYTES; back = -1; music_ready();
  i = want(P_INIT1 + who - 1); while (job_n || (m_on == 1 && m_next < NCH)) { field(); WaitVBL(vbl_io, 1); }
  back = i; ncel = 0; ground(sc.sc_curScreen); title247[1] = 300 + (u32)who; title247[13]++; m_start(); t = 0; due = GrafBase->gf_VBLNumber;
  while (done < 40) {                              /* (the third letter is seen for a moment) */
    u32 b;
    field(); skip = 0; b = raw[who - 1]; if (rep) rep--;
    title247[14] = (u32)(n << 8 | at);
    if (n == 3) done++;
    else if (t >= 0x40 * 20) { got[0] = 2; got[1] = 17; got[2] = 11; n = 3; done = 40; }      /* "hmm crl" */
    else if (b & (ControlUp | ControlDown | ControlLeft | ControlRight)) {
      if (!rep) {
        int o = at; rep = 8;
        if ((b & way[0]) && at / 9 != 0) at -= 9;
        if ((b & way[1]) && at / 9 < 2) at += 9;
        if ((b & way[2]) && at % 9 != 0) at--;
        if ((b & way[3]) && at % 9 != 8) at++;
        if (at != o) play(S_CURSOR);
      }
    }
    else {
      int f = (held[who - 1] & 63) != 0;           /* any button but Start */
      rep = 0;
      if (!f) up = 1;
      else if (up) {                               /* button_wait: each press counts once */
        up = 0;
        if (at != 26) { got[n++] = at; play(S_CURSOR); } else { if (n) n--; play(S_RUB); }
      }
    }
    if (late()) continue;
    for (i = 0; i < n; i++) show(T_BIG + got[i], 128 + 15 * i, 148, 0, 0);
    if (n < 3 && up) {                             /* boxme */
      int x = 62 + 20 * (at % 9), y = 74 + 21 * (at / 9);
      box(B_BLACK + 3, x, y, 20, 3); box(B_BLACK + 3, x, y + 21, 20, 3); box(B_BLACK + 3, x + 20, y, 3, 24); box(B_BLACK + 3, x, y, 3, 21);
    }
    present();
  }
  for (i = 0; i < 3; i++) name[i] = (u8)('A' + got[i]);
  for (i = 0; i < 9 && hi.e[i].w > wins; i++) ;    /* above those with as many */
  for (n = 9; n > i; n--) hi.e[n] = hi.e[n - 1];
  for (n = 0; n < 3; n++) hi.e[i].n[n] = name[n];
  hi.e[i].w = (u8)wins;
  for (i = 28; i >= 0; i -= 4) { both(i); m_level(m_on == 2 ? i : 0); field(); WaitVBL(vbl_io, 1); }
  m_stop(); hush(); keep_ranks();      /* v271: the tune has faded with the page: hush alone brought it up again for a quarter of a second. The table is written in the silence */
  f_mus = &f_attr; m_size = TUNE_BYTES; back = -1; ncel = 0; ground(sc.sc_curScreen); present(); both(32); skip = 0; due = GrafBase->gf_VBLNumber;
}
static s32 num(const char *s) { s32 v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
int main(int argc, char **argv)
{
  MemInfo m; int from = argc > 1 ? (int)num(argv[1]) : 0, i, run[2], runs = 0; u32 *h;
  set248_args(argc, argv); hi270_default(&hi);
  for (i = 2; i < argc; i++) {
    u32 v = (u32)num(argv[i] + 1);
    if (argv[i][0] == 'H' && !(v & 3) && hi270_ok((const Hi270 *)v)) hi = *(const Hi270 *)v;
    if (argv[i][0] == 'I' && runs < 2) run[runs++] = (int)v;
  }
  if (!from) { if (l248_read(L270_FILE) && hi270_ok((const Hi270 *)l248_buf)) hi = *(const Hi270 *)l248_buf; say(HI270_MSG, (u32)&hi); }      /* the disc has just started: the saved table */
  if (!from && l248_load(&set_now)) { if (!set_now.kont) set_now.kont = 5; if (set_now.ver == 1) { set_now.ver = 2; set_now.finish = 0; } set_now.sum = set248_sum(&set_now); set248_levels(); say(SET248_MSG, (u32)&set_now); }      /* the disc has just started: the saved settings, for every program */
  OpenGraphicsFolio(); InitControlPad(2); vbl_io = CreateVBLIOReq();
  if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 5) < 0) { ERR(25, -1); say(0x42594521, 0); exit(0); }     /* two that show in turn; three pages */
  sc.sc_curScreen = 0; vram_io = GetVRAMIOReq(); for (i = 0; i < 5; i++) clear(i);
  DisplayScreen(sc.sc_Screens[1], 0); sound_open();
  bounce = (u8 *)AllocMem(PIECE, MEMTYPE_DRAM);
  if (!bounce || !open_file("TITLE/TITLE.BIN", &f_end) || !open_file("TITLE/PAGES.BIN", &f_pages)) { ERR(26, -1); leave(); }
  have_mus = open_file("TITLE/MUSATTR.BIN", &f_attr) && open_file("TITLE/MUSOPT.BIN", &f_opt) && open_file("HID/MUSPAGE.BIN", &f_win); m_size = TUNE_BYTES;
  art_size = (GetBlockFileSize(&f_end.b) + 2047) & ~2047; art = (u8 *)AllocMem(art_size, MEMTYPE_DRAM | MEMTYPE_AUDIO | MEMTYPE_CEL);
  if (!art) { ERR(27, -1); leave(); }
  seed = GrafBase->gf_VBLNumber * 2654435761u ^ ReadHardwareRandomNumber(); pad = ControlStart; due = GrafBase->gf_VBLNumber; bio = randu(14);
  /* the first page, up as soon as it is there; then the letters and the voices */
  if (from == 0) {   /* v251: the disc has just started: the BBNS picture, a quarter of a second in, two seconds (the title page and the art are read meanwhile), a quarter out */
    int n; i = want(P_BBNS); while (job_n) { field(); WaitVBL(vbl_io, 1); }
    level(i, 0); DisplayScreen(sc.sc_Screens[i], 0); back = i; title247[1] = 90;
    for (n = 2; n <= 32; n += 2) { level(i, n); field(); WaitVBL(vbl_io, 1); }
    want(P_TITLE); ask(&f_end, 0, art_size, art, 0);
    for (n = 0; n < 120 || job_n; n++) { field(); WaitVBL(vbl_io, 1); }
    for (n = 30; n >= 0; n -= 2) { level(i, n); field(); WaitVBL(vbl_io, 1); }
    DisplayScreen(sc.sc_Screens[1], 0); WaitVBL(vbl_io, 1); level(i, 32); skip = 0;
  }
  back = -1; i = want(runs ? P_INIT1 + (run[0] >= 2000) : from == 1 ? P_RANK : from == 2 ? P_STONE : P_TITLE); if (from) ask(&f_end, 0, art_size, art, 0);
  while (job_n) { field(); if (from == 2 && job_n == 1) DisplayScreen(sc.sc_Screens[i], 0); WaitVBL(vbl_io, 1); }
  h = (u32 *)art;
  {
    if (h[0] != 0x454E3436 || h[4] != S_COUNT) { ERR(28, -1); leave(); }
    celr = (Cel *)(h + 6); pic = (Pic *)(celr + h[1]); script = (u16 *)(pic + h[2]); snd = (Snd *)(((u32)(script + h[3]) + 3) & ~3);
    AvailMem(&m, MEMTYPE_DRAM); title247[9] = m.minfo_SysFree + m.minfo_TaskFree;
    /* v248: the attract pages until Start; the start screen until the game begins, or until nobody has touched it for 40 seconds */
    for (i = 0; i < runs; i++) initials(run[i] / 1000, run[i] % 1000);
    if (from == 4) leave();
    if (from != 2) amode(from);
    while (!start_menu()) { skip = 0; page(P_TITLE, 0x40 * 5, P_RAIDEN, BLINK, -1); if (!skip) amode(2); }
  }
  for (i = 28; i >= 0; i -= 4) { both(i); m_level(m_on == 2 ? i : 0); WaitVBL(vbl_io, 1); }     /* Start: a short fade */
  leave(); return 0;
}
