/* MK3 3DO port, v252: MK3HID, the hidden game (src/mkmark.c), for the kombat kode 642-468; the launcher runs it from the VS screen in
   place of the match, and it ends in the title page, as the original's does (mkr1.c space_game: game_over).

   First the round's message (mkr1.c r_space_game), then mkmain.c hidden_game_load's page, then the game, one tick a field: two
   ships of three lives each, 44 enemies that dive out of their formation, 90 seconds. The original runs an engine process for each
   enemy, missile, star and explosion; here each is a record that is stepped once a tick, in the same order of checks.
   Disc, music and sound: launch/title247.c's. Files (tools/make_hidden252.py): HID/. */
#include "types.h"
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
#include "hidden252_ids.h"

/* for test runs: magic, step, player 1's ships, player 2's, ticks, ticks not drawn, errors, last error, sounds, free DRAM, enemies
   left, music read too late, music pieces, chance to dive, chance to shoot, most cels */
volatile u32 hid252[16] = {0x48494432};
#define ERR(c, e) do { if ((s32)(e) < 0) { hid252[6]++; hid252[7] = (u32)(((c) << 24) | ((e) & 0xffffff)); } } while (0)
typedef struct { u32 off; u16 w, h; s16 x, y; } Pic;
typedef struct { u32 off, bytes, rate; } Snd;
static u8 *art; static s32 art_size; static Pic *pic; static Snd *snd;
/* ---------------------------------------------------------------- picture */
static ScreenContext sc;
static Item vram_io = -1, vbl_io = -1;
#define NCEL 220
static CCB cel[NCEL]; static int ncel;
#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE)
static void put(void *data, int w, int h, int x, int y, s32 hdx, s32 vdy, u32 bgnd)
{
  CCB *c;
  if (ncel >= NCEL) return;
  c = &cel[ncel++];
  c->ccb_Flags = FLAGS | bgnd;
  c->ccb_NextPtr = c + 1;
  c->ccb_SourcePtr = (CelData *)data;
  c->ccb_XPos = x << 16; c->ccb_YPos = y << 16;
  c->ccb_HDX = hdx; c->ccb_HDY = 0; c->ccb_VDX = 0; c->ccb_VDY = vdy; c->ccb_HDDX = 0; c->ccb_HDDY = 0;
  c->ccb_PIXC = 0x1F001F00u;
  c->ccb_PRE0 = ((u32)(h - 1) << 6) | PRE0_LINEAR | PRE0_BPP_16;
  c->ccb_PRE1 = ((u32)((w + 1) / 2 - 2) << 16) | (u32)(w - 1) | PRE1_TLLSB_PDC0;
}
static void pic_at(int n, int x, int y) { const Pic *p = &pic[n]; if (x < 320 && y < 240 && x + p->w > 0 && y + p->h > 0) put(art + p->off, p->w, p->h, x, y, 1 << 20, 1 << 16, 0); }
static u32 dot[2][2] = {{0x42844284, 0x42844284}, {0x4C004C00, 0x4C004C00}};   /* the missiles, as mkobj.c colours its boxes */
static void box(int c, int x, int y, int w, int h) { if (y < 240 && y + h > 0) put(dot[c], 4, 1, x, y, (w << 20) >> 2, h << 16, 0); }
static void present(void)
{
  if ((u32)ncel > hid252[15]) hid252[15] = (u32)ncel;
  if (ncel) { cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[sc.sc_curScreen], cel); }
  ncel = 0; DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0); sc.sc_curScreen ^= 1; WaitVBL(vbl_io, 1);
  ERR(1, SetVRAMPages(vram_io, sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer, 0, sc.sc_NumBitmapPages, ~0));
}

