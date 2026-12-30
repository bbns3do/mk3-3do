/* v248: the settings (launch/set248.h) and the pause menu (launch/pause248.c) in the fight and select programs. Included by rt_gpu.c */
#define MENU248_TYPES
#include "../launch/menu248.h"
#include "../launch/pause248.h"
#include "filefunctions.h"
extern u32 rt217_cfg;
extern int rt251_swap;         /* v251: the one player has the second controller: its layout is his */
#ifdef RT201_SELPROG
#define RT251_PL0 0
#else
#define RT251_PL0 rt251_swap
#endif
Set248 rt248_set = {SET248_MAGIC, 1, 1, 1, 1, 100, 100, 1, 0, {SET248_BTN, SET248_BTN}};    /* (set248_default, for a program run without the launcher) */
int rt248_up;   /* v256: the menu has the announcer's buffer (rt_snd167.c rt256_slot) */
int rt248_state, rt248_result, rt248_click;      /* state: 0 no menu, 1 asked for, 2 up, -1 it could not be loaded; result: M248_ GO, LEAVE; click: a sound wanted */
extern int s248_music, s248_sound, rt209_noshake, rt209_noblood;
extern short f_no_blood, cmos_diff;
void rt248_apply(void)       /* the settings, everywhere they are used */
{
  const Set248 *s = &rt248_set;
  rt217_cfg = (rt217_cfg & ~(0x1ffffful | 1ul << 30)) | s->btn[RT251_PL0] | 1ul << 31 | (u32)s->finish << 30;
  rt209_noshake = !s->shake; rt209_noblood = !s->blood; f_no_blood = (short)!s->blood; cmos_diff = (short)(s->diff * 2);   /* very easy, medium, very hard of the original's five */
  s248_music = S248_GAIN(s->music); s248_sound = S248_GAIN(s->sound);
}
void rt248_args(int argc, char **argv)
{
  int k;
  for (k = 1; k < argc; k++) if (argv[k] && argv[k][0] == 'S' && argv[k][1] <= '9') {       /* the launcher's copy; the title program has checked it */
    u32 v = 0; const char *q = argv[k] + 1; while (*q >= '0' && *q <= '9') v = v * 10 + (u32)(*q++ - '0');
    if (((const Set248 *)v)->magic == SET248_MAGIC) rt248_set = *(const Set248 *)v;
  }
  rt248_apply();
}
#ifdef RT201_FIGHT
static Pause248 *p248; static CodeHandle c248;
volatile u32 rt248q[8] = {0x51323438};        /* test runs: state, page, row, result, times opened, the menu's block, LoadCode's answer, the save's */
extern void rt256_slot(int);
static void rt248_close(void)
{
  if (!p248) { rt248_up = 0; rt256_slot(0); return; }
  rt248_set = p248->m.set;
  UnloadCode(c248); FreeMem(p248, sizeof(Pause248)); p248 = 0; rt248_up = 0; rt256_slot(0); ScavengeMem();
}
static void rt248_overlay(void)               /* once a picture while the game is paused; on the main stack */
{
  if (rt248_state == 1) {
    s32 e; rt248_up = 1; rt256_slot(1);        /* v256: the menu fits in the announcer's buffer: it always comes up */
    p248 = (Pause248 *)AllocMem(sizeof(Pause248), MEMTYPE_CEL | MEMTYPE_FILL);
    if (!p248) { rt248_state = -1; return; }
    e = LoadCode("^/MK3PAUSE", &c248); if (e < 0) e = LoadCode("MK3PAUSE", &c248);      /* (a fight begins in its arena's folder) */
    rt248q[6] = (u32)e;
    if (e < 0) { FreeMem(p248, sizeof(Pause248)); p248 = 0; rt248_state = -1; return; }
    p248->m.set = rt248_set; p248->m.page = M248_PAUSE; p248->m.was = ~0u; p248->m.set.finish = (u8)(rt217_cfg >> 30 & 1);
#if defined(RT249_ONEBUTTON) && defined(RT216_FINISH)
    p248->m.test = 1;
#endif
    rt248q[4]++; rt248q[5] = (u32)p248; rt248_state = 2;
  }
  if (rt248_state != 2 || !p248) return;
  { extern u32 rt248_dirs[2], rt248_buttons[2]; int r;
    p248->dir = rt248_dirs[0] | rt248_dirs[1]; p248->phys = rt248_buttons[rt251_swap]; p248->two = rt248_buttons[!rt251_swap];
    if (!rt248_result) {
      ExecuteAsSubroutine(c248, 0, (char **)p248);
      if (p248->m.changed) {
        extern void rt248_diff(void), rt248_music(void); u8 d = rt248_set.diff, v = rt248_set.music;
        p248->m.changed = 0; rt248_set = p248->m.set; rt248_apply(); if (rt248_set.diff != d) rt248_diff(); if (rt248_set.music != v) rt248_music();
      }
      if (p248->m.sound) { rt248_click = 1; p248->m.sound = 0; }
      r = p248->m.result; if (r) rt248_result = r;
      rt248q[1] = (u32)p248->m.page; rt248q[2] = (u32)p248->m.row; rt248q[3] = (u32)r; if (p248->saved) rt248q[7] = (u32)p248->saved;
    }
    DrawCels(cur_bitmap, (CCB *)p248->list); }
}
int rt248_kont(void) { return S248_KONT(&rt248_set); }
void rt248_done(void) { rt248_close(); rt248_state = 0; }
#endif

