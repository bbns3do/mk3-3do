/* MK3 3DO port, v241: MK3LAD, the ladder ("Choose your destiny") of the one-player game.

   A small program of its own, run by the launcher between the select screen and the fights:
     MK3LAD <player 1> <tower> <map> <position> [K<button layout>]
       tower -1       choose one of the three (mkladder.c setup_distant_ladder ... pan_down)
       tower 0, 1, 2  WARRIOR (left), MASTER (middle), NOVICE (right), the game's ladder_order:
                      the view between two fights, moving up to <position> (setup_close_ladder)
   It sends the launcher tower | map << 8, and stays, its picture on screen, until the fight program takes over (leave).

   The steps, the numbers and their order are src/mkladder.c's, one tick a field, worked out for its scale: SCX is 0.80 but
   SCY is 0.85 (system.h SCF_X, SCF_Y; v243, checked against the PlayStation program: v241 took 0.80 for both). The game's
   objects are drawn here as cels straight from their positions.

   Files (tools/make_ladder241.py): LADDER/LADDER.BIN, LADDER/MUSLAD.BIN. */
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
#include "ladder241_ids.h"
#include "ladder241_maps.h"

/* for test runs: magic, step, tower, map, frames drawn, ticks, errors, last error, sounds played, tick of the first music, free DRAM,
   ticks not drawn, scale, ladder y, cels in the last frame, most cels */
volatile u32 lad241[16] = {0x4C414432};
#define ERR(c, e) do { if ((s32)(e) < 0) { lad241[6]++; lad241[7] = (u32)(e); } } while (0)

typedef struct { u32 off; u16 w, h; s16 pad; u16 flags; } Pic;
typedef struct { u32 off, bytes, rate; } Snd;
static u8 *art; static s32 art_size; static Pic *pic; static Snd *snd;
static s32 p1, tower = -1, map, position;
static int bad;   /* the pictures could not be read: the screen stays black and the game goes on */

/* ---------------------------------------------------------------- picture */
static ScreenContext sc;
static Item vram_io = -1;
#define NCEL 96
static CCB cel[NCEL]; static int ncel;
#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE)
static u32 red[2] = {0x3C003C00, 0x3C003C00};   /* solid_backdrop_box: red 0x7f */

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
static void pic_at(int n, int x, int y)
{
  const Pic *p = &pic[n];
  if (x >= 320 || y >= 240 || x + p->w <= 0 || y + p->h <= 0) return;
  put(art + p->off, p->w, p->h, x, y, 1 << 20, 1 << 16, 0);
}
/* picture n (the first of its five sizes, step apart) at 256/scale of its full size: the smallest stored copy that is large enough */
static const s16 level[5] = {256, 192, 128, 96, 64};
static void pic_scaled(int n, int step, int x, int y, int scale)
{
  int l = 4; s32 k; const Pic *p;
  while (l && (s32)level[l] * scale < 65536) l--;
  p = &pic[n + l * step]; k = (s32)level[l] * scale;   /* 65536: as stored; more: smaller */
  if (x >= 320 || y >= 240 || x + (s32)p->w * 65536 / k < -1 || y + (s32)p->h * 65536 / k < -1) return;
  k = (1 << 30) / k;   /* 16384 = 1 */
  put(art + p->off, p->w, p->h, x, y, k << 6, k << 2, 0);
}

static void present(void)
{
  if (ncel) { cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[sc.sc_curScreen], cel); }
  lad241[14] = (u32)ncel; if ((u32)ncel > lad241[15]) lad241[15] = (u32)ncel;
  ncel = 0;
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0);
  sc.sc_curScreen ^= 1;
  /* the still background into the buffer that has just left the screen; this waits for the field that shows the new one */
  ERR(1, CopyVRAMPages(vram_io, sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer, sc.sc_Bitmaps[2]->bm_Buffer, sc.sc_NumBitmapPages, ~0));
  lad241[4]++;
}

/* ---------------------------------------------------------------- sound (rt/rt_snd167.c's voices, SDX2 only) */
#define NV 3
static Item mix = -1, vins[NV], vatt[NV], vlg[NV], vrg[NV], mins = -1, matt = -1, mlg = -1, mrg = -1, smp[S_COUNT];
static u32 vend[NV], vend_last; static int snd_ok, played; static s32 mgain;
static u8 *tune; static BlockFile tune_f; static Item tune_rq = -1; static int tune_on, tune_open;
#define SET248_LEVELS
#include "set248.h"
#define GAIN (0x5000 * g_sound >> 8)
#define TUNE_FIRST 65536

