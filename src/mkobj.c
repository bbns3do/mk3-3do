/******************************************************************************
 File: mkobj.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Object Handler Routines
******************************************************************************/

/* INCLUDES */
#include "../rt/rt_s255.h"
#include "system.h"
#include <stddef.h>
#include "rt_native_combo48.h"
#ifdef RT85_STEADY_FAR
#include "rt_pit65.h"
volatile unsigned long rt85_far[8]={0x53383546};
#endif

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkobj.h"
#ifdef RT168_TILES
extern void *RT168_ANIMS[];
#ifdef RT168_ANIMS2
extern void *RT168_ANIMS2[];
#endif
#endif
#include "mkos.h"
#include "mkgame.h"
#include "mkutil.h"
#include "mkmain.h"
#include "mkinit.h"
#include "mkpal.h"
#include "valloc.h"
#include "emulator.h"


#ifdef RT156_POOLS
#define OBJECT156_HOT 96
static OBJECT object_ram[OBJECT156_HOT];
static OBJECT *object156_overflow;
extern volatile unsigned long rt156[24];
extern void *rt156_alloc(unsigned long);
extern void rt_free(void *,long);
extern void rt_fatal(const char *);
static void object156_release(void)
{
  if(!rt156[6]){rt156[8]++;rt_fatal("object live-count underflow");}
  rt156[6]--;
}
#ifdef RT156_CHECK
static void object156_selftest(void);
#endif
#else
static OBJECT object_ram[NUM_OBJECTS];
#endif		/* object storage ram */

#undef MEM_OBJECTS
#ifdef MEM_OBJECTS // memory objects

static void **obj_mem_list = NULL;
extern void *malloc();

static int free_all_mem_objects(void)
{
OBJECT *obj;

	while((obj = (OBJECT *)obj_mem_list) != NULL)
	{
	 	obj_mem_list = *(void **)obj;
	 	free(obj);
	}
};
static void free_mem_object(OBJECT *obj)
{
void **pobj = (void **)&obj_mem_list;
void **node;

	obj = (OBJECT *)OPTR(obj,-sizeof(void **));	// compensate for list node

	while((node = (void **)(*pobj)) != NULL)
	{
	 	if(obj == node)
		{
			*pobj = *node;
			CallOnBigStack(free,node);
			break;
		}
		pobj = node;
	}
}
static OBJECT *alloc_mem_object()
{
void **obj;

	if((obj = (void **)CallOnBigStack(malloc,
	                                  sizeof(OBJECT)+sizeof(void **))) != NULL)
	{
  		obj[0] = obj_mem_list[0];
		obj_mem_list[0] = (void *)obj;
		obj = OPTR(obj,sizeof(void **));
	}
	return((OBJECT *)obj);
}
#endif // memory objects

void free_all_objects()
{
int loop;
{ extern void rt_text_reset(void); rt_text_reset(); }

#ifdef MEM_OBJECTS
	CallOnBigStack(free_all_mem_objects);
#endif

#ifdef RT156_POOLS
  if(object156_overflow){rt_free(object156_overflow,(NUM_OBJECTS-OBJECT156_HOT)*sizeof(OBJECT));object156_overflow=0;rt156[5]++;}
  rt156[6]=0;obj_free=object_ram;
  for(loop=0;loop<OBJECT156_HOT-1;loop++)object_ram[loop].olink=&object_ram[loop+1];
  object_ram[OBJECT156_HOT-1].olink=0;
#ifdef RT156_CHECK
  object156_selftest();
#endif
#else
	/* setup object ram lists */
	obj_free=object_ram;

	for (loop=0;loop<NUM_OBJECTS-1;loop++)
		object_ram[loop].olink=&object_ram[loop+1];

	object_ram[NUM_OBJECTS-1].olink=NULL;
#endif
}

extern WORD WHITE_p[];
/******************************************************************************
 Function: void object_initialize(void)

 By: David Schwartz

 Date: Aug 23, 1994

 Parameters: None

 Returns: None

 Description:	setup the display lists and variois object stuff and game init stuff
******************************************************************************/
void object_initialize(void)
{
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: start");}
#endif
	Emu.kludgeflags = 0;   // ahh the kludge!

	zero_word_init();				/* initialze all word values */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: words");}
#endif
#ifdef RT205_TESTDIE
	{extern void exit(int);exit(3);}	/* test of the launcher's crash report */
#endif

	zero_long_init();				/* initialze all long values */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: longs");}
#endif

	swtemp1.padvalue=swtemp2.padvalue=0;				/* all previous switches are opened */

	clear_pal();					/* initialize palette mananger */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: clear pal");}
#endif

	f_auto_erase=1;

	background_clear();				/* clear background vars and stuff */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: background clear");}
#endif

	scrntlx=scrntl2x=SCRNSTX;			/* init screen top left */
	scrntly=scrntl2y=SCRNSTY;			/* init screen top left */

	scrnlrx=scrnlr2x=SCRNENDX;			/* init screen bottom right */
	scrnlry=scrnlr2y=SCRNENDY;			/* init screen bottom right */

#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("oi: scrn",(int)(SCORE_P));}
#endif

	/* allocate perm palettes */
	get_fore_pal(SCORE_P);				// palette #2 score
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: pal 1");}
#endif
	get_fore_pal(bpal_black_P);			// palette #3 black
	get_fore_pal(bpal_white_P);			// palette #6 white
	get_fore_pal(WHITE_p);			// palette #6 white
	get_fore_pal(bpal_flash1_P);		// pallete #11 flash palette #1
	get_fore_pal(bpal_flash2_P);		// pallete #12 flash palette #2
	get_fore_pal(bpal_flash3_P);		// pallete #13 flash palette #3
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: pals");}
#endif

	// free any allocated objects that have not yet been freed

    free_all_objects();	
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("oi: free objects");}
#endif
	return;

}

/******************************************************************************
 Function: OBJECT *get_object(void)

 By: David Schwartz

 Date: Aug 1994

 Parameters: None

 Returns: ptr to allocated object
		  NULL - no object available

 Description:	retrieved an object off the free list & zeros out object list, if one is available, otherwise
				returns a NULL value
******************************************************************************/
static void release_object(OBJECT *obj)
// object must not be attached to a list when this is called
{
	{ extern void rt_text_release(OBJECT *); rt_text_release(obj); }
	dealloc_vram_mem(obj->ovcache);

#ifdef MEM_OBJECTS
	// if not within object ram area free dynamicly allocated object
	if(obj < &object_ram[0] || obj >= &object_ram[ArrayCount(object_ram)])
	{
	 	free_mem_object(obj);
		return;
	}
#endif

#ifdef RT156_POOLS
  object156_release();
#endif
	obj->ovcache=VCACHE_FAILED;
	obj->olink=obj_free;		/* insert killed node at the top of the free list */
	obj_free=obj;
}
OBJECT *get_object(void)
{
OBJECT *new_obj;

#ifdef RT156_POOLS
  if(!obj_free && !object156_overflow){
    int i;object156_overflow=(OBJECT*)rt156_alloc((NUM_OBJECTS-OBJECT156_HOT)*sizeof(OBJECT));rt156[4]++;
    for(i=0;i<NUM_OBJECTS-OBJECT156_HOT-1;i++)object156_overflow[i].olink=&object156_overflow[i+1];
    object156_overflow[NUM_OBJECTS-OBJECT156_HOT-1].olink=0;obj_free=object156_overflow;
  }
  if(!obj_free){rt156[8]++;rt_fatal("original 235-object capacity exceeded");}
  rt156[6]++;if(rt156[6]>rt156[7])rt156[7]=rt156[6];
#endif
	if ((new_obj=obj_free)!=NULL)
		obj_free=obj_free->olink;

#ifdef MEM_OBJECTS
	else if((new_obj = alloc_mem_object()) == NULL)
		goto error;
#endif

	memset(new_obj,0,sizeof(OBJECT));			/* clear structure */

		/* vcache object init */
	new_obj->ovcache=VCACHE_FAILED;
	new_obj->oscale.yx=0x01000100;

error:
	return(new_obj);
}

