/* what the fight and MK3PAUSE share */
#define P248_X 24       /* the menu's place and size on the screen */
#define P248_Y 46
#define P248_W 272
#define P248_H 168
#define P248_WORDS 1280 /* the cels: a letter is eight words */
typedef struct { Menu248 m; u32 dir, phys, two; int drawn, dirty, saved, words; u32 list[P248_WORDS];
  u16 ink[2][16], shade[16]; u32 solid[2][16], nothing[16];      /* colours and plain cels: here, for the program's own variables are cleared at every call */
} Pause248;