/* the pads as the game's seven buttons. An action on two buttons together: each of the two waits three ticks for the other
   before it counts for itself, so that the pair does not come out as a punch; once the pair is in, its buttons do nothing
   else until both are up */
u32 rt248_dirs[2], rt248_buttons[2];         /* a player each */
static u32 rt248_act(u32 held, int pl)       /* held: buttons; -> actions, a bit each (6 pause) */
{
  static struct { u32 was, on[2]; u8 wait[7], late[7]; } st[2]; u32 *on = st[pl].on, was = st[pl].was, act = 0, eat = 0, cfg = pl ? rt248_set.btn[1] : rt217_cfg,
    two2 = rt248_set.pair[pl ^ RT251_PL0], pair = (two2 | two2 >> 7) & 127; u8 *wait = st[pl].wait, *late = st[pl].late; int k, a;
  st[pl].was = held;
  if (!pair) { for (k = 0; k < 7; k++) if (held >> k & 1) { a = (int)S248_AT(cfg, k); if (a < 7) act |= 1u << a; } return act; }
  for (k = 0; k < 7; k++) if (pair >> k & 1) {
    if (held & ~was & 1u << k) wait[k] = 3;
    else if (wait[k]) { if (!(held >> k & 1)) { late[k] = 2; wait[k] = 0; } else wait[k]--; }       /* a tap shorter than the wait still counts */
  }
  for (a = 0; a < 2; a++) {
    u32 two = a ? two2 >> 7 & 127 : two2 & 127; int fresh = 1; if (!two) { on[a] = 0; continue; }
    for (k = 0; k < 7; k++) if ((two >> k & 1) && !wait[k]) fresh = 0;
    if (!on[a] && (held & two) == two && fresh) on[a] = 1;           /* both within the wait */
    if (on[a] == 1 && (held & two) == two) act |= 1u << (4 + a);
    else if (on[a]) on[a] = held & two ? 2 : 0;                    /* one is up: the other rests */
    if (on[a]) { eat |= two; for (k = 0; k < 7; k++) if (two >> k & 1) wait[k] = late[k] = 0; }
  }
  for (k = 0; k < 7; k++) {
    int down = held >> k & 1; if (eat >> k & 1 || wait[k]) continue;
    if (late[k]) { late[k]--; down = 1; }
    if (down) { a = (int)S248_AT(cfg, k); if (a < 7) act |= 1u << a; }
  }
  return act;
}