/* ---------------------------------------------------------------- the disc: one read at a time, the music's first */
#define PIECE 32768
typedef struct { BlockFile b; Item rq; } DiscFile;       /* (a request belongs to its file) */
static Item rq = -1; static int busy;    /* busy: 1 a job's piece, 2 the music's */
static DiscFile f_tune, *f_mus = &f_tune; static int have_mus;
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
static s32 m_off(u32 k) { return (s32)k * PIECE; }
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
  { m_next++; hid252[12]++; }
  busy = 0;
}
static int music_wants(void)          /* 1: read the next piece now; -1: the music can wait for another read */
{
  u32 p;
  if (!m_on || !have_mus) return -1;
  if (m_on == 1) return m_next < NCH ? 1 : -1;
  p = m_pos();
  {
  if (p + 1200 >= (u32)m_size) { m_stop(); return -1; }              /* it ends in silence: stopped before the ring comes round */
  if ((s32)(m_next * PIECE) >= m_size) return -1;                    /* all of it has been read */
  }
  if (p >= m_next * PIECE) { hid252[11]++; m_next = p / PIECE + 1; }       /* it never came: the ring goes round once */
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
  vend[b] = now + snd[s].bytes * m_rate / snd[s].rate + 2; hid252[8]++;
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

/* ---------------------------------------------------------------- the game */
static u32 due, pad[2], seed; static int shut;      /* shut: f_nosound */
static u32 rnd(void) { seed = seed * 1103515245u + 12345; return seed >> 8 ^ seed >> 21; }
static int randu(int n) { return 1 + (int)(rnd() % (u32)n); }
static int randper(int n) { return (int)(rnd() % 1000) < n; }
static void sound(int s) { if (!shut) play(s); }
static void field(void)
{
  int k; u32 b;
  hid252[4]++; due++;
  for (k = 0; k < 2; k++) { b = 0; if (DoControlPad(k + 1, &b, ~0) < 0) b = 0; pad[k] = b; }
  disc();
}
static int late(void)
{
  int k = (s32)(GrafBase->gf_VBLNumber - due);
  if (k > 0 && k < 5) { hid252[5]++; return 1; }
  if (k >= 5) due = GrafBase->gf_VBLNumber;
  return 0;
}
static int fires(int pl)      /* P1B0, the high punch: either punch of the player's own layout */
{
  static const u32 mask[7] = {ControlA, ControlB, ControlC, ControlLeftShift, ControlRightShift, ControlX, ControlStart}; int k;
  for (k = 0; k < 7; k++) if ((pad[pl] & mask[k]) && S248_AT(set_now.btn[pl], k) < 2) return 1;
  return 0;
}
#define SX(v) ((v) * 80 / 100)
#define SY(v) ((v) * 85 / 100)
#define FSX(v) ((s32)(0.8 * (v)))
#define FSY(v) ((s32)(0.85 * (v)))
typedef struct { s32 x, y, vx, vy; } Ob;            /* 16.16 */
typedef struct { Ob o; int up, ships, again, held; Ob shot[4]; int shots[4]; } Ship;
typedef struct { Ob o; s16 bx, by; u8 pic, step; s16 at, left; s32 kx, ky; } Enemy;      /* step: 0 gone, 1 in its place, 2 has waited a tick, 3 dives, 4 comes back */
typedef struct { s16 x, y, t, big; } Boom;
#define NE 44
#define NM 20
#define NB 24
#define NS 101
static Ship ship[2]; static Enemy en[NE]; static Ob mis[NM], star[NS]; static u8 mis_on[NM]; static Boom boom[NB];
static int missiles, wave_x, wave_y, dive, shoot, left, over, over_snd, over_t, toast[4], turn, wave_dir, wave_t;
static int XI(const Ob *o) { return (int)(o->x >> 16); }
static int YI(const Ob *o) { return (int)(o->y >> 16); }
static void explode(int x, int y, int big) { int i; for (i = 0; i < NB; i++) if (boom[i].t <= 0) { boom[i].x = (s16)x; boom[i].y = (s16)y; boom[i].t = 1; boom[i].big = (s16)big; return; } }
static int hit(const Ob *a, int aw, int ah, const Ob *b, int bw, int bh) { int ax = XI(a), ay = YI(a), bx = XI(b), by = YI(b); return !(bx + bw - 1 < ax || by + bh - 1 < ay || ax + aw - 1 < bx || ay + ah - 1 < by); }
static void finish(int s, int t) { if (!over) { over = 1; over_snd = s; over_t = t; } }                 /* game_over_w, game_over_d */
/* are_we_hitting_player, kill_player */
static int kills(const Ob *o, int w, int h)
{
  int k, got = 0, i;
  for (k = 0; k < 2; k++) if (ship[k].up && hit(o, w, h, &ship[k].o, pic[P_SHIP1 + 2 * k].w, pic[P_SHIP1 + 2 * k].h)) got |= 1 << k;
  for (k = 0; k < 2; k++) if (got >> k & 1) {
    sound(S_BOOM2); for (i = 0; i < 4; i++) if (!toast[i]) { toast[i] = 0x30; break; }
    explode(XI(&ship[k].o) + 2, YI(&ship[k].o) + 5, 1); ship[k].up = 0;
    if (--ship[k].ships > 0) ship[k].again = 100;
  }
  if (got && (ship[0].ships <= 0 || ship[1].ships <= 0)) finish(S_PATHETIC, 2 + 0xC0);
  return got;
}
static int shot(const Ob *o, int w, int h)         /* are_we_shot */
{
  int k, i;
  for (k = 0; k < 2; k++) for (i = 0; i < 4; i++) if (ship[k].shots[i] && hit(o, w, h, &ship[k].shot[i], 3, 6)) { explode(XI(o), YI(o), 0); ship[k].shots[i] = 0; missiles--; return 1; }
  return 0;
}
static const struct { s32 x, y; s16 time, shot; } path[24] = {
  {FSX(0x08000), FSY(0x10000), 1, 20}, {FSX(0x10000), FSY(0x10000), 1, 20}, {FSX(0x18000), FSY(0x10000), 2, 20}, {FSX(0x20000), FSY(0x10000), 2, 20}, {FSX(0x28000), FSY(0x10000), 4, 20}, {FSX(0x30000), FSY(0x10000), 4, 20},
  {FSX(0x28000), FSY(0x10000), 8, 20}, {FSX(0x20000), FSY(0x10000), 8, 20}, {FSX(0x18000), FSY(0x10000), 10, 20}, {FSX(0x10000), FSY(0x10000), 10, 20}, {FSX(0x08000), FSY(0x10000), 12, 20}, {0, FSY(0x10000), 12, 20},
  {-FSX(0x08000), FSY(0x10000), 15, 20}, {-FSX(0x10000), FSY(0x10000), 15, 20}, {-FSX(0x18000), FSY(0x10000), 17, 20}, {-FSX(0x20000), FSY(0x10000), 17, 20}, {-FSX(0x28000), FSY(0x10000), 20, 20}, {-FSX(0x30000), FSY(0x10000), 20, 20},
  {-FSX(0x28000), FSY(0x10000), 21, 20}, {-FSX(0x20000), FSY(0x10000), 21, 20}, {-FSX(0x18000), FSY(0x10000), 22, 20}, {-FSX(0x10000), FSY(0x10000), 22, 20}, {0, 0, 1, 20}, {0, 0, 0, 0}};
static s32 mul(s32 a, s32 b) { int n = (a < 0) ^ (b < 0); u32 r; if (a < 0) a = -a; if (b < 0) b = -b; r = ((u32)(a >> 16) * (u32)(b >> 16) << 16) + (u32)(a >> 16) * (u32)(b & 0xffff) + (u32)(a & 0xffff) * (u32)(b >> 16) + ((u32)(a & 0xffff) * (u32)(b & 0xffff) >> 16); return n ? -(s32)r : (s32)r; }
static void along(Enemy *e) { e->o.vx = mul(path[e->at].x, e->kx); e->o.vy = mul(path[e->at].y, e->ky); e->left = path[e->at].time; }
static void gone(Enemy *e, int loud) { if (loud) sound(S_BOOM1 + (turn = (turn + 1) % 3)); e->step = 0; if (--left == 0) finish(S_OMAW, 2 + 0xC0); }
static int toward(s32 *p, int to, int max) { int d = to - (int)(*p >> 16); if (d > max) d = max; if (d < -max) d = -max; *p += (s32)d << 16; d = (int)(*p >> 16) - to; return d < 0 ? -d : d; }
static void enemy(Enemy *e)                         /* baiter_enemy, follow_path: up to its next sleep */
{
  int w = pic[e->pic].w, h = pic[e->pic].h, i;
  if (e->step == 2) {                               /* it has slept in its place: does it dive? */
    if (!randper(dive)) e->step = 1;
    else { e->kx = randu(FSX(0x20000) * 2) - FSX(0x20000); e->ky = FSY(0x12000) + randu(FSY(0x2000) * 2) - FSY(0x2000); e->at = 0; along(e); e->step = 3; if (XI(&e->o) < -32) e->o.x = -32 << 16; if (XI(&e->o) > 352) e->o.x = 352 << 16; return; }
  }
  else if (e->step == 3) {
    if (shot(&e->o, w, h)) { gone(e, 0); return; }
    if (kills(&e->o, w, h)) { gone(e, 0); return; }
    if (randper(path[e->at].shot + shoot) && missiles < 10 - 7) {      /* start_enemy_missile: BOXPRIM_SIZE */
      for (i = 0; i < NM; i++) if (!mis_on[i]) { mis_on[i] = 1; mis[i].x = e->o.x + (3 << 16); mis[i].y = e->o.y; mis[i].vx = 0; mis[i].vy = 2 << 16; missiles++; break; }
    }
    if (--e->left <= 0) { e->at++; if (!path[e->at].time) { e->o.vx = e->o.vy = 0; e->o.y = -5 << 16; e->step = 4; } else along(e); }
    if (e->step == 3) { if (XI(&e->o) < -32) e->o.x = -32 << 16; if (XI(&e->o) > 352) e->o.x = 352 << 16; return; }
  }
  else if (e->step == 4) {
    if (shot(&e->o, w, h) || kills(&e->o, w, h)) { gone(e, 1); return; }
  }
  if (e->step == 4) {
    i = toward(&e->o.x, wave_x + e->bx, 2); i += toward(&e->o.y, wave_y + e->by, 2);
    if (i >= 2) return;
    e->step = 1;
  }
  e->o.x = (s32)(wave_x + e->bx) << 16; e->o.y = (s32)(wave_y + e->by) << 16; e->o.vx = e->o.vy = 0;
  if (shot(&e->o, w, h) || kills(&e->o, w, h)) { gone(e, 1); return; }
  e->step = 2;
}
static void new_ship(int k) { ship[k].o.x = (s32)(k ? SX(0x140) : SX(0x50)) << 16; ship[k].o.y = (s32)SY(0xe0) << 16; ship[k].o.vx = 0; ship[k].up = 1; }
static void move(Ob *o) { o->x += o->vx; o->y += o->vy; }
static void draw(int flick)
{
  int i, k; u8 *to;
  /* the stars, behind everything: a pixel each, straight into the bitmap (lines lie in pairs); as cels they cost the console more than all the rest */
  to = (u8 *)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for (i = 0; i < NS; i++) { int x = XI(&star[i]), y = YI(&star[i]); if (y >= 0 && y < 240) *(volatile u16 *)(to + (y >> 1) * 1280 + x * 4 + (y & 1) * 2) = 0x001F; }
  for (i = 0; i < NE; i++) if (en[i].step) pic_at(en[i].pic, XI(&en[i].o), YI(&en[i].o));
  for (k = 0; k < 2; k++) {
    if (ship[k].up) pic_at(P_SHIP1 + 2 * k + flick, XI(&ship[k].o), YI(&ship[k].o));
    for (i = 0; i < 4; i++) if (ship[k].shots[i]) box(0, XI(&ship[k].shot[i]), YI(&ship[k].shot[i]), 3, 6);
  }
  for (i = 0; i < NM; i++) if (mis_on[i]) box(1, XI(&mis[i]), YI(&mis[i]), 3, 6);
  for (i = 0; i < NB; i++) if (boom[i].t > 0) pic_at((boom[i].big ? P_EXPLD1 : P_EXPLD6) + (boom[i].t - 1) / 2, boom[i].x, boom[i].y);
}
static void game(void)
{
  static const u8 rows[4] = {P_ENEMY3, P_ENEMY9, P_ENEMY5, P_ENEMY1}; int i, k, n, flick = 0, time;
  for (i = 0; i < NE; i++) {
    Enemy *e = &en[i]; k = i / 14; e->pic = rows[k]; e->step = 1;
    e->bx = (s16)(k < 3 ? SX(15 * (i % 14)) : SX(50 + 100 * (i - 42))); e->by = (s16)(k < 3 ? SY(20 + 20 * k) : 0);
  }
  for (i = 0; i < NS; i++) { star[i].x = (s32)(randu(320) - 1) << 16; star[i].y = (s32)(randu(SY(254)) - 1) << 16; star[i].vy = randu(FSY(0x20000)) + FSY(0x20000); }
  left = NE; wave_y = SY(40); shoot = dive = 3; ship[0].ships = ship[1].ships = 3; new_ship(0); new_ship(1); wave_dir = 1;
  due = GrafBase->gf_VBLNumber;
  for (time = 60 * 60 / 2 * 3; ; time--) {
    field();
    /* move_player_ships, watch_buttons_or_missiles */
    for (k = 0; k < 2; k++) {
      Ship *s = &ship[k];
      for (i = 0; i < 4; i++) if (s->shots[i] && YI(&s->shot[i]) < 0) { s->shots[i] = 0; missiles--; }
      if (s->up) {
        n = (pad[k] & ControlLeft ? -2 : 0) + (pad[k] & ControlRight ? 2 : 0);
        if (XI(&s->o) <= 5 && n < 0) n = 0;
        if (XI(&s->o) >= SX(386) - 16 && n > 0) n = 0;
        s->o.vx = (s32)n << 16;
        for (i = 0; i < 4 && s->shots[i]; i++) ;
        if (i < 4) {
          n = fires(k);
          if (n && !s->held) { sound(S_FIRE); s->shots[i] = 1; s->shot[i].x = s->o.x + (3 << 16); s->shot[i].y = s->o.y; s->shot[i].vx = 0; s->shot[i].vy = -5 << 16; missiles++; }
          s->held = n;
        }
      }
      else if (s->again && --s->again == 0) new_ship(k);
    }
    if (time % 3 == 0) flick ^= 1;
    if (time == 0) finish(S_PATHETIC, 0xC0);
    /* move_wave: a pixel every other tick, there and back */
    if (++wave_t >= 2) {
      wave_t = 0; wave_x += wave_dir;
      if (wave_dir > 0 && wave_x > SX(155)) { wave_dir = -1; dive += 2; shoot += 5; if (shoot > 25) { shoot += 25; dive = shoot; } }
      else if (wave_dir < 0 && wave_x <= 0) wave_dir = 1;
    }
    for (i = 0; i < NE; i++) if (en[i].step) enemy(&en[i]);
    for (i = 0; i < NM; i++) if (mis_on[i] && (YI(&mis[i]) > SY(260) || kills(&mis[i], 3, 6))) { mis_on[i] = 0; missiles--; }
    for (i = 0; i < NB; i++) if (boom[i].t > 0 && ++boom[i].t > (boom[i].big ? 10 : 6)) boom[i].t = 0;
    for (i = 0; i < 4; i++) if (toast[i] && --toast[i] == 0) sound(S_TOASTY);
    if (over) {
      if (over == 1) { m_stop(); for (i = 0; i < NV; i++) if (snd_ok) StopInstrument(vins[i], NULL); over = 2; }
      else if (over == 2) { over = 3; sound(over_snd); shut = 1; }
      else if (--over_t <= 0) break;
    }
    hid252[2] = (u32)ship[0].ships; hid252[3] = (u32)ship[1].ships; hid252[10] = (u32)left; hid252[13] = (u32)dive; hid252[14] = (u32)shoot;
    /* the engine adds the speeds as it draws */
    for (k = 0; k < 2; k++) { if (ship[k].up) move(&ship[k].o); for (i = 0; i < 4; i++) if (ship[k].shots[i]) move(&ship[k].shot[i]); }
    for (i = 0; i < NE; i++) if (en[i].step) move(&en[i].o);
    for (i = 0; i < NM; i++) if (mis_on[i]) move(&mis[i]);
    for (i = 0; i < NS; i++) { move(&star[i]); if (YI(&star[i]) > SY(260)) { star[i].y -= (s32)SY(270) << 16; star[i].x = (s32)(randu(320) - 1) << 16; } }
    if (!late()) { draw(flick); present(); }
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
  int i;
  while (busy) { disc(); WaitVBL(vbl_io, 1); }
  if (snd_ok) { m_level(0); for (i = 0; i < NV; i++) { TweakKnob(vlg[i], 0); TweakKnob(vrg[i], 0); StopInstrument(vins[i], NULL); } StopInstrument(mins, NULL); }
  hid252[1] = 9; KillEventUtility(); say(0x42594521, 0); exit(0);
}
static u8 *load(const char *name, s32 *size)
{
  BlockFile f; Item q; u8 *to = 0;
  if (OpenBlockFile((char *)name, &f) < 0) { ERR(20, -1); return 0; }
  *size = (GetBlockFileSize(&f) + 2047) & ~2047; q = CreateBlockFileIOReq(f.fDevice, 0);
  if (q >= 0 && (to = (u8 *)AllocMem(*size, MEMTYPE_DRAM | MEMTYPE_AUDIO | MEMTYPE_CEL)) != 0 && (AsynchReadBlockFile(&f, q, to, *size, 0) < 0 || WaitIO(q) < 0)) { FreeMem(to, *size); to = 0; }
  if (q >= 0) DeleteItem(q);
  CloseBlockFile(&f); if (!to) ERR(21, -1); return to;
}
int main(int argc, char **argv)
{
  MemInfo m; int i; u8 *t2; s32 n2; Item s2 = -1, a2 = -1;
  set248_args(argc, argv); OpenGraphicsFolio(); InitControlPad(2); vbl_io = CreateVBLIOReq();
  if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0) { ERR(22, -1); say(0x42594521, 0); exit(0); }
  sc.sc_curScreen = 0; vram_io = GetVRAMIOReq(); for (i = 0; i < 2; i++) SetVRAMPages(vram_io, sc.sc_Bitmaps[i]->bm_Buffer, 0, sc.sc_NumBitmapPages, ~0);
  DisplayScreen(sc.sc_Screens[1], 0); sound_open();
  if (!(art = load("HID/HID.BIN", &art_size)) || *(u32 *)art != 0x56533532) { ERR(23, -1); leave(); }
  pic = (Pic *)(art + 16); snd = (Snd *)(pic + ((u32 *)art)[1]);
  have_mus = open_file("HID/MUSHID.BIN", &f_tune); m_size = TUNE_BYTES;
  seed = GrafBase->gf_VBLNumber * 2654435761u ^ ReadHardwareRandomNumber(); due = GrafBase->gf_VBLNumber;
  /* mkr1.c msg_round1: ten times six ticks on, six off; two seconds in all */
  hid252[1] = 1; for (i = 0; i < 0x40 * 2; i++) { field(); if (late()) continue; if (i < 120 && i % 12 < 6) pic_at(P_RELLIM, (320 - pic[P_RELLIM].w) / 2, 116); present(); }
  /* hidden_game_load: the page for six seconds, with its tune */
  hid252[1] = 2; t2 = load("HID/MUSPAGE.BIN", &n2);
  if (t2 && snd_ok && (s2 = sample(t2, n2, 0)) >= 0 && (a2 = AttachSample(mins, s2, NULL)) >= 0) { StartInstrument(mins, NULL); m_level(32); }
  due = GrafBase->gf_VBLNumber;
  for (i = 0; i < 0x40 * 6; i++) { field(); if (late()) continue; pic_at(P_PAGE, 0, 0); present(); }
  for (i = 28; i >= 0; i -= 4) { m_level(i); field(); WaitVBL(vbl_io, 1); }
  if (a2 >= 0) { StopInstrument(mins, NULL); DetachSample(a2); }
  if (s2 >= 0) DeleteItem(s2);
  if (t2) FreeMem(t2, n2);
  hid252[1] = 3; music_ready(); while (m_on == 1 && have_mus && m_next < NCH) { field(); WaitVBL(vbl_io, 1); }
  AvailMem(&m, MEMTYPE_DRAM); hid252[9] = m.minfo_SysFree + m.minfo_TaskFree; m_start();
  hid252[1] = 4; game(); leave(); return 0;
}
