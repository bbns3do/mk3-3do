/* MK3 3DO port, v201: the launcher (the disc's LaunchMe).

   The select screen and the fight are separate programs, so neither carries the
   other's code or leaves gaps in the other's memory:
     MK3SEL    the character select screen; it sends player 1's and player 2's
               picks here as a small message, waits for the reply and exits
     MK3FIGHT  the arena's fight program, started as "MK3FIGHT <p1> <p2>"; it
               exits when the match is over
   The launcher runs them in turn, for ever. A program the kernel can't start
   (a missing file) ends the launcher. */
#include "types.h"
#include "hardware.h"
#include "kernel.h"
#include "nodes.h"
#include "msgport.h"
#include "task.h"
#include "filefunctions.h"
#include "mem.h"
#include "blockfile.h"
#include "parse3do.h"
#include "graphics.h"   /* v206: WaitVBL for the launcher's polling */

/* v201: what this program leaves free in its own pages, for test runs to read */
volatile u32 l201_info[10] = {0x4C323031};   /* ... [7] hosted file size, [8] bytes read, [9] address */


#ifndef L228_P1   /* test builds: straight to one fight (-DL201_DIRECT -DL228_P1=.. -DL228_P2=.. -DL228_ARENA=..) */
#define L228_P1 4
#define L228_P2 9
#define L228_ARENA -1
#endif
static s32 l201_p1 = L228_P1, l201_p2 = L228_P2;   /* FT_SUBZERO, FT_LAO: used only if the select program sends nothing */
static s32 l201_arena = L228_ARENA;             /* v202: the arena picked (curback), -1: none */
/* v241: the one-player game. The ladder program picks the tower; the fights report how they ended.
   Lost: the select screen again, then the same step. Motaro and Shao Kahn are not in the port yet: a tower ends below them */
static s32 l241_on, l241_tower = -1, l241_map, l241_pos, l241_diff, l241_arena;
static s32 l247_title = 1;                 /* v247: the title page is due: 1 the disc has just started, 2 after GAME OVER or the ending, 3 (v248) the start menu: a fight was left from its pause menu (mkamode.c amode, gover_amode_entry) */
static u32 l241_result, l250_last;        /* v250: the last match for two: winner | wins in a row << 8 | the next arena << 16 */
static s32 l251_who = 1, l251_sel = 1;    /* v251: who plays: 1 player 1, 2 player 2 (alone, with his own controller), 3 both; the select screen is due.
                                             A ladder belongs to the game, as in the original: it waits while two play, and whoever is left goes on with it */
static u32 l243_polls;   /* ten a second while a program runs: how long the player took to choose (an emulator's random number can be the same each time) */
static s32 l252_battle, l252_kode, l252_boss, l252_two[2];   /* v252: the VS screen: the number of the battle, the kombat kode put in;
                                             the fighter that the winner of the round meets, and meanwhile the match's own two */
static u32 l252_result;
static s32 l243_kred;   /* v243: the kredits: five a game (GAME_CREDITS), one for each start and each continue (start_a_game, after the select screen) */
static const unsigned char l241_first[3] = {9, 20, 0}, l241_diff0[3] = {0, 3, 0};   /* mkladder.c init_map_start, mhe_match_1_diffs */
static u32 l217_cfg;                    /* v217: the button layout the last program reported; 0: none yet */
#include "string.h"
#include "set248.h"
static Set248 l248_set;                 /* v248: the settings; every program gets their address ("S<n>") and sends them back changed */
/* The winning streaks (src/mkmain.c p1_wiar, p2_wiar): matches won one after the other with each controller, against the computer or a
   player. Who loses with as many as the table's last line enters his initials: the title program asks (MK3TIT 4, or before its own pages) */
#define HI270_TYPES
#include "streak270.h"
static Hi270 l270_hi; static s32 l270_wiar[2], l270_ask[2];
static void l270_won(int c) { if (l270_wiar[c] < 255) l270_wiar[c]++; }
static void l270_over(int c) { if (l270_wiar[c] >= (s32)l270_hi.e[9].w) l270_ask[c] = l270_wiar[c]; l270_wiar[c] = 0; }
#include "roster225.h"   /* v228: group228 */
#include "ladder241_maps.h"   /* v241: who waits on each step of the ladder */
#include "arena202.h"   /* v202: each arena's fight program and files in a folder of their own */

