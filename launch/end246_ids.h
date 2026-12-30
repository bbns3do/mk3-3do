/* tools/make_end246.py: the pictures, sounds and scripts of END.BIN, and the scenes' tables */
#define P_STORM 0
#define P_BURN 6
#define P_TORCH 14
#define P_CASTTITLE 20
typedef struct { short x, who; unsigned short up, win, run; } Guy;
static const struct { short names, n; Guy g[2]; } cast[8] = {{21,1,{{90,0,0,5,26},{230,10,75,80,97}}},{61,2,{{86,1,146,151,168},{238,2,217,222,233}}},{99,2,{{86,9,281,286,321},{236,5,370,375,452}}},{167,1,{{86,3,500,505,593},{246,7,641,646,659}}},{219,1,{{86,4,708,713,722},{230,12,771,776,881}}},{267,2,{{70,6,930,935,950},{234,13,1001,1006,1037}}},{314,1,{{74,8,1086,1091,1100},{230,14,1149,1154,1167}}},{347,1,{{160,16,1216,1221,0},{0,0,0,0,0}}}};
static const short feet[18] = {120,121,132,119,118,122,119,124,124,115,124,132,112,116,124,144,147,120};   /* mkguys.c ochar_ground_offsets */
static const struct { short title, n; struct { short names, nn, face, nf; } e[6]; } team[2] = {{351,5,{{352,2,354,2},{356,1,357,1},{358,1,359,1},{360,2,362,2},{364,1,365,1},{0,0,0,0}}},{366,6,{{367,1,368,1},{369,1,370,1},{371,1,372,1},{373,1,374,1},{375,1,376,1},{377,1,378,1}}}};
static const struct { short text, ticks; } thanks[6] = {{379,216},{380,96},{381,352},{382,368},{383,96},{384,288}};
#define P_SYMBOL 385
#define SYMBOLS 10
static const unsigned char symbol_w[10] = {17,17,17,17,17,17,17,17,17,17};
#define S_STEP 0
#define S_BELL 6
#define S_COUNT 7