static void sound_open(void)
{
  int i; char n[12];
  if (OpenAudioFolio() < 0) return;
  mix = LoadInstrument("mixer8x2.dsp", 0, 100); if (mix < 0) { ERR(2, mix); return; }
  for (i = 0; i < NV; i++) {
    vins[i] = LoadInstrument("dcsqxdvarmono.dsp", 0, 100); if (vins[i] < 0) { ERR(3, vins[i]); return; }
    vatt[i] = -1;
    strcpy(n, "Input0"); n[5] = (char)('0' + i); ERR(4, ConnectInstruments(vins[i], "Output", mix, n));
    strcpy(n, "LeftGain0"); n[8] = (char)('0' + i); vlg[i] = GrabKnob(mix, n);
    strcpy(n, "RightGain0"); n[9] = (char)('0' + i); vrg[i] = GrabKnob(mix, n);
    if (vlg[i] < 0 || vrg[i] < 0) { ERR(5, -1); return; }
    TweakKnob(vlg[i], 0); TweakKnob(vrg[i], 0);
  }
  mins = LoadInstrument("dcsqxdhalfmono.dsp", 0, 100); if (mins < 0) { ERR(6, mins); return; }
  ERR(7, ConnectInstruments(mins, "Output", mix, "Input6")); ERR(7, ConnectInstruments(mins, "Output", mix, "Input7"));
  mlg = GrabKnob(mix, "LeftGain6"); mrg = GrabKnob(mix, "RightGain7");
  if (mlg < 0 || mrg < 0) { ERR(8, -1); return; }
  TweakKnob(mlg, 0); TweakKnob(mrg, 0);
  if (StartInstrument(mix, NULL) < 0) { ERR(9, -1); return; }
  snd_ok = 1;
}
static Item sample(u8 *at, s32 bytes, s32 rate)
{
  (void)rate;
  return CreateSampleVA(AF_TAG_ADDRESS, at, AF_TAG_NUMBYTES, bytes, AF_TAG_CHANNELS, 1, AF_TAG_WIDTH, 2, AF_TAG_FRAMES, bytes,
                        AF_TAG_COMPRESSIONTYPE, ID_SDX2, AF_TAG_COMPRESSIONRATIO, 2, TAG_END);
}
static void play(int s)
{
  int i, b = 0; u32 now;
  if (!snd_ok || !snd[s].off) return;
  if (smp[s] <= 0) { smp[s] = sample(art + snd[s].off, (s32)snd[s].bytes, (s32)snd[s].rate); if (smp[s] < 0) { ERR(10, smp[s]); return; } }
  now = GetAudioTime();
  for (i = 0; i < NV; i++) if ((s32)(vend[i] - now) < (s32)(vend[b] - now)) b = i;   /* a free voice, or the one that ends first */
  StopInstrument(vins[b], NULL);
  if (vatt[b] >= 0) DetachSample(vatt[b]);
  vatt[b] = AttachSample(vins[b], smp[s], NULL); if (vatt[b] < 0) { ERR(11, vatt[b]); return; }
  TweakKnob(vlg[b], GAIN); TweakKnob(vrg[b], GAIN);
  ERR(12, StartInstrumentVA(vins[b], AF_TAG_RATE, snd[s].rate * 0x8000u / 44100u, AF_TAG_AMPLITUDE, 0x7fff, TAG_END));
  vend[b] = now + snd[s].bytes * 240u / snd[s].rate + 2;
  lad241[8]++; played = b;
}
static int read_at(BlockFile *f, Item rq, void *to, s32 n, s32 at) { return AsynchReadBlockFile(f, rq, to, n, at) >= 0 && WaitIO(rq) >= 0; }
/* the tune (its first 20 seconds) is one plain sample. Its first three seconds are read before it starts, the rest while it plays */
static void tune_load(void)
{
  Item s;
  if (!snd_ok || !(tune = (u8 *)AllocMem((MUSIC_BYTES + 2047) & ~2047, MEMTYPE_DRAM | MEMTYPE_AUDIO))) { ERR(13, snd_ok ? -1 : 0); return; }
  if (OpenBlockFile("LADDER/MUSLAD.BIN", &tune_f) < 0) { ERR(14, -1); return; }
  tune_open = 1; tune_rq = CreateBlockFileIOReq(tune_f.fDevice, 0);
  if (tune_rq < 0 || !read_at(&tune_f, tune_rq, tune, TUNE_FIRST, 0)) { ERR(15, -1); return; }
  s = sample(tune, MUSIC_BYTES, 22050); if (s < 0) { ERR(16, s); return; }
  matt = AttachSample(mins, s, NULL); if (matt < 0) { ERR(17, matt); return; }
  tune_on = 1;
}
static void tune_play(void)
{
  if (!tune_on) return;
  mgain = 0x2000L * 0x6000 / 0x3cff * g_music >> 8;   /* f_music 2, as the other tunes (rt_snd167.c m_vol_gain) */
  ERR(18, StartInstrument(mins, NULL)); TweakKnob(mlg, mgain); TweakKnob(mrg, mgain);
  lad241[9] = lad241[5];
  if (AsynchReadBlockFile(&tune_f, tune_rq, tune + TUNE_FIRST, ((MUSIC_BYTES + 2047) & ~2047) - TUNE_FIRST, TUNE_FIRST) >= 0) tune_on = 2;
}