/******************************************************************************
 Function: void insert_object(OBJECT *obj,OBJECT **object_lst)

 By: David Schwartz

 Date: Aug 1994

 Parameters: obj - ptr to object to insert
			 obj_list - ptr to head of list to insert into

 Returns: None

 Description:	This routine will insert an obj into the object list (LINKED LIST)
				The sort criteria is 1)	ozval		2) oypos
******************************************************************************/
void insert_object(OBJECT *obj,OBJECT **obj_list)
{
	OBJECT *cur_obj,*prev_obj;

	cur_obj=(OBJECT *)obj_list;

	do
	{
		prev_obj=cur_obj;
		if ((cur_obj=cur_obj->olink) != NULL)
		{
			 /* sort first come last registered */
			if (obj->ozval > cur_obj->ozval) break;

			if ((obj->ozval == cur_obj->ozval) &&
				(obj->oypos.pos > cur_obj->oypos.pos)) break;
		}
	}
	while(cur_obj != NULL );

	/* insert new node */
	obj->olink=cur_obj;
	prev_obj->olink=obj;

	return;
}

/******************************************************************************
 Function: void zero_word_init(void)

 By: David Schwartz

 Date: Aug 23, 1994

 Parameters: None

 Returns: None

 Description:	sets to zero all words
******************************************************************************/
void zero_word_init(void)
{

	f_novel=f_auto_erase=f_shadows=noflip=0;
	f_skew=skew_y=skew_height=skew_stack=0;
	f_only_t=0;

	return;
}

/******************************************************************************
 Function: void zero_long_init(void)

 By: David Schwartz

 Date: Aug 23, 1994

 Parameters: None

 Returns: None

 Description:	sets to zero or NULL all longs
******************************************************************************/
void zero_long_init(void)
{
	call_every_tick=dlists=NULL;

	scrolly.pos=scrollx.pos=scrollx1.pos=scrollx2.pos=scrollx3.pos=scrollx4.pos=0;
	scrollx5.pos=scrollx6.pos=scrollx7.pos=scrollx8.pos=0;

	worldtly.pos=worldtlx.pos=0;

	skew_dx.pos=0;

	p1_shape=p2_shape=0;
	p1_obj=p2_obj=NULL;
	p1_xvel.pos=p2_xvel.pos=0;

	objlst=objlst2=objlst3=NULL;
	baklst9=baklst8=baklst7=baklst6=baklst5=baklst4=baklst3=baklst2=baklst1=NULL;

	return;
}

/******************************************************************************
 Function: display_object_lists(XYTYPE *world,OBJECT *object_ptr)

 By: David Schwartz

 Date: Sept 1, 1994

 Parameters: world - y:x position of the top left corner
			 object_ptr - ptr to the object lists to display

 Returns: None

 Description:	sets to zero or NULL all longs
******************************************************************************/
extern int kludge_death_count;
extern int kludge_smoke_spear;
extern int kludge_obj;
extern int kludge_obj_pos;
extern OBJECT *spear264_obj[2];extern short spear264_x[2];		/* v264 */
extern int rt_skip_prims;	/* 3DO: rt_gpu.c */
extern void *blood_anims[];
extern OIMGTBL FINFITE1;
extern volatile unsigned long rt50_announce[10];
/* magic, drawable blood visits, hidden visits, successful native blood draws */
volatile unsigned long rt49_blood[4]={0x56343942,0,0,0};
#include "rt_native_effect44.h"
#include "rt_native_sprite46.h"
extern int rt_blood39(u_long *, unsigned long, int, int, int, int, int, int, int, int);
#ifdef RT216_WALK
typedef struct { long x,y,wx,wy; unsigned long mode; void *anims1,*anims2; void *otp; LONG *primcnt; volatile unsigned long *cull; unsigned long pre; } DOL215;
extern OBJECT *dol215_walk(OBJECT *,DOL215 *);
/* the assembly uses these offsets */
typedef char dol216_chk[(offsetof(OBJECT,olink)==0 && offsetof(OBJECT,oxvel)==0x0c && offsetof(OBJECT,oyvel)==0x10 &&
  offsetof(OBJECT,oxpos)==0x14 && offsetof(OBJECT,oypos)==0x18 && offsetof(OBJECT,oflags2)==0x24 &&
  offsetof(OBJECT,header.t_width)==0x2e && offsetof(OBJECT,header.t_height)==0x30 && offsetof(OBJECT,opal)==0x40 &&
  offsetof(OBJECT,oscale)==0x48 && offsetof(OBJECT,oflags)==0x4c && offsetof(OBJECT,osag)==0x50 && offsetof(OBJECT,oheap)==0x54 &&
  sizeof(WORD)==2 && sizeof(LONG)==4 && offsetof(DOL215,pre)==40 && M_NOSCROLL==1 && M_YLOCK==0x1000 && (M_MULTIPART|M_INVISO)==0x22 &&
  M_BOX_POLY==2 && (M_FLIPH|M_FLIPV)==0x30 && PAUSE_OFF==3)?1:-1];
static DOL215 k216;
#ifndef RT168_TILES
int rt168_tile(u_long *ot,const unsigned short *t,int x,int y,int f,int w,int h,int c){return 0;}   /* never called: the walker's tile mode is off */
#endif
#define K216_PRE k216.pre
#else
#define K216_PRE 0
#endif
void display_object_lists(XYTYPE *world,OBJECT *object_ptr)
{
XYTYPE objpos;
P_RAM *pram_ptr;
WORD oflags2;
LONG scx,scy;
#ifdef RT201_PSEL
extern void *psel_anims[];   /* v201 */
#endif
#ifdef RT68_NATIVE_BG
int native_background=object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 ||
    object_ptr==(OBJECT*)&baklst3 || object_ptr==(OBJECT*)&baklst4 ||
    object_ptr==(OBJECT*)&baklst5 || object_ptr==(OBJECT*)&baklst6 || object_ptr==(OBJECT*)&baklst7 ||
    object_ptr==(OBJECT*)&baklst8 || object_ptr==(OBJECT*)&baklst9;
int native_fast_background=native_background && object_ptr!=(OBJECT*)&baklst8 && object_ptr!=(OBJECT*)&baklst9;
#endif
#ifdef RT201_PSEL
  /* v201: the select screen's still picture (list 1) is composed offline */
  if(load_bkgd==BKGD_MK3_PSEL && object_ptr==(OBJECT*)&baklst1) {
    extern int rt127_layer(u_long *,int,int,int);
#ifndef RT202_NO_PLANE   /* test */
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,1,world->u.xpos,world->u.ypos);
#endif
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT168_BRIDGE
  /* v168: the Bridge's three module planes are composed offline; list 4
     (the blowing papers) stays an ordinary object list. */
  if(load_bkgd==BKGD_BRIDGE_MOD && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3)) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:3;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT172_KNOCK
#include "knock179.h"
  /* v172: after the knock-through the Soul Chamber's planes wait on the
     temporary lists until the original deletes them; its bank is gone, so
     they draw nothing (the ceiling blocks on objlst_t still draw). */
  if(load_bkgd==KNOCK_MOD_B && (object_ptr==(OBJECT*)&baklst1_t || object_ptr==(OBJECT*)&baklst2_t ||
     object_ptr==(OBJECT*)&baklst3_t || object_ptr==(OBJECT*)&baklst4_t || object_ptr==(OBJECT*)&baklst5_t ||
     object_ptr==(OBJECT*)&baklst6_t || object_ptr==(OBJECT*)&baklst7_t || object_ptr==(OBJECT*)&baklst8_t)) {
    cdb->ot_ptr++;return;
  }
#endif
#if defined(RT172_TOWER) || defined(RT172_KNOCK)
  /* v172: the Balcony's five module planes (lists 1..5) are composed offline;
     list 8 (the torches) stays an ordinary object list. */
#ifdef RT200_NOWALL
  if(load_bkgd==BKGD_NOWALL_MOD && native_background && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 ||
#else
  if(load_bkgd==BKGD_TOWER_MOD && native_background && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 ||
#endif
     object_ptr==(OBJECT*)&baklst3 || object_ptr==(OBJECT*)&baklst4 || object_ptr==(OBJECT*)&baklst5)) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:object_ptr==(OBJECT*)&baklst4?4:5;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#if defined(RT182_SUBWAY) || defined(RT182_STREET) || defined(RT182_KNOCK)
  /* v182: the Subway's two module planes (lists 5, 7) and the Street's four
     (lists 1, 2, 3, 5) are composed offline; the Subway's gleams, rails,
     lights and train (lists 1-4, 6) and the Street's papers and storm (lists
     4, 6) stay ordinary object lists. */
