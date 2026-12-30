/* MK3 3DO port: PSX library surface used by the MK3 source (types + prototypes).
   Types follow the PSX SDK layouts the code was written against; the display
   functions are implemented by the 3DO backend (port/rt). */
#ifndef __psxlib_h__
#define __psxlib_h__
/* MSVC also emitted an out-of-line copy of __inline functions that other
   files call; make them ordinary functions */
#define __inline
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

typedef unsigned char  u_char;
typedef unsigned short u_short;
typedef unsigned int   u_int;
typedef unsigned long  u_long;

/* from the PSX build's mksony.h */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int LONG;
typedef unsigned long ADDRESS;

typedef struct { short x, y, w, h; } RECT;
typedef RECT RECT_PSX;

typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; u_char u0,v0; u_short clut; short w,h; } SPRT;
typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; u_char u0,v0; u_short clut;
                 short x1,y1; u_char u1,v1; u_short tpage; short x2,y2; u_char u2,v2; u_short pad1;
                 short x3,y3; u_char u3,v3; u_short pad2; } POLY_FT4;
typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; short x1,y1; short x2,y2; short x3,y3; } POLY_F4;
typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; short x1,y1; } LINE_F2;
typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; short w,h; } TILE;
typedef struct { u_long tag; u_long code[2]; } DR_MODE;
typedef struct { u_long tag; u_char r0,g0,b0,code; short x0,y0; short w,h; } BLK_FILL;
typedef u_long OTOBJ;
typedef struct { u_char minute, second, sector, track; } CdlLOC;   /* libcd */
typedef struct { CdlLOC pos; u_long size; char name[16]; } CdlFILE;          /* ordering-table entry */
typedef struct { RECT clip; short ofs[2]; RECT tw; u_short tpage; u_char dtd,dfe,isbg,r0,g0,b0; DR_MODE dr_env; } DRAWENV;
typedef struct { RECT disp; RECT screen; u_char isinter,isrgb24,pad0,pad1; } DISPENV;
/* game code is built with natural (MSVC-like) struct packing (-zas1) and the
   3DO side with armcc's default; the prims both sides share must agree */
typedef char psx_chk_sprt[sizeof(SPRT) == 20 ? 1 : -1];
typedef char psx_chk_ft4[sizeof(POLY_FT4) == 40 ? 1 : -1];
typedef char psx_chk_f4[sizeof(POLY_F4) == 24 ? 1 : -1];
typedef char psx_chk_lf2[sizeof(LINE_F2) == 16 ? 1 : -1];
typedef char psx_chk_tile[sizeof(TILE) == 16 ? 1 : -1];
typedef char psx_chk_mode[sizeof(DR_MODE) == 12 ? 1 : -1];
typedef char psx_chk_rect[sizeof(RECT) == 8 ? 1 : -1];

/* primitive helpers (macros in the PSX SDK) */
#define setXYWH(p,_x0,_y0,_w,_h) ((p)->x0=(_x0),(p)->y0=(_y0),(p)->x1=(_x0)+(_w),(p)->y1=(_y0),(p)->x2=(_x0),(p)->y2=(_y0)+(_h),(p)->x3=(_x0)+(_w),(p)->y3=(_y0)+(_h))
#define setXY4(p,_x0,_y0,_x1,_y1,_x2,_y2,_x3,_y3) ((p)->x0=(_x0),(p)->y0=(_y0),(p)->x1=(_x1),(p)->y1=(_y1),(p)->x2=(_x2),(p)->y2=(_y2),(p)->x3=(_x3),(p)->y3=(_y3))
#define setUVWH(p,_u0,_v0,_w,_h) ((p)->u0=(_u0),(p)->v0=(_v0),(p)->u1=(_u0)+(_w),(p)->v1=(_v0),(p)->u2=(_u0),(p)->v2=(_v0)+(_h),(p)->u3=(_u0)+(_w),(p)->v3=(_v0)+(_h))
#define setRGB0(p,_r,_g,_b) ((p)->r0=(_r),(p)->g0=(_g),(p)->b0=(_b))
#define setRECT(r,_x,_y,_w,_h) ((r)->x=(_x),(r)->y=(_y),(r)->w=(_w),(r)->h=(_h))
#define setXY0(p,_x,_y) ((p)->x0=(_x),(p)->y0=(_y))
#define setWH(p,_w,_h) ((p)->w=(_w),(p)->h=(_h))
#define getTPage(tp,abr,x,y) ((((tp)&0x3)<<7)|(((abr)&0x3)<<5)|(((y)&0x100)>>4)|(((x)&0x3ff)>>6)|(((y)&0x200)<<2))
#define getClut(x,y) (((y)<<6)|(((x)>>4)&0x3f))

