/* MK3 3DO port, v252: MK3VS, the VS screen of a match for two (src/mkvs.c vs_or_ladder), run by the launcher between the select
   screen and the fight:
     MK3VS <player 1's fighter> <player 2's> <number of the battle>
     MK3VS 99     only "NOW LOADING" on black (mkinit.c, f_load 3), before the fight that a "winner of this round battles" kode adds
   The two big fighters slide in, V and S burn in, and for five seconds each player turns his three symbols of the kombat kode
   (combination_proc): punch, kick or block, low kick or run; with up held they turn back. It sends the launcher the number of the
   kode in src/mkr1.c's table (0: none), and stays, "NOW LOADING" on it, until the fight program takes over (as the ladder does).

   The steps, numbers and places are mkvs.c's, one tick a field. Drawing, sound and leave(): launch/ladder241.c's.
   Files (tools/make_vs252.py): VS/VS.BIN, VS/P<fighter>.BIN. */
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
#include "versus252_ids.h"

/* for test runs: magic, step, player 1, player 2, frames drawn, ticks, errors, last error, sounds played, the six symbols (four bits
   each), free DRAM, ticks not drawn, the kode's number, 0, cels in the last frame, most cels */
volatile u32 vs252[16] = {0x56533532};
#define ERR(c, e) do { if ((s32)(e) < 0) { vs252[6]++; vs252[7] = (u32)(e); } } while (0)

typedef struct { u32 off; u16 w, h; s16 x, y; } Pic;
typedef struct { u32 off, bytes, rate; } Snd;
static u8 *art, *big[2]; static s32 art_size, big_size[2]; static Pic *pic, *bigp[2]; static Snd *snd;
static s32 who[2], battle; static int bad;

/* ---------------------------------------------------------------- picture */
static ScreenContext sc;
static Item vram_io = -1;
#define NCEL 96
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
static void pic_at(int n, int x, int y)
{
  const Pic *p = &pic[n]; x += p->x; y += p->y;
  if (x >= 320 || y >= 240 || x + p->w <= 0 || y + p->h <= 0) return;
  put(art + p->off, p->w, p->h, x, y, 1 << 20, 1 << 16, 0);
}
/* a picture the other way round, its corner on the same spot */
static void pic_flip(int n, int x, int y) { const Pic *p = &pic[n]; put(art + p->off, p->w, p->h, x + p->w - 1, y + p->y, -(1 << 20), 1 << 16, 0); }

static void present(void)
{
  if (ncel) { cel[ncel - 1].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[sc.sc_curScreen], cel); }
  vs252[14] = (u32)ncel; if ((u32)ncel > vs252[15]) vs252[15] = (u32)ncel;
  ncel = 0;
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0);
  sc.sc_curScreen ^= 1;
  /* the still background into the buffer that has just left the screen; this waits for the field that shows the new one */
  ERR(1, CopyVRAMPages(vram_io, sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer, sc.sc_Bitmaps[2]->bm_Buffer, sc.sc_NumBitmapPages, ~0));
  vs252[4]++;
}

/* ---------------------------------------------------------------- sound (rt/rt_snd167.c's voices, SDX2 only) */
#define NV 3
static Item mix = -1, vins[NV], vatt[NV], vlg[NV], vrg[NV], smp[S_COUNT];
static u32 vend[NV], vend_last; static int snd_ok, played;
#define SET248_LEVELS
#include "set248.h"
#define GAIN (0x5000 * g_sound >> 8)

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
  vs252[8]++; played = b;
}
static int read_at(BlockFile *f, Item rq, void *to, s32 n, s32 at) { return AsynchReadBlockFile(f, rq, to, n, at) >= 0 && WaitIO(rq) >= 0; }
/* ---------------------------------------------------------------- one tick */
static u32 due, pad[2], pad_was[2];
static s32 px[2]; static int py[2], moving, burn = -1, light, box, loading, sym[6], dig[3], ndig, digx;
static void draw(void)
{
  int k, x = 159 - 59, y = 210, l = light / 4 % 20;   /* framew(4) */
  pic_at(P_LIGHT1 + l, -2, 4); pic_flip(P_LIGHT1 + l, 253, 4);
  pic_at(P_BATTLE, 159 - 70, 14);
  for (k = 0, l = digx; k < ndig; k++) { pic_at(P_D0 + dig[k], l, 34); l += pic[P_D0 + dig[k]].w; }
  /* insert_object: the lower one in front; as high: player 1 */
  for (l = 0; l < 2; l++) {
    const Pic *p; k = (py[0] >= py[1]) ^ l; p = bigp[k];
    if (!big[k]) continue;
    if (k && who[0] == who[1]) p++;
    if (!k) { x = (px[0] >> 16) + p->x; if (x + p->w > 0) put(big[k] + p->off, p->w, p->h, x, py[k] + p->y, 1 << 20, 1 << 16, 0); }
    else { x = (px[1] >> 16) - p->x; if (x - p->w < 320) put(big[k] + p->off, p->w, p->h, x - 1, py[k] + p->y, -(1 << 20), 1 << 16, 0); }
  }
  if (burn >= 0) { k = burn / 2; pic_at(P_V1 + (k > 12 ? 12 : k), 136, 72); pic_at(P_S1 + (k > 14 ? 14 : k), 168, 72); }   /* framew(2) */
  if (box) { x = 159 - 59; pic_at(P_BOX, x, y); for (k = 0; k < 6; k++) pic_at(P_ICON + sym[k], x + 3 + 19 * k, y + 2); }
  if (loading) pic_at(P_LOADING, 114, 50);
}
/* check_button: what the buttons mean goes by each player's own layout. The source's three are high punch, high kick and low kick;
   the arcade's low punch, block and low kick turn the same symbols */