#ifdef L201_DIAG
/* v205 hardware diagnostic: the launcher shows on screen what it does and what came back, so a
   console that stops can be read off the TV. Its screen is deleted before each program starts
   (the programs need the VRAM). */
#include "graphics.h"
#include "displayutils.h"
#include "controlpad.h"
#include "event.h"
#include "stdio.h"
static ScreenContext l205_sc;
static int l205_up, l205_n, l205_picked, l205_nosnd, l205_pad;
static Item l205_vbl = -1;
static Err l205_err;
static char l205_txt[16][48];
static void l205_line(const char *fmt, s32 a, s32 b, s32 c)
{
  if (l205_n == 16) { int i; for (i = 1; i < 16; i++) { char *d = l205_txt[i - 1], *s0 = l205_txt[i]; while ((*d++ = *s0++) != 0) ; } l205_n = 15; }
  sprintf(l205_txt[l205_n++], fmt, a, b, c);
}
static void l205_mem(void)
{
  MemInfo d, v; AvailMem(&d, MEMTYPE_DRAM); AvailMem(&v, MEMTYPE_VRAM);
  l205_line("DRAM %d + %d sys, big %d", d.minfo_TaskFree, d.minfo_SysFree, d.minfo_TaskLargest);
  l205_line("VRAM free %d + %d sys", v.minfo_TaskFree, v.minfo_SysFree, 0);
}
static void l205_show(int red)
{
  GrafCon gc; Rect r; int i;
  if (!l205_up) { if (CreateBasicDisplay(&l205_sc, DI_TYPE_DEFAULT, 1) < 0) return; l205_up = 1; }
  if (l205_vbl < 0) l205_vbl = GetVBLIOReq();
  SetFGPen(&gc, red ? MakeRGB15(16, 0, 0) : MakeRGB15(0, 0, 10));
  r.rect_XLeft = 0; r.rect_XRight = 319; r.rect_YTop = 0; r.rect_YBottom = 239;
  FillRect(l205_sc.sc_BitmapItems[0], &gc, &r);
  for (i = 0; i < l205_n; i++) {
    SetFGPen(&gc, MakeRGB15(31, 31, 31)); MoveTo(&gc, 8, 16 + 12 * i);
    DrawText8(&gc, l205_sc.sc_BitmapItems[0], (u8 *)l205_txt[i]);
  }
  DisplayScreen(l205_sc.sc_Screens[0], 0);
}
static void l205_wait(int fields) { if (l205_vbl >= 0) WaitVBL(l205_vbl, fields); }
/* the same files the select program stops on, read here by the launcher: if these load, the
   disc and the drive are fine and the trouble is in the programs */
static void l205_readtest(void)
{
  static const char *f[4] = { "SOUND/SNDSEL.BIN", "ATTRACT/ARTPSEL.BIN", "SELECT/PSELSZ.C00", "BRIDGE/SOUND/SNDBRIG.BIN" };
  int i;
  for (i = 0; i < 4; i++) {
    s32 n = 0; u32 t0; void *b;
    l205_line("launcher reads %s", (s32)f[i], 0, 0); l205_show(0);
    t0 = GrafBase->gf_VBLNumber;
    b = LoadFile(f[i], &n, MEMTYPE_ANY);
    l205_line("  %d bytes in %d fields", b ? n : -1, (s32)(GrafBase->gf_VBLNumber - t0), 0); l205_show(!b);
    if (b) UnloadFile(b);
  }
  l205_line("press C to go on", 0, 0, 0); l205_show(0);
  { u32 bt = 0; int i; for (i = 0; i < 60 * 60; i++) { l205_wait(1); DoControlPad(1, &bt, ~0); if (bt & ControlC) break; } }
}
static void l205_close(void) { if (l205_up) { DeleteBasicDisplay(&l205_sc); l205_up = 0; } ScavengeMem(); }
#endif

#ifdef L201_POISON
/* v205 test: a real 3DO's memory holds whatever was there; the emulator's is zero. Fill every
   free page of DRAM and VRAM with 0xA5 and give it back, so the programs started next get
   memory like a console's (anything that reads memory it never wrote shows up) */