/* ---------------------------------------------------------------- one tick */
static u32 due, pad, pad_was;
static s32 scale = 0x400, lx, ly, lvx, lvy;   /* 16.16 positions of the first tower's middle and top */
static int loading, order = 1, far_view = 1, title, coin = -1, coin_x, label;   /* coin: its frame */
static int spin_every, spin_n;
static s32 pan_y; static int extras, mover; static s32 mover_y;   /* extras: the base, the hills, the player's portrait in its red frame */
static const u8 entries[3] = {10, 12, 8};
static const u8 first_of[3] = {9, 20, 0};     /* each tower's first opponent in a map: NOVICE's list, WARRIOR's, MASTER's, one end mark after each */

#define STEP 81   /* SCY(96): one block */
static void draw_tower(int t, int cx, int top)
{
  int n = entries[t], i, step = (STEP << 8) / scale, x = cx - (((153 << 8) / scale) >> 1), y;
  const u8 *m = &ladder241_maps[map][first_of[t]];
  /* the bricks last to first: each lies over the top row of the one below; then the portraits */
  for (i = n - 1; i >= 0; i--) pic_scaled(P_BRICK256, 1, x, top + i * step, scale);
  for (i = 0; i < n; i++) { y = top + i * step; pic_scaled(P_MUG + m[n - 1 - i], 17, x + (86 << 8) / scale + 1, y + (18 << 8) / scale, scale); }
}
static void draw(void)
{
  int step = (STEP << 8) / scale, side = (331 << 8) / scale, cx = lx >> 16, top = (ly >> 16) + (pan_y >> 16), n = entries[order], base, x;
  if (extras) {
    base = top + (n - 1) * STEP + 82; x = cx - 76;
    pic_at(P_BASE, x, base);
  }
  if (far_view) {   /* ladder_irq: easy, medium and hard from the back to the front; beside a side tower only the hard one shows */
    if (order == 1) { draw_tower(2, cx + side, top + 4 * step); draw_tower(0, cx - side, top + 2 * step); }
    else if (order == 0) draw_tower(1, cx + side, top - 2 * step);
    else draw_tower(1, cx - side, top - 4 * step);
  }
  draw_tower(order, cx, top);
  if (extras) {
    put(red, 4, 1, x + 25 - 2, base - 64 - 2, 42 << 18, 54 << 16, 0);
    pic_at(P_MUG + p1, x + 25, base - 64);
    pic_at(P_HILLB, x + 90, base + 17); pic_at(P_HILLA, x - 93, base + 13);
  }
  if (mover) { int y = (mover_y >> 16); put(red, 4, 1, 108 - 2, y - 2, 42 << 18, 54 << 16, 0); pic_at(P_MUG + p1, 108, y); }
  if (loading) pic_at(P_LOADING, 114, 79);
  if (title) pic_at(P_TITLE, 160 - pic[P_TITLE].w / 2, 22);
  if (coin >= 0) {
    static const s8 off[9] = {0, 0, 0, 3, 9, 12, 8, 3, 1};
    pic_at(P_COIN1 + coin, coin_x + off[coin], 192);
    if (label) pic_at(label, coin_x + 17 - 18, 207);
  }
}
static void tick(void)
{
  u32 b = 0; int behind;
  lad241[5]++; due++;
  DoControlPad(set_pad, &b, ~0); pad_was = pad; pad = b;
  lx += lvx; ly += lvy;
  if (coin >= 0 && ++spin_n >= spin_every) { spin_n = 0; if (++coin == 9) coin = 0; }
  lad241[12] = (u32)scale; lad241[13] = (u32)ly;
  behind = (s32)(GrafBase->gf_VBLNumber - due);
  if (behind > 0 && behind < 5) { lad241[11]++; return; }   /* late: this tick is worked out, not drawn */
  if (!bad) draw();
  present();
  if (behind >= 5) due = GrafBase->gf_VBLNumber;
}
static void ticks(int n) { while (n--) tick(); }
#define ACTION (ControlA | ControlB | ControlC | ControlLeftShift | ControlRightShift | ControlX | ControlStart)

