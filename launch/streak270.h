#ifndef STREAK270_H
#define STREAK270_H
/* The longest winning streaks (src/mkhstd.c): ten lines, most wins first. The launcher keeps them while the console is on and hands them
   to the title program ("H<address>"), which shows them, asks for initials and sends them back ('HI27'). They are saved in a file of
   their own (launch/save248.h L270_FILE), as large as the settings', so that neither can harm the other */
typedef struct { u8 n[3], w; } Hi270Line;
typedef struct { u32 magic; Hi270Line e[10]; u32 sum; } Hi270;         /* 48 bytes, as Set248: the same sum */
#define HI270_MAGIC 0x4D4B3348     /* 'MK3H' */
#define HI270_MSG 0x48493237       /* 'HI27': data pointer = the sender's table */
#ifndef HI270_TYPES          /* (the launcher only carries it: its page of memory is full) */
static void hi270_default(Hi270 *h)          /* src/mkmain.c factory_initials */
{
  static const char n[10][4] = {"MK4", "WWF", "NHL", "MK3", "MK2", "MK1", "DOM", "CAR", "ROD", "OFF"}; static const u8 w[10] = {10, 9, 9, 7, 6, 6, 5, 5, 4, 3};
  int i, k;
  h->magic = HI270_MAGIC; for (i = 0; i < 10; i++) { for (k = 0; k < 3; k++) h->e[i].n[k] = (u8)n[i][k]; h->e[i].w = w[i]; }
  h->sum = set248_sum((const Set248 *)h);
}
static int hi270_ok(const Hi270 *h)
{
  int i, k;
  if (h->magic != HI270_MAGIC || h->sum != set248_sum((const Set248 *)h)) return 0;
  for (i = 0; i < 10; i++) {
    if (!h->e[i].w || (i && h->e[i].w > h->e[i - 1].w)) return 0;
    for (k = 0; k < 3; k++) { u8 c = h->e[i].n[k]; if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return 0; }
  }
  return 1;
}
#endif
#endif
