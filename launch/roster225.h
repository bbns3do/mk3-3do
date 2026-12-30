/* v225: the fighters the disc has (src/mkgame.h FT_*), in the order the opponent line steps through them.
   Each one also needs: its frames (combat112_assets, tools/make_combat225.py), its sounds
   (tools/fighter_snd225.py, rt/rt_snd167.c s225_f), its select animations (drone202_assets) and its
   entries in the game's tables (RT225_ROSTER). */
#define ROSTER225_N 15
static const struct { short ch; const char *line; } roster225[ROSTER225_N] = {
  { 4, "OPPONENT: SUB-ZERO" },
  { 9, "OPPONENT: KUNG LAO" },
  { 0, "OPPONENT: KANO" },
  { 11, "OPPONENT: SHEEVA" },
  { 14, "OPPONENT: SMOKE" },
  { 7, "OPPONENT: SEKTOR" },
  { 8, "OPPONENT: CYRAX" },
  { 1, "OPPONENT: SONYA" },
  { 2, "OPPONENT: JAX" },
  { 3, "OPPONENT: NIGHTWOLF" },
  { 5, "OPPONENT: STRYKER" },
  { 6, "OPPONENT: SINDEL" },
  { 10, "OPPONENT: KABAL" },
  { 13, "OPPONENT: LIU KANG" },
  { 12, "OPPONENT: SHANG TSUNG" }
};
/* v226: Noob Saibot, as in the game: nobody plays him and he is met only in his own arena. Choosing Noob's
   Dorfen (arena202.h) sets the opponent to him (src/mksel.c, rt/rt_boot.c). His frames are Kano's. */
#define ROSTER226_NOOB "OPPONENT: NOOB SAIBOT"
/* v228: the group of each fighter, by number (tools/groups228.py GROUPS): the fight programs hold two groups each */
#define GROUPS228 8
static const char group228[15] = {2, 3, 2, 1, 4, 6, 4, 0, 0, 5, 7, 3, 5, 6, 1};