/* ---------------------------------------------------------------- mk_ladder */
static void choose(void)
{
  int at = 2, wait = 0, i, released = 0; static const s32 xv[3] = {104857, 0, -104857}, yv[3] = {-55705, 0, -111411};   /* SCX(0x20000); SCY(0x10000), SCY(0x20000) */
  static const u16 text[3] = {P_T_WARRIOR, P_T_MASTER, P_T_NOVICE};
  /* setup_distant_ladder */
  lad241[1] = 1;
  play(S_CHOOSE); title = 1; order = 1; scale = 0x400; lx = 159L << 16; ly = 41L << 16; coin = 0; spin_every = 5; coin_x = 227; label = text[2];
  /* ladder_switch_scan: five seconds or so; the middle of the pad moves, any button picks */
  for (i = 0x40 * 5; i > 0; i--) {
    tick();
    if (!(pad & ACTION)) released = 1;   /* (a button still down from the select screen picks nothing) */
    if (wait && --wait > 0) continue;
    if (released && (pad & ACTION)) break;
    if (pad & (ControlLeft | ControlRight | ControlUp | ControlDown)) {
      wait = 10;
      if (pad & ControlLeft) { if (at > 0) { at--; coin_x -= 84; label = text[at]; play(S_CURSOR); } }
      else if ((pad & ControlRight) && at < 2) { at++; coin_x += 84; label = text[at]; play(S_CURSOR); }
    }
  }
  /* spin_the_mk_badge */
  lad241[1] = 2; tower = at; lad241[2] = (u32)tower;
  play(S_PICKED); coin = 0; spin_n = 0; spin_every = 1; ticks(0x40); coin = -1; label = 0;
  play(S_WARRIOR + at); ticks(8);
  /* pan_to_pick_tower */
  lad241[1] = 3;
  if (at != 1) {
    lvx = xv[at];
    for (i = 0; i < 200; i++) {
      int x; tick(); x = (lx >> 16) + (at == 0 ? -82 : 82) - 19;
      if (x >= 138 && x <= 142) break;
    }
    lvx = 0; ly += (at == 0 ? 2 : 4) * (long)((STEP << 8) / 0x400) << 16; lx = 159L << 16; order = at;
  }
  /* zoom_in */
  lad241[1] = 4; ly &= ~0xffffL; ticks(0x10); lvy = yv[at]; play(S_ZOOM);
  for (i = 0x400; i != 0x100; i -= 0x10) { tick(); scale = i; }
  lvy = 0; scale = 0x100; ticks(2);
  /* pan_down: 2.55 a tick; sixteen ticks with a button down skip the rest */
  lad241[1] = 5; far_view = 0; extras = 1; i = 0x10;
  do {
    pan_y -= 167116; tick();
    if ((pad & ACTION) && --i == 0) break;
  } while ((ly >> 16) + (pan_y >> 16) + (entries[order] - 1) * STEP + 82 > 141);
}
static void between(void)
{
  /* setup_close_ladder: the last opponent's block level with the portrait, then up one */
  static const s16 top[3] = {-597 + 32, -759 + 32, -435 + 32};
  s32 to; lad241[1] = 6;
  order = tower; scale = 0x100; far_view = 0; lx = 159L << 16; ly = (s32)(top[order] + (position > 1 ? (position - 1) * STEP : 0)) << 16;
  mover = 1; mover_y = 182L << 16; ticks(0x12);
  if (position > 0) { to = 182 - STEP; while ((mover_y >> 16) > to) { mover_y -= 167116; tick(); } }
  ticks(0x20);
}

/* v243: the end. The original loads the fight behind the finished ladder, "NOW LOADING" on it (mkinit.c, f_load 4: at 114, 79,
   the PlayStation's place too), while the tune's ending plays. So does this: the picture goes on one screen of its own, high in
   video memory; everything else but the ending is given back; the launcher is told to load the fight; and this program waits
   until the fight has copied the picture (rt/rt_gpu.c rt243_take) and says to go. */
