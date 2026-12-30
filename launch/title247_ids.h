/* tools/make_title247.py: pages of PAGES.BIN, pictures and sounds of TITLE.BIN */
#define P_TITLE 0
#define P_LEGAL 1
#define P_RAIDEN 2
#define P_RANK 3
#define RANK_Y 40
#define RANK_STEP 19
#define RANK_NAME 60
#define RANK_WINS 155
#define P_KREDITS 4
#define P_STORY0 5
#define P_STORY1 6
#define P_STORY2 7
#define P_STORY3 8
#define P_STORY4 9
#define P_STORY5 10
#define P_STORY6 11
#define P_STORY7 12
#define P_STORY8 13
#define P_STORY9 14
#define P_STONE 15
#define P_PLAIN 16
#define P_BIO0 17
#define P_BIO1 18
#define P_BIO2 19
#define P_BIO3 20
#define P_BIO4 21
#define P_BIO5 22
#define P_BIO6 23
#define P_BIO7 24
#define P_BIO8 25
#define P_BIO9 26
#define P_BIO10 27
#define P_BIO11 28
#define P_BIO12 29
#define P_BIO13 30
#define P_BBNS 31
#define P_INIT1 32
#define P_INIT2 33
#define T_START 0
#define T_QUOTE 1
#define G_WHITE 4
#define G_GOLD 41
static const char g_c[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+";
static const u8 g_w[37] = {13,12,9,13,11,11,11,14,7,10,13,8,14,13,11,11,11,12,10,10,12,11,16,13,10,12,11,11,11,10,10,11,9,10,12,10,10};
#define B_BLACK 78      /* 8 x 8 of one colour: black, white, gold */
#define T_KRED 82       /* and on: the number 1 to 8 on the kredits page */
#define T_SMALL 90      /* A to Z, 0 to 9, and how wide each is */
static const u8 r_w[36] = {9,9,6,9,8,9,9,9,6,8,10,7,11,10,8,9,9,10,8,8,8,8,11,10,8,9,8,9,9,9,8,7,8,8,9,8};
#define T_BIG 126
#define S_NAME 0
#define S_BELL 14
#define S_CURSOR 15
#define S_RUB 16
#define S_COUNT 17
#define WIN_BYTES 245760
#define TUNE_BYTES 1474560
#define OPT_BYTES 1703936
