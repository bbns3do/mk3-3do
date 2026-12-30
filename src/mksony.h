/******************************************************************************
 File: mksony.h

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III SONY SPECIFIC STUFF
******************************************************************************/

#ifndef __mk_sony_h__
#define __mk_sony_h__

#include <psxlib.h>

/* fixed point 16.16 union */
typedef union u_pos {
	long	pos;			/* 16.16 position */
	struct {
		short	intpos;		/* integer part (3DO: big-endian order) */
		short	fracpos;	/* fractional position */
	} u;
} POS;

/* joy pad info */
typedef union joypad {
	LONG padvalue;			/* pad p2:p1 */
	struct {
		WORD p2pad;		/* 3DO: big-endian order, padvalue = p2:p1 */
		WORD p1pad;
	} u;
} JOYPAD;

/* y:x pos (integer info) */
typedef union u_xytype {
	long yx;					/* y:x position */
	struct {
		short	xpos;			/* x position */
		short	ypos;			/* y position */
	} u;
} XYTYPE;

/* rgb color info */
typedef struct o_color {
	BYTE red;
	BYTE green;
	BYTE blue;
	WORD rgb;
} COLOR;

/*
 *	DEFINITIONS
 */

#define SONY_PAD_ID 1					/* type of joystick hooked up */

#define MAP_TBL_ENTRIES 16				/* 16 bits for each pad */

#define SCORE_RAM_CNT	22				/* # of sprites needed for the control panel */

#if DEBUG
#define SONY_GRAPH_DEBUG 0 //2				/* set graphics debug mode */
#define SONY_HBLANK 0 //1					/* allow hblank interrupts */
#else
#define SONY_GRAPH_DEBUG 0
#define SONY_HBLANK 0
#endif /* DEBUG */

#define OTSIZE	250								/* size of ording table */

#define OBJPRIM_SIZE 120	/* 3DO: objects are cels; primitives only for the few fallbacks */						/* # of drawing primitives per buffer */

#define BOXPRIM_SIZE 10							/* number of box prim to draw */

#define TEXTURE_MODE 1							/* 0=4 bit, 1=8bit, 2=15 bit */

#define TRANS_RATE 0							/* semi transperency rate */

#define SHADE_TEX 0								/* shading */

/* VRAM Memory Allocation */
#define BUFFER_WIDTH 320						/* width of display buffer */
#define BUFFER_HEIGHT 240						/* height of display buffer */

#define BUF0_X_COORD 0							/* draw buffer 0 x coordinate */
#define BUF0_Y_COORD 0							/* draw buffer 0 y coordinate */

#define BUF1_X_COORD BUFFER_WIDTH				/* draw buffer 1 x coordinate */
#define BUF1_Y_COORD 0							/* draw buffer 1 y coordinate */

#define BACK_TEXTURE_BASE_X 384					/* base x coord of backgrounds */
#define BACK_TEXTURE_BASE_Y 256					/* base y coord of backgrounds */

#define CP_TEXT_X	640							/* control panel texture page start x */
#define CP_TEXT_Y	0							/* control panel texture page start y */

#define OPT_TEXT_X	896							/* option texture page x coord */
#define OPT_TEXT_Y	256							/* option texture page y coord */

#define CLUT_BASE_PAL_X	0						/* base vram CLUT X addr */
#define CLUT_BASE_PAL_Y 240						/* base vram CLUT Y addr */

#define FLOOR_Y 84							/* # of pixels per floor in height */

/* floor goes below control panel stuff, cp art cannot exceed 68 lines */
/* floors cannont go below line 239 */
#define FLR_L_BASE_X	CP_TEXT_X		//640+128
#define FLR_L_BASE_Y	68			//(255-FLOOR_Y)

#define FLR_R_BASE_X	CP_TEXT_X				//(640+128+128)
#define FLR_R_BASE_Y	FLR_L_BASE_Y+FLOOR_Y	//(255-FLOOR_Y)

#define PLYR_1_BASE_X	640+128+1
#define PLYR_1_BASE_Y	0

#define PLYR_2_BASE_X	(640+128+128)+1
#define PLYR_2_BASE_Y	0

#define FONT_15_BASE_X	(640+128)		/* 15 point font vram start x local */
#define FONT_15_BASE_Y	(170)					/* 15 point font vram start y local */

#define LOADING_BASE_X	(640+128+128)		/* loading vram start x local */
#define LOADING_BASE_Y	(170)						/* loading vram start y local */


#define FRAME_WIDTH 1023
#define FRAME_HEIGHT 512

/* screen sizing information */
#define SCRTOP 0
#define SCRBOT (BUFFER_HEIGHT-1)
#define SCRLFT 0
#define SCRRGT (BUFFER_WIDTH-1)

#define SCRNSTX SCRLFT
#define SCRNSTY SCRTOP
#define SCRNENDX SCRRGT
#define SCRNENDY SCRBOT