static u8 *last;
static Item hold_group = -1, hold_scr[1];
static void say(u32 what, u32 val)
{
  Item port = FindMsgPort("MK3V201"), rp, msg;
  if (port < 0) return;
  rp = CreateMsgPort(0, 0, 0); msg = rp >= 0 ? CreateSmallMsg(0, 0, rp) : -1;
  if (msg >= 0 && SendSmallMsg(port, msg, val, what) >= 0) WaitPort(rp, msg);
}
static void quiet(void)   /* the sound steps down to nothing before its voices go (rt_snd167.c rt204_quiet) */
{
  int i, k; Item v = CreateVBLIOReq();
  if (!snd_ok) return;
  for (i = 7; i >= 0; i--) {
    for (k = 0; k < NV; k++) { TweakKnob(vlg[k], GAIN * i / 8); TweakKnob(vrg[k], GAIN * i / 8); }
    WaitVBL(v, 1);
  }
  for (k = 0; k < NV; k++) StopInstrument(vins[k], NULL);
}
static void leave(void)
{
  Item me = CreateMsgPort("MK3LADR", 0, 0), vb = CreateVBLIOReq(), m; int i, k; u8 *fill = 0, *pic_buf; MemInfo f; Screen *scr;
  if (tune_open) { if (tune_on == 2) { if (!CheckIO(tune_rq)) AbortIO(tune_rq); WaitIO(tune_rq); } CloseBlockFile(&tune_f); }
  if (snd_ok && mins >= 0) StopInstrument(mins, NULL);
  if (snd_ok) for (k = 0; k < NV; k++) if (!last || vend[k] != vend_last) { TweakKnob(vlg[k], 0); TweakKnob(vrg[k], 0); StopInstrument(vins[k], NULL); if (vatt[k] >= 0) { DetachSample(vatt[k]); vatt[k] = -1; } }
  /* the lower part of free video memory is taken for a moment, so the screen lands above where the fight's three will go */
  AvailMem(&f, MEMTYPE_VRAM); i = (int)f.minfo_SysLargest - 153600 - 4 * 2048;
  if (i > 0) fill = (u8 *)AllocMem(i & ~2047, MEMTYPE_VRAM);
  hold_group = CreateScreenGroupVA(hold_scr, CSG_TAG_SPORTBITS, sc.sc_BitmapBank, CSG_TAG_SCREENCOUNT, 1, TAG_END);
  if (fill) FreeMem(fill, i & ~2047);
  if (hold_group < 0) { ERR(30, hold_group); }
  else {
    AddScreenGroup(hold_group, NULL); scr = (Screen *)LookupItem(hold_scr[0]); pic_buf = (u8 *)scr->scr_TempBitmap->bm_Buffer;
    EnableHAVG(hold_scr[0]); EnableVAVG(hold_scr[0]);
    ERR(31, CopyVRAMPages(vram_io, pic_buf, sc.sc_Bitmaps[sc.sc_curScreen ^ 1]->bm_Buffer, sc.sc_NumBitmapPages, ~0));
    DisplayScreen(hold_scr[0], 0); WaitVBL(vb, 2);
    DeleteBasicDisplay(&sc);
  }
  if (art) { FreeMem(art, art_size); art = 0; }
  if (tune) { FreeMem(tune, (MUSIC_BYTES + 2047) & ~2047); tune = 0; }
  ScavengeMem();
  KillEventUtility();   /* the pad goes to the program that asks last, while the one before is gone: with this one still there the fight got no buttons */
  lad241[1] = 9; AvailMem(&f, MEMTYPE_DRAM); lad241[10] = f.minfo_SysFree;
  say(0x4C414444, (u32)(tower | map << 8));
  if (hold_group >= 0 && me >= 0)
    for (i = 0; i < 60 * 40; i++) {   /* (a fight that never asks: forty seconds) */
      while ((m = GetMsg(me)) > 0) {
        Message *g = (Message *)LookupItem(m);
        if (g && g->msg_DataSize == 0x50494354) ReplySmallMsg(m, 0, (u32)pic_buf, 0);
        else { quiet(); ReplySmallMsg(m, 0, 0, 0); exit(0); }
      }
      WaitVBL(vb, 1);
    }
  quiet(); exit(0);
}