static void kode(int pl)
{
  static const u32 mask[7] = {ControlA, ControlB, ControlC, ControlLeftShift, ControlRightShift, ControlX, ControlStart};
  static const s8 turns[8] = {0, 0, 1, 2, 1, 2, -1, -1};
  u32 hit = pad[pl] & ~pad_was[pl]; int k, i, done = 0;
  for (k = 0; k < 7; k++) if (hit & mask[k]) {
    i = turns[S248_AT(set_now.btn[pl], k)]; if (i < 0 || done >> i & 1) continue;
    done |= 1 << i; i += 3 * pl; sym[i] = (sym[i] + (pad[pl] & ControlUp ? 9 : 1)) % 10;
  }
}
static void tick(void)
{
  u32 b; int behind, k;
  vs252[5]++; due++; light++; if (burn >= 0) burn++;
  for (k = 0; k < 2; k++) { b = 0; DoControlPad(k + 1, &b, ~0); pad_was[k] = pad[k]; pad[k] = b; }
  if (moving) { px[0] += 314572; px[1] -= 314572; }   /* SSPEED */
  if (box) { kode(0); kode(1); for (k = 0, b = 0; k < 6; k++) b = b << 4 | (u32)sym[k]; vs252[9] = b; }
  behind = (s32)(GrafBase->gf_VBLNumber - due);
  if (behind > 0 && behind < 5) { vs252[11]++; return; }   /* late: this tick is worked out, not drawn */
  if (!bad) draw();
  present();
  if (behind >= 5) due = GrafBase->gf_VBLNumber;
}
static void ticks(int n) { while (n--) tick(); }

/* mkmain.c brief_case_codes, in the order of mkr1.c's round_1_jumps */
static const u32 kodes[29] = {0x100100, 0x020020, 0x033000, 0x000033, 0x688422, 0x460460, 0x987666, 0x707000, 0x000707, 0x642468, 0x969141, 0x033564, 0x769342, 0x282282,
  0x987123, 0x688433, 0x466466, 0x985125, 0x123926, 0x205205, 0x722722, 0x321789, 0x555556, 0x390000, 0x000390, 0x390390, 0x975310, 0x024689, 0x040404};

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
  for (k = 0; k < 2; k++) if (big[k] && (!k || big[1] != big[0])) FreeMem(big[k], big_size[k]);
  ScavengeMem();
  KillEventUtility();   /* the pad goes to the program that asks last, while the one before is gone: with this one still there the fight got no buttons */
  vs252[1] = 9; AvailMem(&f, MEMTYPE_DRAM); vs252[10] = f.minfo_SysFree;
  say(0x56455253, vs252[12]);   /* 'VERS' */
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