#include "string.h"
static void l205_poison(void)
{
  static void *blk[400]; static s32 len[400];
  int n = 0, i, t;
  for (t = 0; t < 2; t++) {
    u32 type = t ? MEMTYPE_VRAM : MEMTYPE_DRAM;
    s32 sz = 32768;
    while (n < 400 && sz >= 256) {
      void *b = AllocMem(sz, type);
      if (!b) { sz >>= 1; continue; }
      memset(b, 0xA5, sz); blk[n] = b; len[n] = sz; n++;
    }
  }
  l201_info[9] = (u32)n;
  for (i = 0; i < n; i++) FreeMem(blk[i], len[i]);
  ScavengeMem();
}
#endif

/* append t to s; returns the end (s is left terminated) */
static char *l201_cat(char *s, const char *t)
{
  while (*t) *s++ = *t++;
  *s = 0;
  return s;
}

static char *l201_num(char *s, s32 v)
{
  char t[12]; int n = 0;
  if (v < 0) { *s++ = '-'; v = -v; }
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (n) *s++ = t[--n];
  return s;
}

/* v201: MK3FIGHT.HST, the last samples of the fight's sound bank, kept in this program's
   memory page (it would otherwise sit there unused); the fight is told where on its command line */
static void *l201_host;
static s32 l201_host_len, l201_room;
static void l201_load_host(const char *name)
{
  s32 n, got = 0;
  if (l201_host) { FreeMem(l201_host, l201_room); l201_host = 0; l201_host_len = 0; }
  n = GetFileSize((char *)name);
  l201_info[7] = (u32)n;
  if (n <= 0) return;
  l201_room = (n + 2047) & ~2047;   /* the file is read in whole 2 KB blocks */
  l201_host = AllocMem(l201_room, MEMTYPE_DRAM);
  l201_info[9] = (u32)l201_host;
  if (!l201_host) return;
  if (!LoadFileHere((char *)name, &got, l201_host, l201_room) || got != n) { l201_info[8] = (u32)got; FreeMem(l201_host, l201_room); l201_host = 0; return; }
  l201_info[8] = (u32)got;
  l201_host_len = n;
}

static char *l248_arg(char *p) { *p++ = ' '; *p++ = 'S'; return l201_num(p, (s32)&l248_set); }
/* for the title program: the table, and who enters his initials: the controller * 1000 + his wins */
static char *l270_arg(char *p)
{
  int c;
  p = l201_cat(p, " H"); p = l201_num(p, (s32)&l270_hi);
  for (c = 0; c < 2; c++) if (l270_ask[c]) { p = l201_cat(p, " I"); p = l201_num(p, (c + 1) * 1000 + l270_ask[c]); l270_ask[c] = 0; }
  return p;
}

