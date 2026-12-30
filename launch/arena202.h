/* v202: the arena folders of a disc with every arena (tools/make_disc202.py), by the game's
   background number (curback, src/mkbkgd.h BKGD_*_MOD). Shared by the launcher and the select
   program. */
static const char *const arena202_dirs[] = {"SUBWAY", "STREET", "BANK", "ROOF", "BALCONY", "BRIDGE",
                                            "SOUL", "BELL", "TEMPLE", "GRAVE", "PIT", "PORTAL",
                                            "DORFEN"};   /* v226: Noob's Dorfen (BKGD_NOWALL_MOD is 0x12: this is only its slot here) */
#define ARENA202_DORFEN 12
#define ARENA241_TOWER 13   /* v241: not an arena: the arena step's first line, the one-player game with its ladder (launch/ladder241.c) */
#define ARENA202_N ((int)(sizeof(arena202_dirs) / sizeof(arena202_dirs[0])))