static void fail(int e) { bad = 1; ERR(e, -1); lad241[7] = (u32)e; if (tower < 0) tower = 2; leave(); }
static s32 num(const char *s) { s32 v = 0, n = 0; if (*s == '-') { n = 1; s++; } while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return n ? -v : v; }
int main(int argc, char **argv)
{
  BlockFile f; Item rq; s32 size, close; u32 *h; MemInfo d; int pick;
  set248_args(argc, argv);
  p1 = argc > 1 ? num(argv[1]) : 4; tower = argc > 2 ? num(argv[2]) : -1; map = argc > 3 ? num(argv[3]) : 0; position = argc > 4 ? num(argv[4]) : 0;
  if (p1 < 0 || p1 > 16) p1 = 4;
  if (tower > 2) tower = -1;
  if (map < 0 || map > 5) map = 0;
  pick = tower < 0;
  if (!pick && (position < 0 || position >= entries[tower])) position = 0;
  OpenGraphicsFolio(); InitControlPad(2);
  CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 3);   /* two that show, and the still background */
  sc.sc_curScreen = 0; vram_io = GetVRAMIOReq();
  SetVRAMPages(vram_io, sc.sc_Bitmaps[2]->bm_Buffer, 0, sc.sc_NumBitmapPages, ~0);
  due = GrafBase->gf_VBLNumber;
  sound_open();
  if (OpenBlockFile("LADDER/LADDER.BIN", &f) < 0) fail(20);
  size = (GetBlockFileSize(&f) + 2047) & ~2047;
  rq = CreateBlockFileIOReq(f.fDevice, 0);
  {   /* the table first: it says how much the short view needs */
    static u32 first[512];
    if (rq < 0 || !read_at(&f, rq, first, 2048, 0) || first[0] != 0x4C443431) fail(21);
    close = (s32)((first[3] + 2047) & ~2047u);
  }
  if (!pick) size = close;
  art_size = size; art = (u8 *)AllocMem(size, MEMTYPE_DRAM | MEMTYPE_AUDIO | MEMTYPE_CEL);
  if (!art || !read_at(&f, rq, art, close, 0)) fail(22);
  h = (u32 *)art; pic = (Pic *)(h + 4); snd = (Snd *)(pic + h[1]);
  put(art + pic[P_BACK].off, 320, 240, 0, 0, 1 << 20, 1 << 16, CCB_BGND);
  cel[0].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[2], cel); ncel = 0;
  if (pick) {
    CopyVRAMPages(vram_io, sc.sc_Bitmaps[0]->bm_Buffer, sc.sc_Bitmaps[2]->bm_Buffer, sc.sc_NumBitmapPages, ~0);
    present();   /* the sky and the ground while the rest is read */
    if (!read_at(&f, rq, art + close, size - close, close)) ERR(23, -1);
    map = (s32)(((GrafBase->gf_VBLNumber * 2654435761u) >> 16) * 6 >> 16);   /* (the launcher polls every six fields: the bare count would keep to a few) */   /* mk_ladder: one of six sets of towers, by chance */
    tune_load();
  }
  else { CopyVRAMPages(vram_io, sc.sc_Bitmaps[0]->bm_Buffer, sc.sc_Bitmaps[2]->bm_Buffer, sc.sc_NumBitmapPages, ~0); }
  DeleteItem(rq); CloseBlockFile(&f);
  AvailMem(&d, MEMTYPE_DRAM); lad241[10] = d.minfo_SysFree + d.minfo_TaskFree; lad241[3] = (u32)map; lad241[2] = (u32)tower;
  due = GrafBase->gf_VBLNumber;
  if (pick) { tune_play(); choose(); } else between();
  /* the ending plays from a copy of its own: the rest is given back before it is over */
  lad241[1] = 8;
  if (snd_ok && (last = (u8 *)AllocMem(snd[S_END].bytes, MEMTYPE_DRAM | MEMTYPE_AUDIO)) != 0) { memcpy(last, art + snd[S_END].off, snd[S_END].bytes); smp[S_END] = sample(last, (s32)snd[S_END].bytes, (s32)snd[S_END].rate); }
  play(S_END); vend_last = vend[played];
  loading = 1;
  /* cd_preload_fade: the tune goes under its own ending, a quarter of a second */
  ticks(2);
  if (tune_on) { s32 g = mgain; int i; for (i = 14; i >= 0; i--) { mgain = g * i / 15; TweakKnob(mlg, mgain); TweakKnob(mrg, mgain); tick(); } }
  leave();
  return 0;
}