/* v206: a few fields' wait, and "has the program's memory come back" */
static Item l201_vbl = -1;
static void l201_wait(int fields) { if (l201_vbl < 0) l201_vbl = GetVBLIOReq(); if (l201_vbl >= 0) WaitVBL(l201_vbl, fields); }
static u32 l201_sysfree, l201_free0;
static int l201_gone(void)
{
  MemInfo d; AvailMem(&d, MEMTYPE_DRAM); l201_sysfree = d.minfo_SysFree;
  return d.minfo_SysFree >= l201_free0 + 256 * 1024;   /* at least 256 KB more free than just after loading it: its memory came back */
}
/* start one program and wait for it to die; messages to our port are picks */
static int l201_run(char *cmd, Item port, u32 portsig)
{
  Item t, m;
  u32 s;
#ifdef L201_DIAG
  l205_line("starting %s", (s32)cmd, 0, 0); l205_mem(); l205_show(0); l205_wait(60); l205_close();
  if (l205_pad) { KillControlPad(); l205_pad = 0; }   /* diag 12: leave the controller to the program */
  l205_picked = 0;
#endif
  ClearCurrentSignals(SIGF_DEADTASK);
  t = LoadProgram(cmd);
  { int k; for (k = 0; t < 0 && k < 10; k++) { ScavengeMem(); l201_wait(30); t = LoadProgram(cmd); } }   /* v206: memory of the last program may still be on its way back */
#ifdef L201_DIAG
  l205_err = t;
  if (t < 0) {
    l205_line("LoadProgram FAILED: error %x", t, 0, 0); l205_mem(); l205_show(1);
    for (;;) l205_wait(60);
  }
#endif
  if (t < 0) return 0;
  ScavengeMem();   /* loading may have borrowed a page here; give it back now the program is in */
  /* v206: poll every few fields instead of waiting for the death signal. On a real 3DO a
     program that has ended keeps its task item, so CheckItem() never fails and the old wait
     hung on a black screen. A program counts as ended when its item is gone (emulators) or when
     its memory is back in the free pool (the console). The death signal is not used: on the
     console it can come late and would end the next program. */
  {
  int gone = 0, bye = 0;
#ifdef L201_DIAG
  u32 t0 = GrafBase->gf_VBLNumber; volatile u32 *bb = 0;
#endif
  { MemInfo d; AvailMem(&d, MEMTYPE_DRAM); l201_free0 = d.minfo_SysFree; }
  for (;;) {
    l201_wait(6); l243_polls++;
    while ((m = GetMsg(port)) > 0) {
      Message *msg = (Message *)LookupItem(m);
      if (msg && msg->msg_DataSize == 0x42594521) { bye = 1; ReplySmallMsg(m, 0, 0, 0); continue; }   /* v206: "about to exit" */
      if (msg && msg->msg_DataSize == 0x50414432) { l217_cfg = (u32)msg->msg_DataPtr; ReplySmallMsg(m, 0, 0, 0); continue; }   /* v217: the button layout */
      if (msg && msg->msg_DataSize == SET248_MSG) {   /* v248: the settings, from the options or the pause menu */
        const Set248 *v = (const Set248 *)msg->msg_DataPtr;
        if (v->magic == SET248_MAGIC) l248_set = *v;
        ReplySmallMsg(m, 0, 0, 0); continue;
      }
      if (msg && msg->msg_DataSize == HI270_MSG) {
        const Hi270 *v = (const Hi270 *)msg->msg_DataPtr;
        if (v->magic == HI270_MAGIC) l270_hi = *v;
        ReplySmallMsg(m, 0, 0, 0); continue;
      }
#ifdef L201_DIAG
      if (msg && msg->msg_DataSize == 0x42424F58) { bb = (volatile u32 *)msg->msg_DataPtr; ReplySmallMsg(m, 0, 0, 0); continue; }   /* diag 9: black box */
      l205_picked = 1;
#endif
      if (msg && msg->msg_DataSize == 0x4C414444) { u32 v = (u32)msg->msg_DataPtr; l241_tower = (s32)(v & 3); l241_map = (s32)((v >> 8) & 7); ReplySmallMsg(m, 0, 0, 0); return 1; }   /* v241: the ladder; v243: it stays on screen while the fight loads, and the fight ends it */
      if (msg && msg->msg_DataSize == 0x56455253) { l252_kode = (s32)msg->msg_DataPtr; ReplySmallMsg(m, 0, 0, 0); return 1; }   /* v252: the VS screen, as the ladder */
      if (msg && msg->msg_DataSize == 0x52534C54) { l241_result = (u32)msg->msg_DataPtr; ReplySmallMsg(m, 0, 0, 0); continue; }   /* v241: how the fight ended */
      if (msg) { u32 v = (u32)msg->msg_DataPtr; l201_p1 = (s32)(v & 255); l201_p2 = (s32)((v >> 8) & 255); l251_who = (s32)(v >> 16 & 3); l201_arena = (s32)msg->msg_DataSize; }
      ReplySmallMsg(m, 0, 0, 0);
    }
    gone = l201_gone() ? gone + 1 : 0;   /* twice running, so a moment's reading can't end a program */
    if (bye) bye++;
    if (!CheckItem(t, KERNELNODE, TASKNODE) || gone >= 2 || bye > 50) {   /* after its goodbye, give it 5 seconds at most */
#ifdef L201_DIAG
      u32 ev[24]; int nev = 0;
#endif
      l201_wait(6);
      ClearCurrentSignals(SIGF_DEADTASK);
#ifdef L201_DIAG
      if (bb && bb[3]) {   /* v214: the program's last events (bb214), copied before anything else runs */
        volatile u32 *m = (volatile u32 *)bb[3]; u32 c = m[1]; int i;
        if (m[0] == 0x42423134) { nev = c < 24 ? (int)c : 24; for (i = 0; i < nev; i++) ev[i] = m[2 + ((c - nev + i) & 31)]; }
      }
      if (bb) {   /* copy the program's last debug lines out of its (now free) memory first */
        int n = *(volatile int *)bb[1], i, k = n < (nev ? 3 : 8) ? n : (nev ? 3 : 8); char tmp[8][48];
        for (i = 0; i < k; i++) { int j; volatile char *s0 = (volatile char *)bb[2] + 48 * ((n - k + i) & 7); for (j = 0; j < 38; j++) tmp[i][j] = s0[j]; tmp[i][38] = 0; }
        l205_n = 0;
        l205_line("its last lines:", 0, 0, 0);
        for (i = 0; i < k; i++) l205_line(" %s", (s32)tmp[i], 0, 0);
      }
      l205_line("program ENDED after %d fields", (s32)(GrafBase->gf_VBLNumber - t0), 0, 0);
      l205_line(" item %s; goodbye %s", (s32)(CheckItem(t, KERNELNODE, TASKNODE) ? "still there" : "gone"), (s32)(bye ? "received" : "NONE"), 0);
      if (nev && !bye) {   /* a program that died without its goodbye: oldest first, three a line */
        int i;
        for (i = 0; i + 2 < nev; i += 3) l205_line("%08x %08x %08x", (s32)ev[i], (s32)ev[i + 1], (s32)ev[i + 2]);
        l205_show(1); l205_wait(60 * 60 * 10); l205_close(); return 1;   /* stays up ten minutes: time for a photo */
      }
      l205_line(" sys free %d (%d after loading)", (s32)l201_sysfree, (s32)l201_free0, 0);
      if (cmd[0] == 'C') { l205_close(); return 1; }   /* the benchmark: nothing to report */
      { int sel = cmd[0] == 'M' && cmd[3] == 'S', bad = sel && !l205_picked;
      l205_line("picks %s", (s32)(l205_picked ? "received" : sel ? "NONE: it crashed" : "none (fight over)"), 0, 0);
      l205_mem(); l205_show(bad || !sel); l205_wait(bad ? 60 * 60 * 10 : sel ? 60 : 600); l205_close(); }
#endif
      (void)s; (void)portsig; return 1;
    }
  } }
}

