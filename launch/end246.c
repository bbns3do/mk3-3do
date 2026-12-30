/* MK3 3DO port, v246: MK3END, the ending of the one-player game.

   A small program of its own, as the ladder's. The launcher runs it when Shao Kahn has been beaten; after it, the select screen:
     MK3END <player 1> <tower> [<scene to begin with>]
       tower 1 (MASTER) has the page of the gods as well
   In the original's order (src/mkend.c shao_kahn_death_fx after "YOU ARE THE MK3 CHAMPION"), its times in ticks of a field:
     show_ending_story, show_page_o_the_godz, mk3_cast_o_characters, mk3_design_team twice, mk3_thank_you, then game_over: the
     Pit with GAME OVER and arcade_page, the arcade kode.
   Start goes on to the next page (the original has no such button).

   Files: END/STORYnn.BIN, PAGES.BIN and END.BIN (tools/make_end246.py) and
   SOUL/SOUND/MUSSOUL.BIN (the Soul Chamber's, streamed from the story's first page to the thanks: v269). Everything that moves is in memory before
   the cast begins: it is read while the story's first page is up. */
#include "../rt/music190.h"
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
#include "end246_ids.h"

/* for test runs: magic, scene, tick in the scene, frames drawn, ticks, ticks not drawn, errors, last error, sounds, free DRAM,
   waits for the disc (ticks), music read too late, music chunks, most cels, fighter, tower */
volatile u32 end246[16] = {0x454E4432};
#define ERR(c, e) do { if ((s32)(e) < 0) { end246[6]++; end246[7] = (u32)(((c) << 24) | ((e) & 0xffffff)); } } while (0)

typedef struct { u32 pix, plut; s16 x, y; u16 w, h, pad, bits; u32 zero; } Cel;
typedef struct { u16 first, n; } Pic;
typedef struct { u32 off, bytes, rate; } Snd;
static u8 *art; static s32 art_size; static Cel *celr; static Pic *pic; static u16 *script; static Snd *snd;
static s32 p1, tower;

/* ---------------------------------------------------------------- picture */
static ScreenContext sc;
static Item vram_io = -1, vbl_io = -1;
#define NCEL 64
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
static int back = -1;                 /* what each picture starts from: a bitmap, or black */
static void clear(int n) { ERR(1, SetVRAMPages(vram_io, buffer(n), 0, sc.sc_NumBitmapPages, ~0)); }
static void ground(int n) { if (back < 0) clear(n); else ERR(1, CopyVRAMPages(vram_io, buffer(n), buffer(back), sc.sc_NumBitmapPages, ~0)); }
static void present(void)
{
  if (ncel) { cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[sc.sc_curScreen], cel); }
  if ((u32)ncel > end246[13]) end246[13] = (u32)ncel;
  ncel = 0; DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0); sc.sc_curScreen ^= 1;
  if (back < 0) WaitVBL(vbl_io, 1);                /* (the copy waits for the field that shows the new one, the clearing does not) */
  ground(sc.sc_curScreen); end246[3]++;
}
static void still(int n) { DisplayScreen(sc.sc_Screens[n], 0); }      /* a whole page */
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
static DiscFile f_story, f_pages, f_end, f_mus; static int have_mus;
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
static u32 m_next, m_base, m_part, m_frames, m_frem, m_last, m_rate, m_rate8; static s32 m_size, m_gain;
/* v269: from its first note, and past its end on from its own loop point, as the arena plays it (rt/music190.h, mono: half) */
#define M_LOOP (M190_SOUL_LOOP / 2)
static s32 m_off(u32 k, u32 part) { s32 at = (s32)(k * PIECE + part); return at < m_size ? at : M_LOOP + (at - m_size) % (m_size - M_LOOP); }
static s32 m_len(u32 k, u32 part) { s32 n = m_size - m_off(k, part), left = (s32)(PIECE - part); return n < left ? n : left; }      /* a piece over the end takes two reads */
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
  else { m_part += (u32)m_len(m_next, m_part); if (m_part >= PIECE) { m_part = 0; m_next++; end246[12]++; } }
  busy = 0;
}
static int music_wants(void)          /* 1: read the next piece now; -1: the music can wait for another read */
{
  u32 p;
  if (!m_on || !have_mus) return -1;
  if (m_on == 1) return m_next < NCH ? 1 : -1;
  p = m_pos();
  if (p >= m_next * PIECE) { end246[11]++; m_next = p / PIECE + 1; m_part = 0; }       /* it never came: the ring goes round once */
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
  if (w == 1) { if (fetch(&f_mus, ring + (m_next % NCH) * PIECE + m_part, m_len(m_next, m_part), m_off(m_next, m_part))) busy = 2; else ERR(7, -1); return; }
  if (w < 0 && job_n) { Job *j = &jobs[0]; if (fetch(j->f, j->vram ? bounce : j->to, ((j->left < PIECE ? j->left : PIECE) + 2047) & ~2047, j->at)) busy = 1; else { ERR(8, -1); job_n = 0; } }
}

