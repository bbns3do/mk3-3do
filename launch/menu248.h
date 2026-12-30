/* MK3 3DO port, v248: the options, for the start screen (launch/title247.c) and the pause menu (launch/pause248.c): what the lines
   say and what the buttons do. Each program draws the lines itself. */
#include "set248.h"
#define M248_START 0        /* START GAME, OPTIONS */
#define M248_OPTIONS 1
#define M248_PAUSE 2
#define M248_QUIT 3
#define M248_PAD 4          /* and 5: the buttons of players 1 and 2 */
/* what came of it */
#define M248_GO 1           /* start the game, or on with the fight */
#define M248_LEAVE 2        /* quit */
#define M248_CLOSE 3        /* back from the start screen's first page */
/* sounds asked for */
#define M248_MOVE 1
#define M248_TICK 2
typedef struct {
  Set248 set;
  int page, row, home, homerow;      /* home: the page BACK goes to from the buttons */
  int test;                          /* a test disc: the one-button finishers */
  int result, sound, changed;        /* set by menu248_tick; the caller clears them */
  int draw;                          /* counts up when what is on screen changes */
  int asking; u32 asked; int note;   /* the buttons: 1 waits for all to be let go, 2 listens; what is held so far; note: why not */
  u32 was; int rep; int hold;        /* hold: the layout was just reset: nothing counts until every button is up */
} Menu248;