static void fail(int e) { bad = 1; ERR(e, -1); vs252[7] = (u32)e; leave(); }
static s32 num(const char *s) { s32 v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
static u8 *load(const char *name, s32 *size)
{
  BlockFile f; Item rq; u8 *to = 0;
  if (OpenBlockFile((char *)name, &f) < 0) return 0;
  *size = (GetBlockFileSize(&f) + 2047) & ~2047; rq = CreateBlockFileIOReq(f.fDevice, 0);
  if (rq >= 0 && (to = (u8 *)AllocMem(*size, MEMTYPE_DRAM | MEMTYPE_AUDIO | MEMTYPE_CEL)) != 0 && (AsynchReadBlockFile(&f, rq, to, *size, 0) < 0 || WaitIO(rq) < 0 || *(u32 *)to != 0x56533532)) { FreeMem(to, *size); to = 0; }
  if (rq >= 0) DeleteItem(rq);
  CloseBlockFile(&f); return to;
}
int main(int argc, char **argv)
{
  static char name[16]; MemInfo d; int k, n, w;
  set248_args(argc, argv);
  who[0] = argc > 1 ? num(argv[1]) : 4; who[1] = argc > 2 ? num(argv[2]) : 9; battle = argc > 3 ? num(argv[3]) : 1;
  for (k = 0; k < 2; k++) { if (who[k] < 0 || who[k] > 14) who[k] = 4; vs252[2 + k] = (u32)who[k]; }
  OpenGraphicsFolio(); InitControlPad(2);
  CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 3);   /* two that show, and the still background */
  sc.sc_curScreen = 0; vram_io = GetVRAMIOReq();
  for (k = 0; k < 3; k++) SetVRAMPages(vram_io, sc.sc_Bitmaps[k]->bm_Buffer, 0, sc.sc_NumBitmapPages, ~0);
  DisplayScreen(sc.sc_Screens[0], 0);
  if (argc > 1 && num(argv[1]) == 99) {
    if ((art = load("VS/LOAD.BIN", &art_size)) != 0) { pic = (Pic *)(art + 16); pic_at(0, 83, 108); present(); }
    vs252[1] = 8; leave();
  }
  sound_open();
  if (!(art = load("VS/VS.BIN", &art_size))) fail(20);
  pic = (Pic *)(art + 16); snd = (Snd *)(pic + ((u32 *)art)[1]);
  for (k = 0; k < 2; k++) {
    if (k && who[1] == who[0]) { big[1] = big[0]; bigp[1] = bigp[0]; break; }
    strcpy(name, "VS/P00.BIN"); name[4] = (char)('0' + who[k] / 10); name[5] = (char)('0' + who[k] % 10);
    if ((big[k] = load(name, &big_size[k])) != 0) bigp[k] = (Pic *)(big[k] + 16); else ERR(21, -1);
  }
  put(art + pic[P_BACK].off, 320, 240, 0, 0, 1 << 20, 1 << 16, CCB_BGND);
  cel[0].ccb_Flags |= CCB_LAST; DrawCels(sc.sc_BitmapItems[2], cel); ncel = 0;
  CopyVRAMPages(vram_io, sc.sc_Bitmaps[1]->bm_Buffer, sc.sc_Bitmaps[2]->bm_Buffer, sc.sc_NumBitmapPages, ~0);
  sc.sc_curScreen = 1;
  AvailMem(&d, MEMTYPE_DRAM); vs252[10] = d.minfo_SysFree + d.minfo_TaskFree;
  /* mk_battle: the number of the battle, centred */
  if (battle > 999) battle = 999;
  if (battle > 99) dig[ndig++] = battle / 100;
  if (battle > 9) dig[ndig++] = battle / 10 % 10;
  dig[ndig++] = battle % 10;
  for (k = w = 0; k < ndig; k++) w += pic[P_D0 + dig[k]].w;
  digx = 159 - (w >> 1);
  /* slide_in_huge_players: 27 ticks at 4.8 from 140 away */
  px[0] = (vs_at[who[0]][0] * 80 / 100 - 140) << 16; py[0] = vs_at[who[0]][1] * 85 / 100;
  px[1] = (vs_at[who[1]][2] * 80 / 100 + 140) << 16; py[1] = vs_at[who[1]][3] * 85 / 100;
  due = GrafBase->gf_VBLNumber; vs252[1] = 1; burn = 0; box = 1; pad[0] = pad[1] = ~0u;
  tick(); play(S_ZOOM); moving = 1; ticks(27); moving = 0;
  quiet(); if (snd_ok) for (k = 0; k < NV; k++) vend[k] = GetAudioTime();
  due = GrafBase->gf_VBLNumber;
  vs252[1] = 2; play(S_TUNE); ticks(0x12C);
  for (n = 0; n < 29; n++) if (kodes[n] == vs252[9]) vs252[12] = (u32)(n + 1);
  vs252[1] = 8; loading = 1; ticks(3);
  leave();
  return 0;
}