/* draw buffer primitive */
typedef struct {
	DRAWENV	draw;					/* draw environment */
	DISPENV disp;					/* display environment */
	OTOBJ ot[OTSIZE];				/* ordering table */
	OTOBJ *ot_ptr;					/* ordering table ptr */
	
#ifdef RT156_POOLS
  POLY_FT4 obj_prim[1];
  POLY_FT4 *obj_cold;
#else
  POLY_FT4 obj_prim[OBJPRIM_SIZE];
#endif	/* drawing primitives */
	POLY_FT4 *curr_prim;
	BLK_FILL clear;
	LONG primcnt;

	DR_MODE	dm_score;						/* needed to change tpage during draw */
	SPRT cp[SCORE_RAM_CNT];

	DR_MODE dm_floor;						/* change tpage for floor */
	SPRT floor[2];							/* floor left/right buffers */

	POLY_F4	box_prim[BOXPRIM_SIZE];	/* used to draw box primitives */
	POLY_F4 *box_ptr;

#if DEBUG_GRID
	LINE_F2 lines[22];
#endif
} DB;
POLY_FT4 **rt156_legacy_cold_cursor(DB *);
#ifdef RT156_POOLS
#define rt156_legacy_cursor(d) ((d)->curr_prim==(d)->obj_prim ? &(d)->curr_prim : rt156_legacy_cold_cursor(d))
#else
#define rt156_legacy_cursor(d) (&(d)->curr_prim)
#endif


// context switch register storage 

typedef struct c_reg {
	ADDRESS c_wakeup;
	ADDRESS c_stackptr;
	ADDRESS c_frameptr;
	ADDRESS _ebx;
	ADDRESS _ecx;
	ADDRESS _esi;
	ADDRESS _edi;
	ADDRESS unused[5];				// pad left over from psx version 
} CONTEXT;


/* Player Heap Area */
#define PLAYER_HEAP_SIZE	(RT_HEAP_HALF*2)	/* 3DO: see rt_sys.c */

/*
 *	RAM
 */
__EXTERN__ DB db[2];						/* double buffer environment */
__EXTERN__ DB *cdb;							/* current draw buffer */
__EXTERN__ WORD	bkgd_base_tpage;			/* base texture page for backgrounds */
__EXTERN__ WORD control_floor_tpage;		/* tpage info for control panel texture page & floors */
__EXTERN__ WORD load_tpage;				/* loading message tpage */

__EXTERN__ u_long vbEvent;					/* event # for vblank routine */

__EXTERN__ WORD pad1_map_tbl[MAP_TBL_ENTRIES];			// remap table for joystick 1
__EXTERN__ WORD pad2_map_tbl[MAP_TBL_ENTRIES];			// remap table for joystick 2
__EXTERN__ WORD game_map_tbl[MAP_TBL_ENTRIES];			// table for non fight modes

/* image decomp buffer area */
//WIN95: FIX_REMOVED_EXECESS_HEAPS 
//#define DECOMP_BUFFER_SIZE	(1024*50)			/* # of bytes in image decomp buffer */
#define DECOMP_BUFFER_SIZE	(1024*32)	/* 3DO: fighters are cels; effects decode one image at a time */			/* # of bytes in image decomp buffer */
#ifdef RT157_SCRATCH
LONG *rt157_image_buffer(void);
void rt157_need_image_buffer(void);
void rt157_need_image_room(const unsigned char *);
#define image_dcomp_buffer (rt157_image_buffer())
#else
__EXTERN__ LONG image_dcomp_buffer[DECOMP_BUFFER_SIZE/4];
#endif
//  // holds both image decomp buffers
__EXTERN__ LONG *idcomp_ptr;							   // decomp buffer ptr to next free area
__EXTERN__ LONG *idcomp_base;

extern BYTE *player_heap;	/* 3DO: allocated at boot */ // __attribute__ ((aligned(4)));
extern BYTE *rt_heaps[2];	/* 3DO: rt_sys.c */
#define p1_heap (rt_heaps[0])
#define p2_heap (rt_heaps[1])

/*
 *	PROTOTYPES
 */
void init_sony_system(void);
void mk_vblank_int(void);
void ermac(WORD);
BYTE *uncompress_image(BYTE *src);
WORD joy_remap(WORD,WORD *);
void load_perm_art(void);

/*
 *	MACROS
 */
/* yes & no answers */
#define q_yes return(SYSTEM_CARRY_SET)
#define q_no return(SYSTEM_CARRY_CLR)


#define SET_BLUE(rgb)  ((rgb) & (0x1f<<10))
#define SET_GREEN(rgb)  ((rgb) & (0x1f<<5))
#define SET_RED(rgb)  ((rgb) & 0x1f)

#define GET_BLUE(rgb)  (((rgb) & 0x7c00)>>10)
#define GET_GREEN(rgb)  (((rgb) & 0x3e0)>>5)
#define GET_RED(rgb)  ((rgb) & 0x1f)

#define SET_RGB(r,g,b) (32*32*(b)+32*(g)+(r))

#define DISPLAY_OFF	displayon=0,SetDispMask(0)
#define DISPLAY_ON displayon=1,SetDispMask(1)

#define GET_BYTE(b) *((BYTE*)b)
#define GET_WORD(w) *((WORD*)w)
#define GET_LONG(l) *((LONG*)l)

#define COMPUTE_ADDR(_base,_offset) ((BYTE *)(_base)+(LONG)(_offset))


u_short DLoadTpage(u_long *pix, int tp, int abr, int x, int y, int w, int h);
int DLoadImage(RECT_PSX *rect, u_long *p);

#if DEBUG==0
#define LOADTPAGE(_pix, _tp, _abr, _x, _y, _w, _h) \
	LoadTPage(_pix, _tp, _abr, _x, _y, _w, _h);

#define LOADIMAGE(_rect,_p) \
	LoadImage(_rect,_p)

#else

#define LOADTPAGE(_pix, _tp, _abr, _x, _y, _w, _h) \
		DLoadTPage(_pix, _tp, _abr, _x, _y, _w, _h);

#define LOADIMAGE(_rect,_p) \
	DLoadImage(_rect,_p)

#endif

#endif 	/* __mk_sony_h__ */