/* v251: who plays, and with two who won their last match */
static char *l251_arg(char *p)
{
  p = l201_cat(p, " A"); *p++ = (char)('0' + l251_who);
  if (l251_who == 3) {
    s32 w = (s32)(l250_last & 255); if (!w) w = l270_wiar[0] ? 1 : l270_wiar[1] ? 2 : 0;
    p = l201_cat(p, " W"); p = l201_num(p, w ? w | l270_wiar[w - 1] << 8 : 0);
  }
  return p;
}

/* v217: the button layout the last program reported ("K<n>" for the next one; rt/rt_gpu.c rt217_cfg) */
static char *l217_arg(char *p) { if (l217_cfg) { p = l201_cat(p, " K"); p = l201_num(p, (s32)(l217_cfg & 0x7fffffff)); } return l248_arg(l251_arg(p)); }   /* bit 31 left off: digits only */

/* v228: the arena's fight program that has both fighters: one per two groups of fighters, in the order of
   tools/groups228.py programs(); in Noob's Dorfen one per group */
static s32 l228_prog(s32 p1, s32 p2)
{
  s32 a = p1 >= 0 && p1 < 15 ? group228[p1] : 0, b = p2 >= 0 && p2 < 15 ? group228[p2] : -1, t;
  if (b < 0) return a;
  if (a == b) b = a < GROUPS228 - 1 ? a + 1 : a - 1;
  if (a > b) { t = a; a = b; b = t; }
  return a * (2 * GROUPS228 - a - 1) / 2 + b - a - 1;
}

/* mkmain.c match_init: randu(9) for the arena. v243: this program does not open the graphics folio, so the field counter used before read as 0: always the Subway */
static void l251_start(void)
{
  if (l241_on) return;
  l241_on = 1; l241_tower = -1; l241_pos = 0; l243_kred = S248_KONT(&l248_set); l241_arena = (s32)((((ReadHardwareRandomNumber() + l243_polls) * 2654435761u) >> 16) * 9 >> 16);
}