#ifdef RT182_OBJPLANES
  if(native_background && load_bkgd==BKGD_SUBWAY_MOD && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 ||
     object_ptr==(OBJECT*)&baklst3 || object_ptr==(OBJECT*)&baklst4)) {
    extern int rt182_objplane(int);
    int plane=rt182_objplane(object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:4);
    if(plane){
      extern int rt127_layer(u_long *,int,int,int);
      if(plane>0 && !rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
      cdb->ot_ptr++;return;
    }
  }
#endif
  if(native_background && ((load_bkgd==BKGD_SUBWAY_MOD && (object_ptr==(OBJECT*)&baklst5 || object_ptr==(OBJECT*)&baklst7)) ||
     (load_bkgd==BKGD_STREET_MOD && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3 ||
                                     object_ptr==(OBJECT*)&baklst5)))) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:object_ptr==(OBJECT*)&baklst5?5:7;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#if defined(RT179_BANK) || defined(RT179_ROOF) || defined(RT179_KNOCK)
  /* v179: the Bank's two module planes (lists 1, 2) and the Rooftop's five
     (lists 1, 2, 3, 5, 6) are composed offline; the Rooftop's fire (list 4)
     and storm (list 7) stay ordinary object lists. */
  if(native_background && ((load_bkgd==BKGD_BANK_MOD && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2)) ||
     (load_bkgd==BKGD_ROOF_MOD && (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3 ||
                                   object_ptr==(OBJECT*)&baklst5 || object_ptr==(OBJECT*)&baklst6)))) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:object_ptr==(OBJECT*)&baklst5?5:6;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT199_PORTAL
  /* v199: the Hidden Portal's floor (list 2) and sky (list 3) are composed offline; list 1
     holds the portal's lightning, an ordinary object (a stage tile). */
  if(load_bkgd==BKGD_HIDDEN_MOD && native_background && (object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3)) {
    int plane=object_ptr==(OBJECT*)&baklst2?2:3;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT245_KAHN
  /* v245: so are those of Shao Kahn's Pit. */
  if(load_bkgd==BKGD_MOCKPIT_MOD && native_background &&
     (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3 || object_ptr==(OBJECT*)&baklst4)) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:4;
    extern int rt127_layer(u_long *,int,int,int),rt245_layer(u_long *,int),rt245_scene;
    if(!rt_skip_prims){
      if(!rt245_scene)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
      else if(rt245_scene>0 && plane==4)cdb->primcnt+=rt245_layer(cdb->ot_ptr,world->u.ypos);   /* his fortress, the city (rt/rt_sk245.inc) */
    }
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT198_PIT
  /* v198: the Pit's four module planes (lists 1..4) are composed offline. */
  if(load_bkgd==BKGD_PIT_MOD && native_background &&
     (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3 || object_ptr==(OBJECT*)&baklst4)) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:4;
    extern int rt127_layer(u_long *,int,int,int);
    {extern int rt198_fall,rt198_layer(u_long *,int,int);
     int wx=world->u.xpos,wy=world->u.ypos;
     if(rt198_fall>=2 && plane>=3){extern int rt198_plane_world(int,int *,int *);rt198_plane_world(plane,&wx,&wy);}
     if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,wx,wy);
     if(plane==1 && rt198_fall && !rt_skip_prims)cdb->primcnt+=rt198_layer(cdb->ot_ptr,wx,wy);   /* v198: the rest of the shaft */
     /* v198: in the fall the slabs (list 4) are ordinary objects in front of the far plane */
     if(!(rt198_fall && plane==4)){cdb->ot_ptr++;return;}
    }
  }
#endif
#ifdef RT193_TEMPLE
  /* v193: the Temple's five module pictures (lists 1..5) are composed offline;
     the torches (list 7) and the candles (list 6) are objects drawn from stage tiles. */
  if(load_bkgd==BKGD_TEMPLE_MOD && native_background &&
     (object_ptr==(OBJECT*)&baklst1 || object_ptr==(OBJECT*)&baklst2 || object_ptr==(OBJECT*)&baklst3 ||
      object_ptr==(OBJECT*)&baklst4 || object_ptr==(OBJECT*)&baklst5)) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:
              object_ptr==(OBJECT*)&baklst4?4:5;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT176_BELL
  /* v176: the Bell Tower's seven module planes (lists 1..7) are composed
     offline. Late in the tower-fall fatality (rt176_fall 2) the lists hold
     copies of the tower picture instead and go the ordinary way. */
  if(load_bkgd==BKGD_BELL_MOD && rt176_fall<2 && native_background && object_ptr!=(OBJECT*)&baklst8 && object_ptr!=(OBJECT*)&baklst9) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:
              object_ptr==(OBJECT*)&baklst4?4:object_ptr==(OBJECT*)&baklst5?5:object_ptr==(OBJECT*)&baklst6?6:7;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
#ifdef RT170_SOUL
  /* v170: the Soul Chamber's five module planes (lists 1, 2, 4, 5, 6) are
     composed offline; list 3 (the soul tornado) stays an ordinary object list. */
  if(load_bkgd==BKGD_SOUL_MOD && native_background && object_ptr!=(OBJECT*)&baklst3 && object_ptr!=(OBJECT*)&baklst7 &&
     object_ptr!=(OBJECT*)&baklst8 && object_ptr!=(OBJECT*)&baklst9) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst4?4:object_ptr==(OBJECT*)&baklst5?5:6;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }
#endif
  if(load_bkgd==BKGD_GRAVE_MOD && native_fast_background) {
    int plane=object_ptr==(OBJECT*)&baklst1?1:object_ptr==(OBJECT*)&baklst2?2:object_ptr==(OBJECT*)&baklst3?3:
      object_ptr==(OBJECT*)&baklst4?4:object_ptr==(OBJECT*)&baklst5?5:object_ptr==(OBJECT*)&baklst6?6:7;
    extern int rt127_layer(u_long *,int,int,int);
    if(!rt_skip_prims)cdb->primcnt+=rt127_layer(cdb->ot_ptr,plane,world->u.xpos,world->u.ypos);
    cdb->ot_ptr++;return;
  }