/* ---------------------------------------------------------------- sound: three voices, and the music's */
#define NV 3
#define GAIN (0x5000 * g_sound >> 8)
static Item vins[NV], vatt[NV], vlg[NV], vrg[NV], smp[S_COUNT]; static u32 vend[NV]; static int snd_ok, step;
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
  vend[b] = now + snd[s].bytes * m_rate / snd[s].rate + 2; end246[8]++;
}
static void music_ready(void)
{
  if (!snd_ok || !have_mus || m_on) return;
  if (!ring) ring = (u8 *)AllocMem(NCH * PIECE, MEMTYPE_DRAM | MEMTYPE_AUDIO);
  if (!ring) { ERR(23, -1); return; }
  msmp = sample(ring, NCH * PIECE, 1); if (msmp < 0) { ERR(24, msmp); return; }
  m_next = m_base = m_part = 0; m_on = 1;
}


/* ---------------------------------------------------------------- one tick */
static u32 due, pad, seed; static int skip, t, firm = 20;       /* t: ticks of this scene; firm: until then Start does nothing */
static void field(void)       /* what every tick does; skip: Start went down */
{
  u32 b = 0, was = pad;
  end246[4]++; due++; t++; end246[2] = (u32)t; seed = seed * 1103515245u + GrafBase->gf_VBLNumber + 12345;
  DoControlPad(set_pad, &b, ~0);
  { static const u32 b7[7] = {ControlA, ControlB, ControlC, ControlLeftShift, ControlRightShift, ControlX, ControlStart}; int k;        /* v249: the button that pauses is Start too */
    for (k = 0; k < 7; k++) if (S248_AT(set_now.btn[set_pad - 1], k) == 6 && (b & b7[k])) b |= ControlStart; }
  pad = b; if ((b & ControlStart) && !(was & ControlStart) && t > firm) skip = 1;
  disc();
}
static void idle(int n) { while (n-- > 0 && !skip) { field(); WaitVBL(vbl_io, 1); } due = GrafBase->gf_VBLNumber; }     /* a page that does not move */
static void settle(int n) { while (job_n > n) { field(); end246[10]++; WaitVBL(vbl_io, 1); } due = GrafBase->gf_VBLNumber; }  /* until n jobs are left: the disc is behind when a page was skipped */
static int late(void)         /* worked out, not drawn */
{
  int k = (s32)(GrafBase->gf_VBLNumber - due);
  if (k > 0 && k < 5) { end246[5]++; ncel = 0; return 1; }
  if (k >= 5) due = GrafBase->gf_VBLNumber;
  return 0;
}
static void scene(int n, int from) { end246[1] = (u32)n; t = 0; skip = 0; back = from; ncel = 0; ground(sc.sc_curScreen); due = GrafBase->gf_VBLNumber; }
static void dark(int n) { back = -1; ncel = 0; ground(sc.sc_curScreen); present(); idle(n); }
static void row(int first, int n, int y) { while (n--) show(first++, 0, y, 0, 0); }