int main(void)
{
  Item port = CreateMsgPort("MK3V201", 0, 0);
  MsgPort *mp = port >= 0 ? (MsgPort *)LookupItem(port) : 0;
  u32 portsig = mp ? mp->mp_Signal : 0;
  static char cmd[128], tit[80]; char *p;
#ifdef L201_POISON
  l205_poison();
#endif
#ifdef L201_DIAG
  {
    u32 b = 0; int i, direct = 0;
    InitControlPad(1); l205_pad = 1;
    l205_line("MK3 v205 diagnostic: launcher running", 0, 0, 0);
    l205_mem();
    l205_line("hold A now: skip select (Bridge fight)", 0, 0, 0);
    l205_line("hold B now: no sound", 0, 0, 0);
    l205_show(0);
    for (i = 0; i < 180; i++) { l205_wait(1); DoControlPad(1, &b, ~0); if (b & ControlA) direct = 1; if (b & ControlB) l205_nosnd = 1; }
    if (direct) { l205_line("A held: straight to the fight", 0, 0, 0); l201_arena = 5; }
    if (l205_nosnd) l205_line("B held: no sound", 0, 0, 0);
    l205_readtest();
    l205_n = 0; l205_line("MK3 v205 diagnostic: launcher running", 0, 0, 0);
    l205_show(0); l205_wait(60);
#ifdef L201_BENCH
    l201_run("CELBENCH", port, portsig);   /* v206: the drawing benchmark, once */
#endif
    if (direct) goto fight;
  }
#elif defined(L201_BENCH)
  l201_run("CELBENCH", port, portsig);   /* v208: a test disc runs the drawing benchmark once, then the game */
#endif
  {MemInfo d, v; AvailMem(&d, MEMTYPE_DRAM); AvailMem(&v, MEMTYPE_VRAM);
   l201_info[1] = d.minfo_TaskFree; l201_info[2] = d.minfo_TaskLargest; l201_info[3] = v.minfo_TaskFree; l201_info[4] = v.minfo_TaskLargest;
   l201_info[5] = d.minfo_SysFree; l201_info[6] = v.minfo_SysFree;}
  set248_default(&l248_set); l270_hi.e[9].w = 3;      /* (the title program sends the table as the disc starts) */
  for (;;) {
#ifndef L201_DIRECT   /* test: straight to the fight, to measure what the launcher alone costs */
#ifdef L201_DIAG
    if (!l201_run(l205_nosnd ? "MK3SEL nosnd" : "MK3SEL", port, portsig)) break;
#else
    if (l247_title) { s32 k = l247_title - 1; l247_title = 0; l252_battle = 0; p = l201_cat(tit, "MK3TIT "); *p++ = (char)('0' + k); *l248_arg(l270_arg(p)) = 0; if (!l201_run(tit, port, portsig)) break; }
    else if (l270_ask[0] || l270_ask[1]) { *l248_arg(l270_arg(l201_cat(tit, "MK3TIT 4"))) = 0; if (!l201_run(tit, port, portsig)) break; }      /* his initials, and on */
    if (l251_sel) {
      static char sel[64]; l251_sel = 0; p = l201_cat(sel, "MK3SEL");
      if (l251_who == 3) { p = l201_cat(p, " B"); p = l201_num(p, (s32)(l250_last >> 16) % 11); }
      *l217_arg(p) = 0; if (!l201_run(sel, port, portsig)) break;
      if (l251_who == 2) l201_p1 = l201_p2;          /* one player, the second controller's: he is the fight's player 1 */
      if (l251_who != 3 && l241_on && l243_kred > 0) l243_kred--;      /* a kontinue; v251: the options' number does not count the start */
    }
    if (l251_who != 3) l251_start();                 /* v251: the winner of a match for two goes on alone, up his ladder or a new one */
    if (l251_who != 3) {
      static char lad[64]; char *q = l201_cat(lad, "MK3LAD "); int first = l241_tower < 0, i;
      q = l201_num(q, l201_p1); *q++ = ' '; q = l201_num(q, l241_tower); *q++ = ' '; q = l201_num(q, l241_map); *q++ = ' '; q = l201_num(q, l241_pos); *l217_arg(q) = 0;
      if (l201_run(lad, port, portsig) && l241_tower < 0) l241_tower = 2;
      if (l241_tower < 0 || l241_tower > 2) { l241_on = 0; l241_tower = -1; l251_sel = 1; continue; }
      if (l241_map > 5) l241_map = 0;
      if (first) {   /* v248: hard: not below the floor that the original's hardest setting has (mkmain.c mhe_minimums_5) */
        static const unsigned char low[3] = {4, 5, 3};
        l241_diff = l241_diff0[l241_tower]; if (l248_set.diff == 2 && l241_diff < low[l241_tower]) l241_diff = low[l241_tower];
      }
      l201_p2 = ladder241_maps[l241_map][l241_first[l241_tower] + l241_pos];
      for (i = 0; i < 11; i++) {   /* the eleven arenas in turn, those on this disc */
        l201_cat(l201_cat(lad, arena202_dirs[l241_arena]), "/MK3FIG0"); if (GetFileSize(lad) > 0) break;
        l241_arena = (l241_arena + 1) % 11;
      }
      l201_arena = l201_p2 == 15 ? 4 : l241_arena; l241_result = 0;   /* v244: Motaro is always on the Balcony (mkmain.c play_1_round) */
    }
    l252_battle++; l252_kode = 0;
    if (l251_who == 3) {   /* v252: mkvs.c vs_or_ladder: two players: the VS screen; it stays while the fight loads */
      static char vs[64]; char *q = l201_cat(vs, "MK3VS ");
      q = l201_num(q, l201_p1); *q++ = ' '; q = l201_num(q, l201_p2); *q++ = ' '; q = l201_num(q, l252_battle); *l217_arg(q) = 0;
      l201_run(vs, port, portsig);
      if (l252_kode == 10) {   /* the hidden game, in place of the match; then it is over (mkr1.c space_game) */
        q = l201_cat(vs, "MK3HID"); *l217_arg(q) = 0; l201_run(vs, port, portsig);
        l270_over(0); l270_over(1); l241_on = 0; l251_who = 1; l250_last = 0; l247_title = 2; l251_sel = 1; continue;
      }
    }
#endif
#endif
  fight:
    {
      /* the arena's folder, or the disc's root (a disc with one arena) */
      static char host[32];
      /* v245: Shao Kahn's Pit: only for him (mkmain.c play_1_round), so no arena of the select screen */
      const char *dir = l201_p2 == 16 ? "KAHN" : l201_arena >= 0 && l201_arena < ARENA202_N ? arena202_dirs[l201_arena] : 0;
      char *q = host; int many = 0;   /* v228: many: MK3FIG0 ... , one per two groups of fighters */
      if (dir) { q = l201_cat(l201_cat(host, dir), "/MK3FIG0"); many = GetFileSize(host) > 0; if (!many) { l201_cat(l201_cat(host, dir), "/MK3FIGHT"); if (GetFileSize(host) <= 0) dir = 0; } }
      q = host; if (dir) { q = l201_cat(q, dir); *q++ = '/'; }
      l201_cat(q, "MK3FIGHT.HST");
      l201_load_host(host);
      ScavengeMem();   /* give back any whole page the file read left empty */
      p = cmd; if (dir) { p = l201_cat(p, dir); *p++ = '/'; }
      if (many) {   /* a program of this pair's own (MK3X, the lower number first), or the groups' */
        s32 a = l201_p1 < l201_p2 ? l201_p1 : l201_p2, b = l201_p1 < l201_p2 ? l201_p2 : l201_p1; char *n = p;
        p = l201_cat(p, "MK3X"); *p++ = "0123456789abcdef"[a & 15]; *p++ = "0123456789abcdef"[b & 15]; *p = 0;
        if (l201_p2 == 15) { p = l201_cat(n, "MK3BOS"); p = l201_num(p, l201_p1 >= 0 && l201_p1 < 15 ? l201_p1 : 0); }   /* v244: his programs, one per fighter (v253) */
        else if (l201_p2 == 16) { p = l201_cat(n, "MK3FIG"); p = l201_num(p, l201_p1 >= 0 && l201_p1 < 15 ? l201_p1 : 0); }   /* v245 */
        else if (a == b || b > 14 || GetFileSize(cmd) <= 0) { p = l201_cat(n, "MK3FIG"); p = l201_num(p, l228_prog(l201_p1, l201_p2)); }
        *p++ = ' ';
      }
      else p = l201_cat(p, "MK3FIGHT ");
    }
    p = l201_num(p, l201_p1); *p++ = ' ';
    p = l201_num(p, l201_p2);
    if (l201_host) { *p++ = ' '; p = l201_num(p, (s32)l201_host); *p++ = ' '; p = l201_num(p, l201_host_len); }
    if (l241_on) { p = l201_cat(p, " C"); p = l201_num(p, l243_kred); }   /* v243 */
    if (l252_kode && !l252_boss) { p = l201_cat(p, " E"); p = l201_num(p, l252_kode); }   /* v252 */
    if (l252_boss) p = l201_cat(p, " X1");
    if (l251_who != 3 && !l252_boss) { p = l201_cat(p, " D"); p = l201_num(p, l241_diff); p = l201_cat(p, " O"); p = l201_num(p, l241_tower); p = l201_cat(p, " W"); p = l201_num(p, 1 | l270_wiar[l251_who - 1] << 8); }   /* v241 */
    else { static const unsigned char one[3] = {2, 4, 7}; p = l201_cat(p, " D"); p = l201_num(p, one[l248_set.diff]); l241_result = 0; }   /* v248: a single fight: the settings' level (4 is the original's own) */
    p = l217_arg(p);
#ifdef L201_DIAG
    if (l205_nosnd) p = l201_cat(p, " nosnd");
#endif
    *p = 0;
    if (!l201_run(cmd, port, portsig)) break;
    { s32 how = (s32)(l241_result & 255);
      if (l251_who == 3 && (how & 32)) {   /* v252: "winner of this round battles ...": Motaro, Shao Kahn, Noob or Smoke, each in his own arena, with the winner's controller */
        l252_result = l241_result; l252_two[0] = l201_p1; l252_two[1] = l201_p2; how &= 3;
        if (how == 2) l201_p1 = l201_p2;
        l251_who = how; l201_p2 = l252_kode == 11 ? 15 : l252_kode == 12 ? 16 : l252_kode == 13 ? 17 : 14; l252_boss = 1;
        if (l201_p2 == 15) l201_arena = 4; else if (l201_p2 == 17) l201_arena = ARENA202_DORFEN;
        l201_run("MK3VS 99", port, portsig);   /* "NOW LOADING", until it is there */
        goto fight;
      }
      if (l252_boss) {   /* and back to the match he has won: did the loser press Start? */
        l252_result &= ~0xff00u; l201_p1 = l252_two[0]; l201_p2 = l252_two[1];
        if (how != 4) { l251_who = 3; l241_result = (l252_result & ~0xf0u) | (how & 16); how = (s32)(l241_result & 255); }
      }
      /* src/mkmain.c inc_winners_wiar, do_buyin; a kode's boss leaves nobody a champion (special_game_init) */
      if (how == 4 || (l251_who == 3 && l252_boss)) { l270_over(0); l270_over(1); }
      else if (l251_who == 3) { if (how & 3) { l270_won((how & 3) - 1); l270_over(2 - (how & 3)); } }
      else if (how == 1) l270_won(l251_who - 1);
      else if (how && how != 6) l270_over(l251_who - 1);   /* (6, v273: the other player came in: nobody has lost) */
      if (how == 4) { l252_boss = 0; l241_on = 0; l251_who = 1; l250_last = 0; l247_title = 3; l251_sel = 1; }   /* v248: quit from the pause menu */
      else if (l251_who == 3) {   /* v250; v251: +16: the loser plays again; else the winner goes on alone with the fighter he has */
        l250_last = l241_result & (l252_boss ? ~0xffffu : ~0xf0u); l252_boss = 0;     /* (after a boss nobody is the champion: special_game_init) */
        if (!how || (how & 16)) l251_sel = 1;
        else { l251_who = how; if (how == 2) l201_p1 = l201_p2; }
      }
      else {   /* v241: the ladder */
        if (how) { l241_diff = (s32)((l241_result >> 8) & 255); l241_arena = (s32)(l241_result >> 16) % 11; }
        if (how == 1 && l201_p2 != 16) l241_pos++;
        else if (how == 1 || how == 3) {
          /* v245, v246: Shao Kahn was the last: the tower is done, and MK3END shows the ending; v243: GAME OVER */
          if (how == 1) { char *q = l201_cat(cmd, "MK3END "); q = l201_num(q, l201_p1); *q++ = ' '; q = l201_num(q, l241_tower); *l217_arg(q) = 0; if (!l201_run(cmd, port, portsig)) break; }
          l270_over(l251_who - 1);      /* the tower is done: his streak too */
          l241_on = 0; l251_who = 1; l247_title = 2; l251_sel = 1;
        }
        else { l251_sel = 1; if (how == 5) l251_who = 3 - l251_who; if (how == 6) l251_who = 3; }   /* he goes on, or (5) the other controller's player came in in his place, or (6, v273) in the middle of the fight: both choose */
      }
      l241_result = 0;
    }
  }
  return 0;
}
