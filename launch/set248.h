/* MK3 3DO port, v248: the player's settings: one block that the launcher keeps, hands to every program ("S<address>" on its
   command line) and writes to the console's save memory (/NVRAM/MK3) when a program sends it back changed ('SET8'). */
#ifndef SET248_H
#define SET248_H
typedef struct {
  u32 magic;                       /* 'MK3S' */
  u8 ver, diff, blood, shake;      /* ver: 2 (1 until v252: its finish was on by default, so it does not count); diff: 0 easy, 1 medium, 2 hard; blood, shake: 1 on */
  u8 music, sound, finish, kont;   /* music, sound: 0-100; finish: test discs' one-button finishers; v251: kontinues, 1-8 (0, a save from v248-v250: the usual 5) */
  u32 btn[2];                      /* players 1 and 2: what buttons A, B, C, L, R, X, P do, three bits each: 0 high punch, 1 low
                                      punch, 2 high kick, 3 low kick, 4 block, 5 run, 6 pause, 7 nothing (rt217_cfg's order) */
  u32 pair[2];                     /* two buttons together: block in bits 0-6, run in bits 7-13 (a bit a button); 0: one button */
  u32 streak[2];                   /* not used: the winning streaks have a file of their own (launch/streak270.h) */
  u32 more[2];
  u32 sum;
} Set248;                          /* 48 bytes */
#define SET248_MAGIC 0x4D4B3353
#define SET248_MSG 0x53455438      /* 'SET8': data pointer = the sender's block */
#define SET248_BTN (0u | 1u<<3 | 2u<<6 | 4u<<9 | 3u<<12 | 5u<<15 | 6u<<18)     /* A HP, B LP, C HK, L block, R LK, X run, P pause */
#define S248_KONT(s) ((s)->kont ? (s)->kont : 5)
#define S248_AT(c, k) (((c) >> (3 * (k))) & 7)

#ifndef MENU248_TYPES
static u32 set248_sum(const Set248 *s) { const u32 *p = (const u32 *)s; u32 v = 0x248; int i; for (i = 0; i < 11; i++) v = (v << 5 | v >> 27) ^ p[i]; return v; }
static void set248_default(Set248 *s)
{
  int i; u32 *p = (u32 *)s; for (i = 0; i < 12; i++) p[i] = 0;
  s->magic = SET248_MAGIC; s->ver = 2; s->diff = 1; s->blood = s->shake = 1; s->music = s->sound = 100; s->finish = 0; s->kont = 5; s->btn[0] = s->btn[1] = SET248_BTN; s->sum = set248_sum(s);
}
static u32 s248_two(u32 pair, int act) { return act == 4 ? pair & 127 : act == 5 ? pair >> 7 & 127 : 0; }
static int s248_bits(u32 m) { int n = 0; while (m) { n += (int)(m & 1); m >>= 1; } return n; }
/* every action on one button, or block and run on two; pause never in a pair */
static int s248_layout_ok(u32 btn, u32 pair)
{
  int k, a, n[8]; u32 p = 0;
  for (a = 0; a < 8; a++) n[a] = 0;
  for (k = 0; k < 7; k++) { a = (int)S248_AT(btn, k); n[a]++; if (a == 6) p = 1u << k; }
  for (a = 0; a < 7; a++) { u32 two = s248_two(pair, a); if (two ? n[a] || s248_bits(two) != 2 || (two & p) : n[a] != 1) return 0; }
  return !(pair & 127) || (pair & 127) != (pair >> 7 & 127);
}
static int set248_ok(const Set248 *s)
{
  return s->magic == SET248_MAGIC && (s->ver == 1 || s->ver == 2) && s->sum == set248_sum(s) && s->diff < 3 && s->blood < 2 && s->shake < 2 && s->finish < 2 && s->kont <= 8 && s->music <= 100 && s->sound <= 100 &&
         s248_layout_ok(s->btn[0], s->pair[0]) && s248_layout_ok(s->btn[1], s->pair[1]);
}
#endif
/* 0-100 -> a gain out of 256: the square, so that the steps sound even */
#define S248_GAIN(v) ((int)(v) * (int)(v) * 256 / 10000)
#ifdef SET248_LEVELS      /* the small programs: the block's address from the command line, and the two levels out of 256 */
static int set_pad = 1;                                                        /* v251: whose controller: 2 when player 2 plays alone (the launcher's A2) */
static Set248 set_now; static s32 g_music = 256, g_sound = 256;
static void set248_levels(void) { g_music = S248_GAIN(set_now.music); g_sound = S248_GAIN(set_now.sound); }
static void set248_args(int argc, char **argv)
{
  int k; set248_default(&set_now);
  for (k = 1; k < argc; k++) if (argv[k][0] == 'A' && argv[k][1] == '2') set_pad = 2;
  for (k = 1; k < argc; k++) if (argv[k][0] == 'S' && argv[k][1] >= '0' && argv[k][1] <= '9') {
    u32 v = 0; const char *q = argv[k] + 1; while (*q >= '0' && *q <= '9') v = v * 10 + (u32)(*q++ - '0');
    if (!(v & 3) && set248_ok((const Set248 *)v)) set_now = *(const Set248 *)v;
  }
  set248_levels();
}
#endif
#endif