/* ---------------------------------------------------------------- the cast */
typedef struct { const Guy *g; int phase, pc, left, now, wait, flip; s32 x, y, vx, vy; } Dude;     /* phase: 1 rising, 2 the jump, 3 the victory, 4 off, 0 gone */
static Dude dude[2];
static void begin(Dude *d, int s) { d->pc = s; d->left = 0; }
static void act(Dude *d)
{
  while (d->left == 0) {
    int v = script[d->pc++];
    if (v == 0xFFFF) { d->left = -1; return; }
    if ((v & 0xFF00) == 0xFE00) { play(v & 0x80 ? S_STEP + (step++ & 3) : v & 0x7F); continue; }
    d->now = v; d->left = script[d->pc++];
  }
  if (d->left > 0) d->left--;
}
static void enter(Dude *d, const Guy *g)      /* take_a_bow */
{
  if (!g->x) { d->phase = 0; return; }
  d->g = g; d->phase = 1; d->flip = 0; d->x = (s32)g->x << 16; d->y = (s32)(221 - feet[g->who] + 0x90) << 16; d->vx = 0; d->vy = -501350; begin(d, g->up);   /* SCY(0x90000) */
}
static void dude_tick(Dude *d)
{
  int floor;
  if (!d->phase) return;
  floor = 221 - feet[d->g->who]; d->x += d->vx; d->y += d->vy;
  if (d->phase == 1) { if ((d->y >> 16) <= floor) d->phase = 2; }
  else if (d->phase == 2) {
    d->vy += 41779;                                              /* SCY(0xc000) */
    if ((d->y >> 16) >= floor && d->vy > 0) { d->y = (s32)floor << 16; d->vy = 0; d->phase = 3; d->wait = 0xC0; play(2); begin(d, d->g->win); }     /* TS_FEET_LAND is RSND_FS3 */
  }
  else if (d->phase == 3) {
    if (--d->wait == 0) { d->phase = 4; d->wait = 0x40; d->flip = d->x < (160L << 16); d->vx = d->flip ? -419430 : 419430; begin(d, d->g->run); }     /* run_away: SCX(0x80000) */
  }
  else if (--d->wait == 0) { d->phase = 0; return; }
  act(d);
}
static void roof(int guys, int title, int names, int n)
{
  if (guys) { dude_tick(&dude[0]); dude_tick(&dude[1]); }
  field(); if (late()) return;
  show(P_STORM + t / 7 % 6, 0, 0, 0, 0); show(P_BURN + t / 5 % 8, 0, 0, 0, 0);
  if (title) show(P_CASTTITLE, 0, 0, 0, 0);
  if (dude[0].phase) show(dude[0].now, dude[0].x >> 16, dude[0].y >> 16, dude[0].flip, 0);
  if (dude[1].phase) show(dude[1].now, dude[1].x >> 16, dude[1].y >> 16, dude[1].flip, 0);
  row(names, n, 0); present();
}
static void the_cast(void)
{
  int i, k;
  scene(3, 3); dude[0].phase = dude[1].phase = 0;
  for (k = 0; k < 0x70 && !skip; k++) roof(0, 1, 0, 0); for (k = 0; k < 0x10 && !skip; k++) roof(0, 0, 0, 0);
  for (i = 0; i < 8 && !skip; i++) {
    enter(&dude[0], &cast[i].g[0]); enter(&dude[1], &cast[i].g[1]);
    for (k = 0; k < (i < 7 ? 0x150 : 0x50) && !skip; k++) roof(1, 0, cast[i].names, cast[i].n);
  }
  for (k = 0; k < 0x70 && !skip; k++) roof(0, 0, cast[7].names, cast[7].n);
  dark(8);
}

/* ---------------------------------------------------------------- the teams */
/* the first ones in front (ozval 10, 9 ...) */
static u16 faded[2][64];
static void team_page(int w)
{
  int i, k, e, n = 0; int shown[8];
  static const u8 fade[18] = {0, 0, 8, 16, 24, 32, 40, 48, 56, 64, 72, 80, 88, 96, 104, 112, 120, 128};
  scene(4 + w, -1);
#define DRAW(names, nn, fresh, f) do { field(); if (!late()) { int q_; show(team[w].title, 0, 0, 0, 0); for (q_ = n - 1; q_ >= 0; q_--) show(shown[q_], 0, 0, 0, q_ >= (fresh) && (f) < 128 ? faded[q_ - (fresh)] : 0); row(names, nn, 0); present(); } } while (0)
  for (k = 0; k < 0x30 && !skip; k++) DRAW(0, 0, 9, 128);
  for (e = 0; e < team[w].n && !skip; e++) {
    int first = n;
    for (i = 0; i < team[w].e[e].nf && n < 8; i++) shown[n++] = team[w].e[e].face + i;
    play(S_BELL);
    for (k = 0; k < 0x70 && !skip; k++) {
      int f = k < 18 ? fade[k] : 128;
      if (f < 128) for (i = first; i < n; i++) {        /* fadeproc: their greys come up in eighteen ticks */
        int c, q; for (c = 0; c < pic[shown[i]].n && c < 2; c++) { const u16 *from = (u16 *)(art + celr[pic[shown[i]].first + c].plut); int m = celr[pic[shown[i]].first + c].bits == 4 ? 16 : 32;
          for (q = 0; q < m; q++) { int v = from[q]; faded[i - first][32 * c + q] = (u16)(((v >> 10 & 31) * f >> 7) << 10 | ((v >> 5 & 31) * f >> 7) << 5 | ((v & 31) * f >> 7)); } }
      }
      DRAW(team[w].e[e].names, team[w].e[e].nn, first, f);
    }
  }
  if (!skip) play(S_BELL);
  for (k = 0; k < 0xC0 + 0x20 && !skip; k++) DRAW(0, 0, 9, 128);
  dark(8 + 4);
}