#ifdef RT85_STEADY_FAR
    /* Preserve horizontal parallax; keep only the far layer out of impact shake. */
    {XYTYPE steady_world;
#ifdef RT198_PIT
    extern int rt198_fall;
#else
#define rt198_fall 0
#endif
    if(object_ptr==(OBJECT*)&baklst4 && load_bkgd==BKGD_PIT_MOD && !rt65_fatal && !rt198_fall) {
      steady_world=*world;steady_world.u.ypos=ceiling_y;
      rt85_far[1]++;if(world->u.ypos!=ceiling_y)rt85_far[2]++;
      rt85_far[3]=(unsigned long)(long)world->u.ypos;rt85_far[4]=(unsigned long)(long)ceiling_y;
      rt85_far[5]=(unsigned long)(long)world->u.xpos;world=&steady_world;
    } else if(object_ptr==(OBJECT*)&baklst4 && rt65_fatal)rt85_far[6]++;
#endif
#ifdef RT182_PROBE
	{extern volatile unsigned long rt182_len[];extern OBJECT *baklst1,*baklst2,*baklst3,*baklst4,*baklst6,*objlst;OBJECT *q=object_ptr;int n=0;
	 int li=q==(OBJECT*)&baklst1?1:q==(OBJECT*)&baklst2?2:q==(OBJECT*)&baklst3?3:q==(OBJECT*)&baklst4?4:q==(OBJECT*)&baklst6?6:q==(OBJECT*)&objlst?8:0;
	 while(q->olink && n<5000){q=q->olink;n++;}
	 if(rt182_len[li]<(unsigned long)n)rt182_len[li]=n;}
#endif
#ifdef RT216_WALK
	/* v216: velocities, scroll, the visible-band test and (native lists) the cull and
	   stage tiles are done in rt/rt_walk215.s; it hands back only objects that need C */
	{ extern volatile unsigned long rt122[];
	  k216.wx=world->u.xpos;k216.wy=world->u.ypos;
	  k216.mode=((!f_novel && (f_pause<PAUSE_OFF || f_pause==PAUSE_P1_INIT || f_pause==PAUSE_P2_INIT))?1:0)|(rt_skip_prims?2:0);
#if defined(RT68_NATIVE_BG) && !defined(RT201_PSEL) && !defined(RT72_VERIFY)
	  if(native_background){
	    k216.mode|=4;
#ifdef RT168_TILES
#ifdef RT75_FAST
	    if(!(load_bkgd==BKGD_GRAVE_MOD && native_fast_background))
#endif
	      k216.mode|=8;
#ifdef RT168_ANIMS2
	    k216.anims1=(void *)RT168_ANIMS;k216.anims2=(void *)RT168_ANIMS2;
#else
	    k216.anims1=k216.anims2=(void *)RT168_ANIMS;
#endif
#endif
	  }
#endif
	  k216.otp=(void *)&cdb->ot_ptr;k216.primcnt=&cdb->primcnt;k216.cull=&rt122[14];k216.pre=0;
	}
	while ((object_ptr=dol215_walk(object_ptr,&k216))!=NULL)
	{
		oflags2=object_ptr->oflags2;
		objpos.u.xpos=(short)k216.x;
		objpos.u.ypos=(short)k216.y;
		{
#else
	while (object_ptr->olink !=NULL)
	{
		object_ptr=object_ptr->olink;

		oflags2=object_ptr->oflags2;

		/* add velocities */
		if (!f_novel && (f_pause<PAUSE_OFF || f_pause==PAUSE_P1_INIT || f_pause==PAUSE_P2_INIT))
		{
			object_ptr->oxpos.pos+=object_ptr->oxvel.pos;
			object_ptr->oypos.pos+=object_ptr->oyvel.pos;
		}

		/* set object position */
		objpos.u.xpos=object_ptr->oxpos.u.intpos;
		objpos.u.ypos=object_ptr->oypos.u.intpos;

		/* scroll object */
		if (!(oflags2 & M_NOSCROLL))
		{
			objpos.u.xpos -=world->u.xpos;
			objpos.u.ypos -=world->u.ypos;
		}
		else
		{
			if ((oflags2 & M_YLOCK))
				objpos.u.ypos -=world->u.ypos;
		}

		if ( objpos.u.ypos>-250 && objpos.u.ypos<512 && !rt_skip_prims )	/* 3DO: no prims for a tick that will not be drawn */
#endif
		{
#ifdef RT201_PSEL
            /* v202: a printed letter (font page, not scaled, flipped or hidden) goes straight to the
               text runs: the select screen has about 85 of them */
            if((object_ptr->header.tpage&0x19f)==0x8c && !(oflags2&(M_MULTIPART|M_INVISO)) && !(object_ptr->oflags&(M_BOX_POLY|M_FLIPH|M_FLIPV)) &&
               object_ptr->oscale.u.xpos==0x100 && object_ptr->oscale.u.ypos==0x100) {
              extern int rt202_glyph(u_long *,int,int,int,int,int,int,int,int);
              if(rt202_glyph(cdb->ot_ptr,object_ptr->header.tpage,object_ptr->opal,object_ptr->header.t_xoffset,object_ptr->header.t_yoffset,
                   object_ptr->header.t_width,object_ptr->header.t_height,objpos.u.xpos,objpos.u.ypos)) {cdb->primcnt++;continue;}
            }
#endif

#ifdef RT68_NATIVE_BG
            if(native_background && !(oflags2&(M_MULTIPART|M_INVISO)) &&
               !(object_ptr->oflags&M_BOX_POLY) &&
               object_ptr->oscale.u.xpos==0x100 && object_ptr->oscale.u.ypos==0x100) {
              /* Cull before a full cache probe for never-visible stage blocks. */
              if(!(K216_PRE&1) && (objpos.u.xpos>=320 || objpos.u.ypos>=240 ||
                 objpos.u.xpos+object_ptr->header.t_width<=0 || objpos.u.ypos+object_ptr->header.t_height<=0)) {
                extern volatile unsigned long rt122[];rt122[14]++;
                cdb->primcnt++;continue;
              }

#ifdef RT75_FAST
              if(load_bkgd==BKGD_GRAVE_MOD && native_fast_background) {
                extern int rt75_try(u_long *,const void *,int,int);
#ifdef RT72_VERIFY
                extern void rt75_verify_key(const void *,int,int,int,int,int,int,int);
                rt75_verify_key(object_ptr,(object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,
                  object_ptr->header.t_xoffset,object_ptr->header.t_yoffset,
                  object_ptr->header.t_width,object_ptr->header.t_height,
                  object_ptr->header.tpage,object_ptr->opal);
#endif
                if(rt75_try(cdb->ot_ptr,object_ptr,objpos.u.xpos,objpos.u.ypos)){cdb->primcnt++;continue;}
              }
#endif
#ifdef RT168_TILES
#ifdef RT168_ANIMS2
              if(!(K216_PRE&2) && (object_ptr->oheap==(void *)RT168_ANIMS || object_ptr->oheap==(void *)RT168_ANIMS2)) {
#else
              if(!(K216_PRE&2) && object_ptr->oheap==(void *)RT168_ANIMS) {
#endif
                extern int rt168_tile(u_long *,const unsigned short *,int,int,int,int,int,int);
                if(rt168_tile(cdb->ot_ptr,(const unsigned short *)((unsigned long)object_ptr->oheap+(unsigned long)object_ptr->osag),
                    objpos.u.xpos,objpos.u.ypos,(object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,
                    object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal)) {
                  cdb->primcnt++;continue;
                }
              }
#endif
              {
#ifdef RT72_STAGE
              extern int rt_stage72(u_long *,const void *,int,int,int,int,int,int,int,int,int);
              if(rt_stage72(cdb->ot_ptr,object_ptr,objpos.u.xpos,objpos.u.ypos,
#else
              extern int rt_stage68(u_long *,int,int,int,int,int,int,int,int,int);
              if(rt_stage68(cdb->ot_ptr,objpos.u.xpos,objpos.u.ypos,
#endif
                  (object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,
                  object_ptr->header.t_xoffset,object_ptr->header.t_yoffset,
                  object_ptr->header.t_width,object_ptr->header.t_height,
                  object_ptr->header.tpage,object_ptr->opal)) {
                cdb->primcnt++;continue;
              }
              }
            }
#endif
#if (defined(RT172_KNOCK) || defined(RT176_BELL) || defined(RT198_PIT) || defined(RT201_PSEL)) && defined(RT168_TILES)
            /* v172: the knock-through's ceiling blocks and broken pieces ride
               on objlst/objlst_t; their images are stage tiles too (v176: so
               do the Bell Tower's spikes; v198: and the Pit's saws). */
#ifndef RT168_ANIMS2
#define RT168_ANIMS2 RT168_ANIMS
#endif
#ifdef RT201_PSEL
            /* v201: and the character select screen's mugshots, cursor and coin */
#define RT201_PSEL_HEAP(h) ((h)==(void *)psel_anims)
#else
#define RT201_PSEL_HEAP(h) 0
#endif
            if(!native_background && (object_ptr->oheap==(void *)RT168_ANIMS || object_ptr->oheap==(void *)RT168_ANIMS2 || RT201_PSEL_HEAP(object_ptr->oheap)) &&
               !(oflags2&(M_MULTIPART|M_INVISO)) && !(object_ptr->oflags&M_BOX_POLY) &&
               object_ptr->oscale.u.xpos==0x100 && object_ptr->oscale.u.ypos==0x100) {
              extern int rt168_tile(u_long *,const unsigned short *,int,int,int,int,int,int);
              if(rt168_tile(cdb->ot_ptr,(const unsigned short *)((unsigned long)object_ptr->oheap+(unsigned long)object_ptr->osag),
                  objpos.u.xpos,objpos.u.ypos,(object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,
                  object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal)) {
                cdb->primcnt++;continue;
              }
            }
#if defined(RT201_PSEL) && defined(RT201_TEXT_PROBE)
            {extern void *rt201_heap;extern unsigned long rt201_sag;extern int rt201_list;rt201_heap=object_ptr->oheap;rt201_sag=(unsigned long)object_ptr->osag;
             rt201_list=object_ptr==(OBJECT*)&objlst?0:object_ptr==(OBJECT*)&objlst2?2:object_ptr==(OBJECT*)&baklst1?11:object_ptr==(OBJECT*)&baklst2?12:99;}
            if(RT201_PSEL_HEAP(object_ptr->oheap)){extern void rt_debug(const char *,...);static int n201;
              if(n201++<6)rt_debug("psel legacy sag%lx %dx%d f%x s%x",(unsigned long)object_ptr->osag,object_ptr->header.t_width,object_ptr->header.t_height,
                (int)(oflags2&(M_MULTIPART|M_INVISO))|(object_ptr->oflags&M_BOX_POLY),(int)object_ptr->oscale.u.xpos);}
#endif
#endif
            /* Positions/velocities above and all game objects remain intact.
               Only blood display submission is suppressed by the diagnostic. */
            if(object_ptr->oheap==(void *)blood_anims)
              {
                rt49_blood[1]++;
#ifdef RT49_HIDE_BLOOD
                rt49_blood[2]++;
                cdb->primcnt++; continue;
#endif
              }
#ifdef RT90_BLOOD
            if(object_ptr->oheap==(void *)blood_anims && !(oflags2&(M_MULTIPART|M_INVISO)) &&
               !(object_ptr->oflags&M_BOX_POLY) && object_ptr->oscale.u.xpos==0x100 && object_ptr->oscale.u.ypos==0x100) {
#ifdef RT210_BLOOD
              { extern int rt210_blood(u_long *,unsigned long,unsigned long,unsigned long,unsigned long);
                if(rt210_blood(cdb->ot_ptr,(unsigned long)object_ptr->oimg-(unsigned long)blood_anims,
                   ((unsigned long)(unsigned short)objpos.u.xpos<<16)|(unsigned short)objpos.u.ypos,
                   (unsigned long)(unsigned short)object_ptr->opal|((unsigned long)((object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4)<<16),
                   ((unsigned long)object_ptr->header.t_width<<16)|(unsigned short)object_ptr->header.t_height))
                  {rt49_blood[3]++;cdb->primcnt++;continue;}
              }
#endif
              if(rt_blood39(cdb->ot_ptr,(unsigned long)object_ptr->oimg-(unsigned long)blood_anims,
                 objpos.u.xpos,objpos.u.ypos,object_ptr->header.t_width,object_ptr->header.t_height,
                 (object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal)) {
                rt49_blood[3]++;cdb->primcnt++;continue;
              }
            }
#endif
            /* Preserve the FIGHT effect process, object and scale animation. */
            if(object_ptr->oheap==(void *)fight_fx_anims && object_ptr->oimg==(void *)&FINFITE1)
              {
                rt50_announce[5]++;
#ifdef RT50_HIDE_ANNOUNCE
                rt50_announce[6]++;cdb->primcnt++;continue;
#endif
              }
            if(object_ptr->oid==OID_COMBO_MSG && !(oflags2 & (M_MULTIPART|M_INVISO)) &&
               rt_combo48_draw(cdb->ot_ptr,object_ptr,objpos.u.xpos,objpos.u.ypos,
                   object_ptr->oscale.u.xpos,object_ptr->oscale.u.ypos,
                   (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
                   object_ptr->header.t_xoffset,object_ptr->header.t_yoffset,
                   object_ptr->header.t_width,object_ptr->header.t_height,
                   object_ptr->header.tpage,object_ptr->opal,object_ptr->osag))
              { cdb->primcnt++; continue; }
			{ extern int rt_text_draw(OBJECT *,u_long *,int,int);
 if(object_ptr->stringid && rt_text_draw(object_ptr,cdb->ot_ptr,objpos.u.xpos,objpos.u.ypos)) { cdb->primcnt++; continue; } }
			/* multi object code check */
			if (oflags2 & M_MULTIPART)
			{
/*****************************
 * MULTI PART OBJECT
 *****************************/
				if (!(oflags2 & M_INVISO))
				{
					pram_ptr=(P_RAM *)object_ptr->oimg;
#if !MULTI_OFF
					while (pram_ptr->prsagptr != 0)
					{
#endif
						/* add object to OT */
						#ifndef RT163_NATIVE_SUBMIT
SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
#endif

						if (object_ptr->oscale.u.xpos==0x0100)
							scx=object_ptr->header.t_width;
						else scx=(object_ptr->header.t_width<<8)/object_ptr->oscale.u.xpos;

						if (object_ptr->oscale.u.ypos==0x0100)
							scy=object_ptr->header.t_height;
						else scy=(object_ptr->header.t_height<<8)/object_ptr->oscale.u.ypos;

						{ extern int rt_obj(u_long *ot, int x, int y, int scx, int scy, int flip, int u, int v, int w, int h, int tpage, int clut, const void *img);	/* 3DO */
#ifdef RT198_PIT
                          /* v198: the mulch's blood bursts are one-part images drawn from stage tiles */
                          if(object_ptr->ovcache==VCACHE_NATIVE && object_ptr->oheap==(void *)RT168_ANIMS) {
                            extern int rt168_tile(u_long *,const unsigned short *,int,int,int,int,int,int);
                            if(rt168_tile(cdb->ot_ptr,(const unsigned short *)pram_ptr->prsagptr,
                                objpos.u.xpos-pram_ptr->prpos.u.xpos,objpos.u.ypos-pram_ptr->prpos.u.ypos,
                                (object_ptr->oflags&(M_FLIPH|M_FLIPV))>>4,object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal))
                              { cdb->primcnt++; continue; }
                          }
#endif
#ifdef RT46_NATIVE_SPRITES
                          if(object_ptr->ovcache==VCACHE_CEL46)
                          {
                            int spx=objpos.u.xpos-pram_ptr->prpos.u.xpos;
                            /* v228: Smoke's spear in flight: only the part in front of his chest */
                            if(object_ptr->header.t_width==250 && object_ptr->header.t_height==15 && (object_ptr==spear264_obj[0] || object_ptr==spear264_obj[1]))
                            {
                              int ch=spear264_x[object_ptr!=spear264_obj[0]]-world->u.xpos;
                              if(!(object_ptr->oflags & M_FLIPH)) { if(ch>spx) { scx-=ch-spx; spx=ch; } }
                              else if(spx+scx>ch) scx=ch-spx;
                              if(scx<=0) continue;
                            }
                            if(rt_sprite46_draw(cdb->ot_ptr,(const void*)pram_ptr->prsagptr,
                                spx,objpos.u.ypos-pram_ptr->prpos.u.ypos,scx,scy,
                                (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
                                object_ptr->header.t_width==250?scx:object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal))
                              { cdb->primcnt++; continue; }
                            S255(rt46_sprite[3]++);
                            object_ptr->ovcache=alloc_vram_sprite46_legacy((void*)pram_ptr->prsagptr,&object_ptr->header);
                          }
                          else if(object_ptr->header.t_width==250 && object_ptr->header.t_height==15) continue;	/* v264: the spear on the tick it is given back */
#endif
						  if (rt_obj(cdb->ot_ptr, objpos.u.xpos-pram_ptr->prpos.u.xpos, objpos.u.ypos-pram_ptr->prpos.u.ypos, scx, scy,
						             (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
						             object_ptr->header.t_xoffset, object_ptr->header.t_yoffset, object_ptr->header.t_width, object_ptr->header.t_height,
						             object_ptr->header.tpage, object_ptr->opal, (const void *)pram_ptr->prsagptr)) { cdb->primcnt++; continue; } }

						#ifdef RT163_NATIVE_SUBMIT
                      /* Native CELs need no compatibility primitive. */
                      SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
#endif
                      switch ((object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4)
						{
							case 0:		// no flip
								setXY4((*rt156_legacy_cursor(cdb)), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos+scy), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos)+scy);
								break;
							case 1:		// H flip
								setXY4((*rt156_legacy_cursor(cdb)), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos)+scy, \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos+scy));
								break;
							case 2:		// V flip
								setXY4((*rt156_legacy_cursor(cdb)), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos)+scy, \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos+scy), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos));
								break;
							case 3: // H & V flip
								setXY4((*rt156_legacy_cursor(cdb)), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos+scy), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos)+scy, \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos),(objpos.u.ypos-pram_ptr->prpos.u.ypos), \
									(objpos.u.xpos-pram_ptr->prpos.u.xpos)+scx,(objpos.u.ypos-pram_ptr->prpos.u.ypos));
								break;
						}

						SetUVWH((*rt156_legacy_cursor(cdb)),object_ptr->header.t_xoffset,	\
								object_ptr->header.t_yoffset, \
								object_ptr->header.t_width, \
								object_ptr->header.t_height);


//WIN95: VERY CHEEZY HACK TO GET SMOKE SPEAR TO WORK!!!
if ( kludge_smoke_spear )
{
	if ( kludge_obj == (int)object_ptr )
	{
		if ( --kludge_death_count <= 0 )
		{
			kludge_death_count = 0;
			kludge_smoke_spear = 0;
			kludge_obj;
		}

		if ( ((object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4) == 0 )
		{
			(*rt156_legacy_cursor(cdb))->x0  = kludge_obj_pos - world->u.xpos;
			(*rt156_legacy_cursor(cdb))->u0 += kludge_obj_pos - world->u.xpos;
		}
		else
		{
			(*rt156_legacy_cursor(cdb))->x0  = kludge_obj_pos - world->u.xpos;
			(*rt156_legacy_cursor(cdb))->u0 += 320 - (kludge_obj_pos - world->u.xpos);
		}
	}
}
						(*rt156_legacy_cursor(cdb))->clut=object_ptr->opal;
						(*rt156_legacy_cursor(cdb))->tpage=object_ptr->header.tpage;

						cdb->primcnt++;

				   		AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
						(*rt156_legacy_cursor(cdb))++;						/* next prim */
#if !MULTI_OFF
						pram_ptr++;								/* next part of multipart image */
					}
#endif
				}
			}
			else
			{
				if (object_ptr->oflags & M_BOX_POLY)
				{

					/* this is a complete hack to get colors, dont ask why just fix in update */
					if ( object_ptr->header.t_xoffset & 0x1f )
					{
						SetSemiTrans(cdb->box_ptr,0);
						setRGB0(cdb->box_ptr,0x80|object_ptr->header.t_xoffset,object_ptr->header.t_yoffset,object_ptr->header.t_width);
					}
					else
					{
						SetSemiTrans(cdb->box_ptr,1);
						setRGB0(cdb->box_ptr,0x80|object_ptr->header.t_xoffset,0x80|object_ptr->header.t_yoffset,object_ptr->header.t_width);
					}

					setXYWH(cdb->box_ptr,objpos.u.xpos,objpos.u.ypos,object_ptr->osize.u.xpos,object_ptr->osize.u.ypos);
					cdb->primcnt++;
					AddPrim(cdb->ot_ptr,cdb->box_ptr);
					cdb->box_ptr++;
				}
				else
				{
/*****************************
 * SINGLE PART OBJECT
 *****************************/
					/* on screen check */

					/* add object to OT */
					#ifndef RT163_NATIVE_SUBMIT
SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
#endif

					if (object_ptr->oscale.u.xpos==0x0100)
						scx=object_ptr->header.t_width;
					else scx=(object_ptr->header.t_width<<8)/object_ptr->oscale.u.xpos;

					if (object_ptr->oscale.u.ypos==0x0100)
						scy=object_ptr->header.t_height;
					else scy=(object_ptr->header.t_height<<8)/object_ptr->oscale.u.ypos;

					{ extern int rt_obj(u_long *ot, int x, int y, int scx, int scy, int flip, int u, int v, int w, int h, int tpage, int clut, const void *img);	/* 3DO */
					  int blood = object_ptr->oheap == (void *)blood_anims;
                      int effect = 0;
                      int cel46_fallback=0;
#ifdef RT44_NATIVE_EFFECTS
                      const void *effect_image=(const void *)((unsigned long)object_ptr->oheap+(unsigned long)object_ptr->osag);
#endif
#ifdef RT46_NATIVE_SPRITES
                      if(object_ptr->ovcache==VCACHE_CEL46)
                      {
                        const void *image=(const void*)((unsigned long)object_ptr->oheap+(unsigned long)object_ptr->osag);
#ifdef RT201_FIGHT
                        if(object_ptr->oid==OID_R1)   /* v252: a kombat kode's message (mkr1.c msg252) */
                        { extern void rt252_msg_draw(u_long *,int,int);rt252_msg_draw(cdb->ot_ptr,objpos.u.xpos,objpos.u.ypos);cdb->primcnt++; continue; }
#endif
#ifdef RT225_ROSTER
                        if(object_ptr->oid==OID_RING228)   /* v236: all of Smoke's rings (mkfx.c rt228_smoker) */
                        {
                          extern int rt236_rings(u_long *,int,int,int,int);extern OBJECT *rt236_anchor[2];
                          rt236_rings(cdb->ot_ptr,object_ptr==rt236_anchor[1],objpos.u.xpos-object_ptr->oxpos.u.intpos,
                            objpos.u.ypos-object_ptr->oypos.u.intpos,object_ptr->opal);
                          cdb->primcnt++; continue;
                        }
#endif
                        if(rt_sprite46_draw(cdb->ot_ptr,image,objpos.u.xpos,objpos.u.ypos,scx,scy,
                            (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
                            object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal))
                          { cdb->primcnt++; continue; }
                        S255(rt46_sprite[3]++); cel46_fallback=1;
                        object_ptr->ovcache=alloc_vram_sprite46_legacy((void*)image,&object_ptr->header);
                      }
#endif
#ifdef RT44_NATIVE_EFFECTS
                      if(object_ptr->oheap==(void *)fight_fx_anims)
                        effect=rt_effect44_source(effect_image,object_ptr->header.t_width,object_ptr->header.t_height);
                      if(effect && rt_effect44_draw(cdb->ot_ptr,effect_image,
                          objpos.u.xpos,objpos.u.ypos,scx,scy,
                          (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
                          object_ptr->header.t_width,object_ptr->header.t_height,object_ptr->opal))
                        { cdb->primcnt++; continue; }
#endif
					  if (blood && rt_blood39(cdb->ot_ptr,
					      (unsigned long)object_ptr->oimg - (unsigned long)blood_anims,
					      objpos.u.xpos, objpos.u.ypos, scx, scy,
					      (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
					      object_ptr->header.t_width, object_ptr->header.t_height, object_ptr->opal))
					    { rt49_blood[3]++; cdb->primcnt++; continue; }
                      /* Allocate a legacy texture only when native submission fails. */
                      if ((blood || effect) && object_ptr->ovcache==VCACHE_NATIVE)
                      {
                        extern volatile unsigned long rt41_stats[7];
                        void *pixels=(void *)((unsigned long)object_ptr->oheap+(unsigned long)object_ptr->osag);
                        if(blood) rt41_stats[4]++;
#ifdef RT44_NATIVE_EFFECTS
                        else rt44_effects[3]++;
#endif
                        object_ptr->ovcache=alloc_vram_legacy(pixels,&object_ptr->header,VCACHE_FAILED);
                      }
					  if (rt_obj(cdb->ot_ptr, objpos.u.xpos, objpos.u.ypos, scx, scy, (object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4,
					             object_ptr->header.t_xoffset, object_ptr->header.t_yoffset, object_ptr->header.t_width, object_ptr->header.t_height,
					             object_ptr->header.tpage, object_ptr->opal, (blood || effect || cel46_fallback) ? 0 : object_ptr->osag)) { cdb->primcnt++; continue; } }

					#ifdef RT163_NATIVE_SUBMIT
                      /* Native CELs need no compatibility primitive. */
                      SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
#endif
                      switch ((object_ptr->oflags & (M_FLIPH+M_FLIPV))>>4)
					{
						case 0:		// no flip
							setXY4((*rt156_legacy_cursor(cdb)), \
								objpos.u.xpos,objpos.u.ypos, \
								objpos.u.xpos+scx,objpos.u.ypos, \
								objpos.u.xpos,objpos.u.ypos+scy, \
								objpos.u.xpos+scx,objpos.u.ypos+scy);
							break;
						case 1:		// H flip
							setXY4((*rt156_legacy_cursor(cdb)), \
								objpos.u.xpos+scx,objpos.u.ypos, \
								objpos.u.xpos,objpos.u.ypos, \
								objpos.u.xpos+scx,objpos.u.ypos+scy, \
								objpos.u.xpos,objpos.u.ypos+scy);
							break;
						case 2: // V flip
							setXY4((*rt156_legacy_cursor(cdb)), \
								objpos.u.xpos,objpos.u.ypos+scy, \
								objpos.u.xpos+scx,objpos.u.ypos+scy, \
								objpos.u.xpos,objpos.u.ypos, \
								objpos.u.xpos+scx,objpos.u.ypos);
							break;
						case 3:		// H & V flip
							setXY4((*rt156_legacy_cursor(cdb)), \
								objpos.u.xpos+scx,objpos.u.ypos+scy, \
								objpos.u.xpos,objpos.u.ypos+scy, \
								objpos.u.xpos+scx,objpos.u.ypos, \
								objpos.u.xpos,objpos.u.ypos);
							break;
					}

					SetUVWH((*rt156_legacy_cursor(cdb)),object_ptr->header.t_xoffset,	\
							object_ptr->header.t_yoffset, \
							object_ptr->header.t_width, \
							object_ptr->header.t_height);

					(*rt156_legacy_cursor(cdb))->clut=object_ptr->opal;
					(*rt156_legacy_cursor(cdb))->tpage=object_ptr->header.tpage;

					cdb->primcnt++;
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));

					(*rt156_legacy_cursor(cdb))++;						/* next primitive */
				}
			}
		}
#ifdef RT216_WALK
		}
#endif
	}
	cdb->ot_ptr++;								/* next priority level */
#ifdef RT85_STEADY_FAR
    }
#endif
	return;
}

/******************************************************************************
 Function: del_loop(OBJECT *kill_obj,OBJECT **olist)

 By: David Schwartz

 Date: Oct 1994

 Parameters: kill_obj - object to kill
			 olist - object list to delete from

 Returns: None

 Description:	 Remove an object from the foreground list, if object does not
				 exist then fatal error
******************************************************************************/
void del_loop(OBJECT *kill_obj,OBJECT **olist)
{
	OBJECT *obj_ptr;

	/* vcache system */
	{ extern void rt_text_release(OBJECT *); rt_text_release(kill_obj); }
	dealloc_vram_mem(kill_obj->ovcache);

	/* delete object */
	obj_ptr=(OBJECT *)olist;

	while (obj_ptr->olink != NULL)
	{
		if (kill_obj==obj_ptr->olink)
		{
			obj_ptr->olink=kill_obj->olink;		/* unlink kill node from active */

#ifdef RT156_POOLS
      object156_release();
#endif
			kill_obj->olink=obj_free;		/* insert killed node at the top of the free list */
			obj_free=kill_obj;

#if DEBUG
	objcnt--;
#endif

			return;
		}

		obj_ptr=obj_ptr->olink;			/* next object */
	}

	ermac(14);

	return;
}
void delete_string(int stringid,OBJECT **olist)
{
OBJECT *obj_ptr;
OBJECT *obj_prev;

	if(stringid == 0)
		return;

	/* delete object */
	obj_ptr=(OBJECT *)olist;

	while (obj_ptr->olink != NULL)
	{
		obj_prev=obj_ptr;
		obj_ptr=obj_ptr->olink;

		if(stringid==obj_ptr->stringid)
		{
			obj_prev->olink=obj_ptr->olink;
			release_object(obj_ptr);
			obj_ptr=obj_prev;
		}
	}
	return;
}

/******************************************************************************
 Function: void kilgen(WORD id,WORD mask,OBJECT **olist)

 By: David Schwartz

 Date: Oct 1994

 Parameters: id - id of objects to kill
			 mask -  mask of objects to kill
			 olist - object list to delete from

 Returns: None

 Description:	 Remove any objects of a certain id and mask
******************************************************************************/
void kilgen(WORD id,WORD mask,OBJECT **olist)
{
	OBJECT *obj_ptr;
	OBJECT *obj_prev;

	id &=mask;

	/* delete object */
	obj_ptr=(OBJECT *)olist;

	while (obj_ptr->olink != NULL)
	{
		obj_prev=obj_ptr;
		obj_ptr=obj_ptr->olink;

		if (id==(obj_ptr->oid & mask))
		{
			obj_prev->olink=obj_ptr->olink;
			release_object(obj_ptr);
	  		obj_ptr=obj_prev;
		}
	}
	return;
}

/******************************************************************************
 Function: void gravity_n_bounds(OBJECT *obj,short left,short right)

 By: David Schwartz

 Date: Oct 1994

 Parameters: obj - object to check
			 left - left edge of world
			 right - right edge of world

 Returns: None

 Description:	This routine will bounds check a fighter and use gravity if set
******************************************************************************/
void gravity_n_bounds(OBJECT *obj,short left,short right)
{
	if (obj->oxpos.u.intpos<=left && (obj->oflags2 & M_NOEDGE)==0)
	{
		/* out bounds left side */
		obj->oxpos.u.intpos=left;				// set to left edge

		if (obj->oxvel.pos<0)					// if moving left then stop
			obj->oxvel.pos=0;
	}
	else if (obj->oxpos.u.intpos>=right && (obj->oflags2 & M_NOEDGE)==0)		// kib4
	{
		/* kib6, out bounds right side */
		obj->oxpos.u.intpos=right;				// set to right edge

		if (obj->oxvel.pos>0)					// if moving right then stop
			obj->oxvel.pos=0;
	}

	/* kib7, gravity check */
	obj->oyvel.pos+=obj->ograv.pos;			// add gravity
}

/******************************************************************************
 Function: void yzsort(void)

 By: David Schwartz

 Date: Nov 1994

 Parameters: None

 Returns: None

 Description:	 sort all object lists in z:y priority, independendlty
******************************************************************************/
__inline void yzsort(void)
{
	sort_list(&objlst);
	sort_list(&objlst2);
	sort_list(&objlst3);

	return;
}

/******************************************************************************
 Function: void sort_list(OBJECT **obj_list)

 By: David Schwartz

 Date: Nov 1994

 Parameters: obj_list - list to sort

 Returns: None

 Description:	 perform a one pass bubble sort on list
******************************************************************************/
void sort_list(OBJECT **obj_list)
{
	short lowz=0x7fff;
	long lowy=0x7fffffff;

	OBJECT *prev_obj;				// A4
	OBJECT *cur_obj;				// A2
	OBJECT *obj;					// A0

	obj=(OBJECT *)obj_list;

	if ((cur_obj=obj->olink)==NULL)
		return;

	do
	{

#if 0
		if ( (cur_obj->ozval>lowz) || (cur_obj->ozval==lowz && cur_obj->oypos.pos<lowy))
		{
			/* priswap */
			prev_obj->olink=cur_obj;
			obj->olink=cur_obj->olink;
			cur_obj->olink=obj;
			prev_obj=cur_obj;
		}
		else {
			/* priok */
			lowz=cur_obj->ozval;
			lowy=cur_obj->oypos.pos;
			prev_obj=obj;
			obj=cur_obj;
		}
#else
		if (cur_obj->ozval<lowz || (cur_obj->ozval==lowz && cur_obj->oypos.pos<=lowy))
		{
			/* priok */
			lowz=cur_obj->ozval;
			lowy=cur_obj->oypos.pos;
			prev_obj=obj;
			obj=cur_obj;
		}
		else
		{
			/* priswap */
			prev_obj->olink=cur_obj;
			obj->olink=cur_obj->olink;
			cur_obj->olink=obj;
			prev_obj=cur_obj;
		}
#endif
	}
	while((cur_obj=obj->olink)!=NULL );

	return;
}

/******************************************************************************
 Function: void shadow_code(OBJECT *obj,short sadj)

 By: David Schwartz

 Date: Nov 1994

 Parameters: obj - player shadow to display
			 sadj - shadow adjust

 Returns: None

 Description:	shadow display code
******************************************************************************/
void shadow_code(OBJECT *obj,short sadj)
{
#ifdef RT138_SHADOWS
  XYTYPE pos;P_RAM *part;int floor,dist;
  extern int rt_shadow138(u_long *,const void *,int,int,int,int,int,int);
  if(!obj || !(obj->oflags2&M_SHADOW) || (obj->oflags2&M_INVISO) || rt_skip_prims)return;
  pos.u.xpos=obj->oxpos.u.intpos-worldtlx.u.intpos;pos.u.ypos=obj->oypos.u.intpos-worldtly.u.intpos;
  part=(P_RAM*)obj->oimg;if(!part)return;
  floor=ground_y-worldtly.u.intpos+sadj;dist=(floor-(pos.u.ypos-part->prpos.u.ypos))/4;
  cdb->primcnt+=rt_shadow138(cdb->ot_ptr,(const void*)part->prsagptr,
    pos.u.xpos-part->prpos.u.xpos,floor-dist,obj->header.t_width,obj->header.t_height,
    (obj->oflags&(M_FLIPH|M_FLIPV))>>4,obj->opal);
#else
  (void)obj;(void)sadj;
#endif
}

/******************************************************************************
 Function: void floor_code_setup(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	floor code, this computes the src pt for each scan line and then
			 	copies the src into a left and right buffer.  There are two buffers
				because the SONY cannot handle a texture wider then 256.  So I have made
				two buffers of 160.  These two buffers will get loaded into VRAM and two
				primes will be added to display the floor.
******************************************************************************/
void floor_code_setup(void)
{
	RECT_PSX rect;
	BYTE *buffer;
	BYTE *dbr;
	BYTE *src,*start;
	long soc;
	LONG a0;
	short flrcnt;						// b4

	if (f_skew==0)						// skew ground check
		return;

	/* scroll the floor */
	soc=(long)(*skew_scroll);			// a9
	skew_oc-=soc;					// a10, scroll offcenter indicator

	skew_calla(soc);				// a11 = skew_dx

	/* skew_rets */
	if ((skew_y-worldtly.u.intpos)>240)
		return;							// floor offscreen --> exit
	{ extern int rt_floor_setup(BYTE *, long, long, int); rt_floor_setup(skew_sag, skew_oc, skew_dx.pos, skew_height+12); return; }	/* 3DO: the floor is drawn natively (no copy buffers) */

#if ONE_FLOOR_BUFFER==0
	/* draw left half of floor */
	flrcnt=skew_height+12;					// b4 = # of lines to DMA out
	start=skew_sag;
	buffer=floor_draw_buf;				// ptr to buffer
	soc=skew_oc;
	dbr=floor_draw_bufr;				// ptr to buffer

	/* floor6 */
	do
	{
		/* calc src left start pt */
		src=start-(soc>>16);			// compute start pt for line in current floor

		/* copy src left */
		memcpy(buffer,src,FLR_BUFFER_X);
		src+=FLR_BUFFER_X;
		memcpy(dbr,src,FLR_BUFFER_X);

		/* next line */
		soc+=skew_dx.pos;						// skew next line
		start+=FLOOR_X;

		buffer+=FLR_BUFFER_X;					// next buffer start pt
		dbr+=FLR_BUFFER_X;
	}
	while(--flrcnt>0);

	/* blast images into memory */
	rect.x = FLR_L_BASE_X, rect.y = FLR_L_BASE_Y, rect.w = FLR_BUFFER_X/2, rect.h = skew_height+12;
	LOADIMAGE(&rect, (ADDRESS *)floor_draw_buf);

	rect.x = FLR_R_BASE_X, rect.y = FLR_R_BASE_Y;
	LOADIMAGE(&rect, (ADDRESS *)floor_draw_bufr);
#else
	/* draw left half of floor */
	flrcnt=skew_height+12;					// b4 = # of lines to DMA out
	start=skew_sag;
	buffer=floor_draw_buf;				// ptr to buffer
	//buffer=dbr=(BYTE *)idcomp_ptr;
	soc=skew_oc;

	/* floor6 */
	do
	{
		/* calc src left start pt */
		src=start-(soc>>16);			// compute start pt for line in current floor

		/* copy src left */
		memcpy(buffer,src,FLR_BUFFER_X);

		/* next line */
		soc+=skew_dx.pos;						// skew next line
		start+=FLOOR_X;

		buffer+=FLR_BUFFER_X;					// next buffer start pt
	}
	while(--flrcnt>0);

	/* blast images into memory */
	rect.x = FLR_L_BASE_X, rect.y = FLR_L_BASE_Y, rect.w = FLR_BUFFER_X/2, rect.h = skew_height+12;
	LOADIMAGE(&rect, (ADDRESS *)floor_draw_buf);
	//LOADIMAGE(&rect, (ADDRESS *)dbr);

	DrawSync(0);

	/* draw right half */
	flrcnt=skew_height+12;					// b4 = # of lines to DMA out
	start=skew_sag;
	buffer=floor_draw_buf;				// ptr to buffer
	//buffer=dbr;
	soc=skew_oc;

	/* floor6 */
	do
	{
		/* calc src left start pt */
		src=start-(soc>>16);			// compute start pt for line in current floor
		src+=FLR_BUFFER_X;

		/* copy src */
		memcpy(buffer,src,FLR_BUFFER_X);

		/* next line */
		soc+=skew_dx.pos;						// skew next line
		start+=FLOOR_X;

		buffer+=FLR_BUFFER_X;					// next buffer line
	}
	while(--flrcnt>0);

	/* blast images into memory */
	rect.x = FLR_R_BASE_X, rect.y = FLR_R_BASE_Y;
	LOADIMAGE(&rect, (ADDRESS *)floor_draw_buf);
	//LOADIMAGE(&rect, (ADDRESS *)dbr);
#endif
}

/******************************************************************************
 Function: void floor_code(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	add prims to lists
******************************************************************************/
void floor_code(void)
{
	RECT_PSX area;
	SPRT *sprt;

	if (f_skew==0)						// skew ground check
		return;

	/* change default tpage directive */
	setRECT(&area,0,0,256,256);
	SetDrawMode(&(cdb->dm_floor),0,0,control_floor_tpage,&area);
	cdb->primcnt++;
	AddPrim(cdb->ot_ptr,&(cdb->dm_floor));
	cdb->ot_ptr++;								/* next priority level */

	{ extern void *rt_floor_prim(WORD, short, short, unsigned long *); void *fp=rt_floor_prim(skew_constpal, (short)(skew_y-worldtly.u.intpos), (short)(skew_height-1+12),cdb->ot_ptr);
	  if (fp) { cdb->primcnt++; AddPrim(cdb->ot_ptr,fp); cdb->ot_ptr++; return; } }	/* 3DO */
	/* load buffer left */
	sprt=&(cdb->floor[0]);
	sprt->clut=skew_constpal;

	sprt->u0=(BYTE)(FLR_L_BASE_X%128)/2;
	sprt->v0=(BYTE)(FLR_L_BASE_Y%256);
	sprt->w=(BYTE)(FLR_BUFFER_X);
	sprt->h=(BYTE)(skew_height-1+12);
	sprt->x0=0;
	sprt->y0=(skew_y-worldtly.u.intpos);
	cdb->primcnt++;
	AddPrim(cdb->ot_ptr,sprt);							// add to order table

	/* load buffer right */
	sprt=&(cdb->floor[1]);
	sprt->clut=skew_constpal;

	sprt->u0=(BYTE)(FLR_R_BASE_X%128)/2;
	sprt->v0=(BYTE)(FLR_R_BASE_Y%256);
	sprt->w=(BYTE)(FLR_BUFFER_X);
	sprt->h=(BYTE)(skew_height-1+12);
	sprt->x0=160;
	sprt->y0=(skew_y-worldtly.u.intpos);
	cdb->primcnt++;
	AddPrim(cdb->ot_ptr,sprt);							// add to order table

	cdb->ot_ptr++;								/* next priority level */

	return;
}


/******************************************************************************
 Function: WORD scrtst(OBJECT *obj)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: SYSTEM_ZERO_SET - object is on screen
		  SYSTEM_ZERO_CLR - object is off screen

 Description:	determine if an object is still on the screen
******************************************************************************/
WORD scrtst(OBJECT *obj)
{
	short x,y;

	x=obj->oxpos.u.intpos-worldtlx.u.intpos;
	y=obj->oypos.u.intpos-worldtly.u.intpos;

	if (x>=(short)scrnlrx)
		return(SYSTEM_ZERO_CLR);

	if (y>=(short)scrnlry)
		return(SYSTEM_ZERO_CLR);

	if ((x+obj->osize.u.xpos)<=(short)scrntlx)
		return(SYSTEM_ZERO_CLR);

	if ((y+obj->osize.u.ypos)<=(short)scrntly)
		return(SYSTEM_ZERO_CLR);

	return(SYSTEM_ZERO_SET);
}

/******************************************************************************
 Function: void SetUVWH(POLY_FT4 *ft4, int u0, int v0, int w, int h)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	set the uv coord for a poly ft4 fixing half pixel sony bug
******************************************************************************/
void SetUVWH(POLY_FT4 *ft4, int u0, int v0, int w, int h)
{
	int dx=ft4->x3 - ft4->x0;
	int dy=ft4->y3 - ft4->y0;

	if (dx<0) {				/* if flipped to X, move u0 */
		if (--u0<0)			/* if u0 < 0, move w instead of u0 */
			u0=0, w--;
	}
	if (dy<0) {				/* if flipped to Y, move v0 */
		if (--v0<0)			/* if v0 < 0, move h instead of v0 */
			v0=0, h--;
	}

	if (u0+w > 255) w--;	/* correct W, H */
	if (v0+h > 255) h--;

	setUVWH(ft4,u0,v0,w,h);		/* set location */
}

#if defined(RT156_POOLS) && defined(RT156_CHECK)
static void object156_selftest(void)
{
  static int done;
  static OBJECT *all[NUM_OBJECTS];int i,j;
  if(done)return;done=1;
  for(i=0;i<NUM_OBJECTS;i++){
    all[i]=get_object();if(!all[i])rt_fatal("object pool selftest allocation");
    for(j=0;j<i;j++)if(all[j]==all[i])rt_fatal("object pool selftest alias");
  }
  if(rt156[6]!=NUM_OBJECTS || obj_free)rt_fatal("object pool capacity mismatch");
  for(i=NUM_OBJECTS-1;i>=0;i--)release_object(all[i]);
  if(rt156[6])rt_fatal("object pool selftest release");
  free_all_objects();
  if(object156_overflow || rt156[6])rt_fatal("object pool reset mismatch");
  {extern void rt156_legacy_selftest(void);rt156_legacy_selftest();}
  rt156[16]++;
}
#endif
