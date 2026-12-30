/* tools/make_vs252.py: picture and sound numbers in VS.BIN, and each big fighter's place (VPIECE: player 1 x, y, player 2 x, y) */
#define P_BACK 0
#define P_LIGHT1 1
#define P_V1 21
#define P_S1 34
#define P_BATTLE 49
#define P_D0 50
#define P_BOX 60
#define P_LOADING 71
#define P_ICON 61
#define S_ZOOM 0
#define S_TUNE 1
#define S_COUNT 2
static const short vs_at[15][4] = {{94, 77, 301, 77}, {94, 79, 301, 79}, {99, 64, 293, 64}, {99, 64, 293, 64}, {99, 72, 293, 72}, {99, 66, 293, 66}, {93, 79, 298, 79}, {85, 83, 304, 83}, {92, 83, 296, 83}, {92, 67, 296, 67}, {92, 71, 296, 71}, {92, 68, 296, 68}, {88, 83, 309, 83}, {96, 83, 300, 83}, {92, 83, 296, 83}};