#ifndef MENU248_TYPES      /* (the fight itself needs the block only: rt/rt_set248.inc) */
static char *m248_put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *m248_num(char *d, int v) { if (v > 99) *d++ = (char)('0' + v / 100); if (v > 9) *d++ = (char)('0' + v / 10 % 10); *d++ = (char)('0' + v % 10); *d = 0; return d; }
#define M248_DIFF 0
#define M248_BLOOD 1
#define M248_SHAKE 2
#define M248_MUSIC 3
#define M248_SOUND 4
#define M248_P1 5
#define M248_P2 6
#define M248_BACK 7
#define M248_RESUME 8
#define M248_FINISH 9
#define M248_END 10
#define M248_NEW 11
#define M248_OPT 12
#define M248_NO 13
#define M248_YES 14
#define M248_RESET 15
#define M248_KONT 16        /* v251: only in the options before the game */
#define M248_BTN 17         /* 17-23: an action's button */
static int menu248_rows(const Menu248 *m, const u8 **list)
{
  static const u8 a[2] = {M248_NEW, M248_OPT}, b[9] = {M248_DIFF, M248_KONT, M248_BLOOD, M248_SHAKE, M248_MUSIC, M248_SOUND, M248_P1, M248_P2, M248_BACK},
    c[10] = {M248_RESUME, M248_DIFF, M248_BLOOD, M248_SHAKE, M248_MUSIC, M248_SOUND, M248_P1, M248_P2, M248_FINISH, M248_END}, c2[9] = {M248_RESUME, M248_DIFF, M248_BLOOD, M248_SHAKE, M248_MUSIC, M248_SOUND, M248_P1, M248_P2, M248_END},
    q[2] = {M248_NO, M248_YES}, p[9] = {17, 18, 19, 20, 21, 22, 23, M248_RESET, M248_BACK};
  switch (m->page) {
    case M248_START: *list = a; return 2;
    case M248_OPTIONS: *list = b; return 9;
    case M248_PAUSE: *list = m->test ? c : c2; return m->test ? 10 : 9;
    case M248_QUIT: *list = q; return 2;
  }
  *list = p; return 9;
}
static const char *menu248_title(const Menu248 *m)
{
  static const char *t[6] = {"", "OPTIONS", "PAUSED", "QUIT THE GAME", "PLAYER 1 CONTROLS", "PLAYER 2 CONTROLS"};
  return t[m->page];
}
/* row i: its name, its value, and for a slider its place (else -1) */
static int menu248_line(const Menu248 *m, int i, const char **name, char *value)
{
  static const char *n[24] = {"DIFFICULTY", "BLOOD", "SCREEN SHAKE", "MUSIC", "SOUNDS", "PLAYER 1 CONTROLS", "PLAYER 2 CONTROLS", "BACK", "RESUME", "ONE BUTTON FINISH", "QUIT", "START GAME", "OPTIONS", "NO", "YES", "DEFAULT BUTTONS", "KONTINUES",
    "HIGH PUNCH", "LOW PUNCH", "HIGH KICK", "LOW KICK", "BLOCK", "RUN", "PAUSE"};
  static const char *d[3] = {"EASY", "MEDIUM", "HARD"}; const u8 *l; int w;
  menu248_rows(m, &l); w = l[i]; *name = n[w]; *value = 0;
  switch (w) {
    case M248_DIFF: m248_put(value, d[m->set.diff]); break;
    case M248_KONT: m248_num(value, S248_KONT(&m->set)); break;
    case M248_BLOOD: m248_put(value, m->set.blood ? "ON" : "OFF"); break;
    case M248_SHAKE: m248_put(value, m->set.shake ? "ON" : "OFF"); break;
    case M248_FINISH: m248_put(value, m->set.finish ? "ON" : "OFF"); break;
    case M248_MUSIC: if (m->set.music) m248_num(value, m->set.music); else m248_put(value, "OFF"); return m->set.music;
    case M248_SOUND: if (m->set.sound) m248_num(value, m->set.sound); else m248_put(value, "OFF"); return m->set.sound;
  }
  if (w >= M248_BTN) {
    static const char b[7] = {'A', 'B', 'C', 'L', 'R', 'X', 'P'}; int a = w - M248_BTN, k, p = m->page - M248_PAD; u32 two = s248_two(m->set.pair[p], a); char *v = value;
    if (m->asking && m->row == i) m248_put(value, a == 4 || a == 5 ? "PRESS 1 OR 2" : "PRESS");
    else for (k = 0; k < 7; k++) if (two ? two >> k & 1 : (int)S248_AT(m->set.btn[p], k) == a) { if (v != value) v = m248_put(v, " + "); *v++ = b[k]; *v = 0; }
  }
  return -1;
}
/* an action on one button (it and the one that was there change places) or, block and run, on two. -> 1 done */
static int menu248_give(Set248 *s, int p, int act, u32 held)
{
  u32 b = s->btn[p], pr = s->pair[p]; int n = s248_bits(held), k, j, old = -1, sh = act == 5 ? 7 : 0;
  for (k = 0; k < 7; k++) if ((int)S248_AT(b, k) == act) old = k;
  if (n == 1) {
    int prev; for (k = 0; !(held >> k & 1); k++) ;
    prev = (int)S248_AT(b, k); if (prev == act) return 1;
    if (act == 6 && ((pr | pr >> 7) & held & 127)) return 0;             /* pause stays out of the pairs */
    if (old < 0 && prev != 7) for (j = 0; j < 7; j++) if (S248_AT(b, j) == 7) old = j;   /* it was a pair: its old button is free */
    b = (b & ~(7u << (3 * k))) | (u32)act << (3 * k); if (old >= 0) b = (b & ~(7u << (3 * old))) | (u32)prev << (3 * old);
    if (act == 4 || act == 5) pr &= ~(127u << sh);
  }
  else if (n == 2 && (act == 4 || act == 5)) { if (old >= 0) b |= 7u << (3 * old); pr = (pr & ~(127u << sh)) | held << sh; }
  else return 0;
  if (!s248_layout_ok(b, pr)) return 0;
  s->btn[p] = b; s->pair[p] = pr; return 1;
}
/* v249: the menus go by the player's own layout: what a player's seven buttons (held) mean here. 1 choose: the buttons of high punch
   and high kick, and pause's; 2 back: low punch's and run's; 4 pause's */
