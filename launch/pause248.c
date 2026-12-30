/* MK3 3DO port, v248: MK3PAUSE, the pause menu. The fight loads it from the disc when the game is paused, calls it once a frame
   as a subroutine (LoadCode, ExecuteAsSubroutine) and unloads it when the fight goes on, so a fight's memory holds none of it.
   It reads the block that argv points to and writes the menu there as a list of cels, a letter each (16 KB with this program;
   a picture of the whole menu would be 33), which rt/rt_set248.inc draws. */
#include "types.h"
#include "msgport.h"
#include "save248.h"
#include "menu248.h"
#include "graphics.h"
#include "menu248_font.h"
#include "pause248.h"

static u32 *at, *end, *last;
static u16 (*ink)[16]; static u32 (*solid)[16];    /* the letters' colours, white and gold: 1 their shadow, 2-8 their shades; 8 x 8 of the shadow, of the brightest shade */
#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_LDPLUT)
/* sx, sy: how many times larger, 0 for a letter, which leaves the size and the drawing mode as the cel before had them */
static void cel(const void *src, int w, int h, u16 *plut, int x, int y, int sx, int sy, u32 pixc)
{
  u32 *p = at; if (p + 16 > end) return;
  if (last) last[1] = (u32)p;
  last = p; p[0] = FLAGS | (sx ? CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP : 0); p[2] = (u32)src; p[3] = (u32)plut; p[4] = (u32)(P248_X + x) << 16; p[5] = (u32)(P248_Y + y) << 16; p += 6;
  if (sx) { p[0] = (u32)sx << 20 >> 3; p[1] = 0; p[2] = 0; p[3] = (u32)sy << 16 >> 3; p[4] = p[5] = 0; p[6] = pixc; p += 7; }
  p[0] = (u32)(h - 1) << 6 | PRE0_BPP_4; p[1] = (u32)(w - 1) | PRE1_TLLSB_PDC0; at = p + 2;
}
static void box(int x, int y, int w, int h, int c) { cel(solid[c > 0], 8, 8, ink[c > 1], x, y, w, h, 0x1f001f00u); }     /* c: 0 the shadow, 1 white, 2 gold */
static int letter(char c) { int k; for (k = 0; f248_c[k]; k++) if (f248_c[k] == c) return k; return -1; }
static int width(const char *s) { int n = 0; for (; *s; s++) { int k = letter(*s); n += *s == '1' ? f248_w[letter('2')] : k < 0 ? 5 : f248_w[k]; } return n; }
static void text(int x, int y, const char *s, int gold)
{
  for (; *s; s++) {
    int k = letter(*s); if (k < 0) { x += 5; continue; }
    cel(f248_p[k], f248_w[k], F248_H, ink[gold], x, y, 0, 0, 0);
    x += *s == '1' ? f248_w[letter('2')] : f248_w[k];
  }
}
static void tell(const Set248 *s)          /* the launcher hands the settings to the next programs */
{
  Item port = FindMsgPort("MK3V201"), rp, msg;
  if (port < 0) return;
  rp = CreateMsgPort(0, 0, 0); msg = rp >= 0 ? CreateSmallMsg(0, 0, rp) : -1;
  if (msg >= 0 && SendSmallMsg(port, msg, (u32)s, SET248_MSG) >= 0) WaitPort(rp, msg);
  if (msg >= 0) DeleteMsg(msg);
  if (rp >= 0) DeleteMsgPort(rp);
}
int main(int argc, char **argv)
{
  Pause248 *p = (Pause248 *)argv; Menu248 *m = &p->m; const u8 *l; const char *t; int n, i, y; (void)argc;
  menu248_tick(m, p->dir, p->phys, p->two, 1);
  if (m->changed) p->dirty = 1;
  if (m->result && p->dirty) { p->dirty = 0; m->set.sum = set248_sum(&m->set); p->saved = l248_save(&m->set) ? 1 : l248_info[2]; tell(&m->set); }      /* left: into the console's save memory, and to the launcher */
  if (p->drawn == m->draw + 1) return 0;
  p->drawn = m->draw + 1; at = p->list; end = at + P248_WORDS; last = 0; ink = p->ink; solid = p->solid;
  for (i = 0; i < 16; i++) {
    int v = i < 2 ? i : i < 8 ? 7 + 4 * (i - 2) : 31; p->shade[i] = 0x0421; solid[0][i] = 0x11111111; solid[1][i] = 0x88888888;
    ink[0][i] = (u16)(v << 10 | v << 5 | v); ink[1][i] = (u16)(i < 2 ? ink[0][i] : v << 10 | (v * 21 >> 5) << 5 | 1);
  }
  cel(solid[0], 8, 8, p->shade, 0, 0, P248_W, P248_H, 0x8f008f00u);           /* the ground at half its light */
  n = menu248_rows(m, &l); y = m->page == M248_QUIT ? 50 : 24;
  for (i = 0; i < n; i++) {                                                /* the sliders */
    char v[24]; const char *name; int s = menu248_line(m, i, &name, v); if (s < 0) continue;
    box(128, y + 14 * i + 1, 104, 8, 0); if (s) box(130, y + 14 * i + 3, s, 4, i == m->row ? 2 : 1);
  }
  cel(p->nothing, 8, 8, p->shade, 0, 0, 8, 8, 0x1f001f00u); at[-9] = 1 << 20; at[-6] = 1 << 16;                  /* the letters' size from here on */
  t = menu248_title(m); text((P248_W - width(t)) / 2, 5, t, 0);
  for (i = 0; i < n; i++, y += 14) {
    char v[24]; const char *name; int s = menu248_line(m, i, &name, v), c = i == m->row;
    if (m->page == M248_QUIT) { text((P248_W - width(name)) / 2, y, name, c); continue; }
    text(12, y, name, c);
    if (s >= 0) text(238, y, v, c);
    else if (*v) text(m->page >= M248_PAD ? 128 : 160, y, v, c);
  }
  last[0] |= CCB_LAST; p->words = at - p->list;
  return 0;
}