/* ---------------------------------------------------------------- the thanks */
static void thank_you(void)
{
  int k, at, end = 0, i;
  for (i = 0; i < 6; i++) end += thanks[i].ticks;
  scene(6, 4);
  for (k = 0; k < end + 0xC0 && !skip; k++) {
    field(); if (late()) continue;
    show(P_TORCH + t / 5 % 6, 0, 0, 0, 0);
    for (i = 0, at = 0; i < 6 && at <= k; at += thanks[i++].ticks) show(thanks[i].text, 0, 0xFF - (k - at), 0, 0);     /* set_letter_vel: a row a tick */
    present();
  }
  if (!skip) for (k = 32; k >= 0; k -= 2) { level(0, k); level(1, k); idle(1); }
  dark(2); level(0, 32); level(1, 32);
}

/* ---------------------------------------------------------------- the pages */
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
  end246[1] = 99;
  if (snd_ok) { for (i = 7; i >= 0; i--) { for (k = 0; k < NV; k++) { TweakKnob(vlg[k], GAIN * i / 8); TweakKnob(vrg[k], GAIN * i / 8); } WaitVBL(vbl_io, 1); } for (k = 0; k < NV; k++) StopInstrument(vins[k], NULL); }
  if (mins >= 0) StopInstrument(mins, NULL);
  if (busy) { WaitIO(rq); busy = 0; }
  KillEventUtility(); DeleteBasicDisplay(&sc); say(0x42594521, 0); exit(0);
}
static int randu(int n) { seed = seed * 1103515245u + 12345; return (int)((seed >> 16) % (u32)n); }
static void kode(void)                   /* arcade_page */
{
  static const u32 codes[6] = {0x227227, 0x050050, 0x833833, 0x300003, 0x880088, 0x033330};
  u32 c = codes[randu(randu(1000) < 200 ? 6 : randu(1000) < 450 ? 4 : 2)]; int i, x = 104;
  for (i = 0; i < 6; i++) { int s = (int)(c >> (20 - 4 * i)) & 15; show(P_SYMBOL + s, x, 102, 0, 0); x += symbol_w[s] + 2; }
  cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[3], cel); ncel = 0;
}
static s32 num(const char *s) { s32 v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
#define PAGE 153600
#define GO(n) if (from <= (n))
int main(int argc, char **argv)
{
  char name[20]; MemInfo m; int from = 0, i; u32 *h;
  p1 = argc > 1 ? num(argv[1]) : 4; tower = argc > 2 ? num(argv[2]) : 2; from = argc > 3 && argv[3][0] <= '9' ? num(argv[3]) : 0;
  set248_args(argc, argv);
#ifdef E246_ARGS      /* tests */
  { static const s32 v[3] = {E246_ARGS}; p1 = v[0]; tower = v[1]; from = (int)v[2]; }
#endif
  if (p1 > 14) p1 = 4;
  end246[14] = (u32)p1; end246[15] = (u32)tower;
  OpenGraphicsFolio(); InitControlPad(2); vbl_io = CreateVBLIOReq();
  if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 5) < 0) { ERR(25, -1); say(0x42594521, 0); exit(0); }     /* two that show in turn; 2 the gods, then GAME OVER; 3 the Rooftop, then the kode; 4 the Balcony */
  sc.sc_curScreen = 0; vram_io = GetVRAMIOReq(); for (i = 0; i < 5; i++) clear(i);
  still(1); sound_open();
  strcpy(name, "END/STORY00.BIN"); name[9] = (char)('0' + p1 / 10); name[10] = (char)('0' + p1 % 10);
  bounce = (u8 *)AllocMem(PIECE, MEMTYPE_DRAM);
  if (!bounce || !open_file("END/END.BIN", &f_end) || !open_file("END/PAGES.BIN", &f_pages) || !open_file(name, &f_story)) { ERR(26, -1); leave(); }
  have_mus = open_file("SOUL/SOUND/MUSSOUL.BIN", &f_mus) || open_file("END/MUSSOUL.BIN", &f_mus); if (have_mus) m_size = GetBlockFileSize(&f_mus.b);
  art_size = (GetBlockFileSize(&f_end.b) + 2047) & ~2047; art = (u8 *)AllocMem(art_size, MEMTYPE_DRAM | MEMTYPE_AUDIO | MEMTYPE_CEL);
  if (!art) { ERR(27, -1); leave(); }
  seed = GrafBase->gf_VBLNumber * 2654435761u ^ ReadHardwareRandomNumber(); pad = ControlStart; due = GrafBase->gf_VBLNumber;

  /* show_ending_story: the tune's first six seconds and the first page, then both begin and the rest is read behind them.
     v269: the Soul Chamber's tune from here to the thanks, as the arcade has it (mkend.c: "music loaded on ending screen SCA3(0x21)", and the
     line in show_ending_story that starts TRK_SOUL, commented out). Win95 plays its game-over jingle here and this tune from the cast on */
  if (from < 1) {
    music_ready(); ask(&f_story, 0, PAGE, buffer(0), 1);
    settle(0); end246[1] = 1; end246[10] = 0; firm = 120; still(0); m_start(); t = 0; skip = 0;
    ask(&f_story, PAGE, PAGE, buffer(1), 1);
  }
  i = job_n; ask(&f_end, 0, art_size, art, 0); if (tower == 1 && from < 3) ask(&f_pages, 0, PAGE, buffer(2), 1);
  ask(&f_pages, PAGE, PAGE, buffer(3), 1); ask(&f_pages, 2 * PAGE, PAGE, buffer(4), 1);
  i = job_n - i;     /* what is asked for after the second page */
  AvailMem(&m, MEMTYPE_DRAM); end246[9] = m.minfo_SysFree + m.minfo_TaskFree;
  if (from < 1) {
    idle(0x40 * 10); settle(i); still(1); t = 0; skip = 0; idle(0x40 * 10);
  }
  settle(0); music_ready();
  h = (u32 *)art; celr = (Cel *)(h + 6); pic = (Pic *)(celr + h[1]); script = (u16 *)(pic + h[2]); snd = (Snd *)(((u32)(script + h[3]) + 3) & ~3);
  if (h[0] != 0x454E3436 || h[4] != S_COUNT) { ERR(28, -1); leave(); }
  /* show_page_o_the_godz */
  if (tower == 1 && from < 3) { end246[1] = 2; t = 0; skip = 0; still(2); idle(40 * 15); }
  firm = 20;
  sc.sc_curScreen = 0; dark(8);
  while (m_on == 1 && m_next < NCH) { field(); end246[10]++; WaitVBL(vbl_io, 1); }
  m_start(); ask(&f_pages, 3 * PAGE, PAGE, buffer(2), 1);
  GO(3) the_cast();
  settle(0); ask(&f_pages, 4 * PAGE, PAGE, buffer(3), 1);
  GO(4) team_page(0);
  GO(5) team_page(1);
  GO(6) thank_you();
  for (i = 31; i >= 0 && m_on == 2; i -= 4) { m_level(i); idle(1); }
  m_stop(); settle(0); kode();
  /* game_over, and the arcade kode's page */
  end246[1] = 7; t = 0; skip = 0; still(2); idle(0x40 * 6);
  end246[1] = 8; t = 0; skip = 0; level(3, 0); still(3); for (i = 0; i <= 32 && !skip; i++) { level(3, i); idle(1); } level(3, 32); idle(0x40 * 4);
  back = -1; ncel = 0; clear(0); still(0); WaitVBL(vbl_io, 2);
  leave(); return 0;
}