void SetSemiTrans(void *p, int abe);
void SetShadeTex(void *p, int tge);
void SetPolyF4(POLY_F4 *p);
void SetPolyFT4(POLY_FT4 *p);
void SetSprt(SPRT *p);
void SetTile(TILE *p);
void SetLineF2(LINE_F2 *p);
void AddPrim(void *ot, void *p);
void ClearOTag(u_long *ot, int n);
void DrawOTag(u_long *p);
int  DrawSync(int mode);
int  VSync(int mode);
void SetDrawMode(DR_MODE *p, int dfe, int dtd, int tpage, RECT *tw);
u_short GetTPage(int tp, int abr, int x, int y);
u_short GetClut(int x, int y);
u_short LoadTPage(u_long *pix, int tp, int abr, int x, int y, int w, int h);
u_short LoadClut(u_long *clut, int x, int y);
int  LoadImage(RECT *rect, u_long *p);
int  StoreImage(RECT *rect, u_long *p);
int  MoveImage(RECT *rect, int x, int y);
int  ClearImage(RECT *rect, u_char r, u_char g, u_char b);
DRAWENV *SetDefDrawEnv(DRAWENV *env, int x, int y, int w, int h);
DISPENV *SetDefDispEnv(DISPENV *env, int x, int y, int w, int h);
DRAWENV *PutDrawEnv(DRAWENV *env);
DISPENV *PutDispEnv(DISPENV *env);
void SetDispMask(int mask);
int  ResetGraph(int mode);
void ResetCallback(void);
void PadInit(int mode);
u_long PadRead(int id);
long GetRCnt(long spec);
long SetRCnt(long spec, unsigned short target, long mode);
long StartRCnt(long spec);
#define RCntCNT0 0xf2000000
#define RCntCNT1 0xf2000001
#define RCntCNT2 0xf2000002
#define RCntMdNOINTR 0x2000
#define RCntMdINTR   0x1000
void FlushCache(void);
void EnterCriticalSection(void);
void ExitCriticalSection(void);


/* The Win95 code tells a data offset (or small count/index) from a pointer
   with "value < 0x400000" (Win95 image base).  On the 3DO the program loads
   at 0x70000 and every pointer is at or above it, while offsets stay below
   the largest data file (0x50000); rt_platform_init checks this holds. */
#define RT_ADDR_MIN 0x60000

/* one player heap (PLAYER_HEAP_SIZE/2): the largest character file this port
   loads (KANO\\KANO.BIN, 451736 bytes) plus slack */
#define RT_HEAP_HALF 14336	/* 3DO: character files hold only animation tables and stubs now (pixels in .CEL files) */

/* Win95 frame pacing (mkinit.c): most game ticks in a row left undrawn */
#define RT_MAX_SKIP 5		/* ticks the Win95 pacing may skip drawing in a row (was 3: slow frames then cost game time) */
#define RT_SKIP_WINDOW 100	/* ms behind the clock before the pacing gives up and resets it (Win95: 69) */

/* profiling: where the main loop is (read by the emulator's PC sampler) */
extern volatile unsigned long rt_phase;
extern void rt_phase_mark(int n);	/* rt_gpu.c: sets rt_phase (and times the phases in meter builds) */
#define RT_PHASE(n) rt_phase_mark(n)

#endif