static u32 menu248_means(const Set248 *s, int p, u32 held)
{
  static const u8 means[8] = {1, 2, 1, 0, 0, 2, 5, 0}; u32 r = 0; int k;
  for (k = 0; k < 7; k++) if (held >> k & 1) r |= means[S248_AT(s->btn[p], k)];
  return r;
}
/* dir: UP ... of either player, held; one, two: the players' seven buttons as bits A, B, C, L, R, X, P; pausing: a fight's menu, which the pause button leaves */
#define M248_UP 1
#define M248_DOWN 2
#define M248_LEFT 4
#define M248_RIGHT 8
static void menu248_page(Menu248 *m, int page, int row) { m->page = page; m->row = row; m->draw++; }
static void menu248_tick(Menu248 *m, u32 dir, u32 one, u32 two, int pausing)
{
  u32 phys = one | two, means = menu248_means(&m->set, 0, one) | menu248_means(&m->set, 1, two);
  const u8 *l; int n = menu248_rows(m, &l), w = l[m->row], d = 0, ok, no; u32 now = dir | means << 4, hit = now & ~m->was, go = hit;
  if (now & 15 && now == m->was) { if (++m->rep > 18) { m->rep = 15; go |= now & 15; } } else m->rep = 0;
  m->was = now;
  if (m->hold) { if (!phys) m->hold = 0; return; }
  if (m->asking) {                                         /* a button, or two, for the action */
    if (hit & 15) { m->asking = 0; m->draw++; return; }
    if (m->asking == 1) { if (!phys) m->asking = 2; return; }
    m->asked |= phys;
    if (m->asked && !phys) {
      if (menu248_give(&m->set, m->page - M248_PAD, w - M248_BTN, m->asked)) { m->asking = 0; m->hold = 1; m->changed = 1; m->sound = M248_TICK; }
      m->asked = 0; m->draw++;
    }
    return;
  }
  if (go & M248_UP) { m->row = m->row ? m->row - 1 : n - 1; m->sound = M248_MOVE; m->draw++; return; }
  if (go & M248_DOWN) { m->row = m->row < n - 1 ? m->row + 1 : 0; m->sound = M248_MOVE; m->draw++; return; }
  if (go & M248_LEFT) d = -1;
  if (go & M248_RIGHT) d = 1;
  hit >>= 4;
  if (pausing && (hit & 4)) { m->result = M248_GO; return; }
  ok = (hit & 1) != 0; no = (hit & 2) != 0;
  if (ok && !d && (w <= M248_SHAKE || w == M248_FINISH || w == M248_KONT)) d = 2;
  if (d) switch (w) {
    case M248_DIFF: { int v = m->set.diff + (d > 0 ? 1 : -1); if (v > 2) v = d == 2 ? 0 : 2; m->set.diff = (u8)(v < 0 ? 0 : v); goto set; }
    case M248_KONT: { int v = S248_KONT(&m->set) + (d > 0 ? 1 : -1); if (v > 8) v = d == 2 ? 1 : 8; m->set.kont = (u8)(v < 1 ? 1 : v); goto set; }
    case M248_BLOOD: m->set.blood ^= 1; goto set;
    case M248_SHAKE: m->set.shake ^= 1; goto set;
    case M248_FINISH: m->set.finish ^= 1; goto set;
    case M248_MUSIC: case M248_SOUND: { int v; if (d == 2) break; v = (w == M248_MUSIC ? m->set.music : m->set.sound) + 5 * d; v = v < 0 ? 0 : v > 100 ? 100 : v; if (w == M248_MUSIC) m->set.music = (u8)v; else m->set.sound = (u8)v; goto set; }
    set: m->changed = 1; m->sound = M248_TICK; m->draw++; return;
  }
  if (ok) {
    m->sound = M248_TICK;
    if (w >= M248_BTN) { m->asking = 1; m->asked = 0; m->draw++; return; }
    switch (w) {
      case M248_P1: case M248_P2: m->home = m->page; m->homerow = m->row; menu248_page(m, M248_PAD + w - M248_P1, 0); return;
      case M248_RESUME: case M248_NEW: m->result = M248_GO; return;
      case M248_OPT: menu248_page(m, M248_OPTIONS, 0); return;
      case M248_END: menu248_page(m, M248_QUIT, 0); return;
      case M248_YES: m->result = M248_LEAVE; return;
      case M248_RESET: m->set.btn[m->page - M248_PAD] = SET248_BTN; m->set.pair[m->page - M248_PAD] = 0; m->hold = 1; m->changed = 1; m->draw++; return;
      case M248_BACK: case M248_NO: no = 1; break;
      default: m->sound = 0;
    }
  }
  if (no) {
    m->sound = M248_MOVE;
    if (m->page >= M248_PAD) menu248_page(m, m->home, m->homerow);
    else if (m->page == M248_OPTIONS) menu248_page(m, M248_START, 1);
    else if (m->page == M248_QUIT) menu248_page(m, M248_PAUSE, m->test ? 9 : 8);
    else m->result = m->page == M248_PAUSE ? M248_GO : M248_CLOSE;
  }
}
#endif
