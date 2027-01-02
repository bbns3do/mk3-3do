/******************************************************************************
 File: mkinit.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Initialization and Main Loop Routines
******************************************************************************/
// defines a modified playstation call to draw with returned error value 
extern int mod_DrawOTag( void *ot );
extern int iWinActiveState;
extern int iWinExit;
void psxcd_loop_callback();

#define CHECKSUM 0

#include <win_port.h>
#include <psxtowin.h>

/* INCLUDES */
#include "system.h"

#ifdef SONY_PSX
#include "mksony.h"
//#include <libgs.h>
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#include "mkfile.h"
#include "mkgame.h"
#include "mkinit.h"
#include "mkmain.h"
#include "mkutil.h"
#include "mkguys.h"
#include "mkani.h"
#include "mkjoy.h"
#include "mkdiag.h"
#include "mkamode.h"
#include "moves.h"
#include "mkreact.h"
#include "mkscore.h"
#include "mkbug.h"
#include "valloc.h"
#include "mktext.h"
#include "mkdiag.h"
#include <psxsnd.h>
#include "wessapi.h"
#include "mksound.h"
#include "mkpal.h"
#include "loadaddr.h"
#include <stdio.h>
#include <memory.h>

extern WORD f_white;
WORD loading_pal;
extern WORD LOADING_P[];
extern FNTSETUP pf_15point_soff[];
typedef struct
{
	WORD pid;									/* process id */
	JUMPTBL proc_func;							/* function to excute */
} SWTAB;

static SWTAB swtab[64] =
{
	{0,NULL},								/* open 0 */
	{0,NULL},								/* open 1 */
	{PID_SWITCH1,p1_button5_open},			/* open 2, PLAYER 1 RUN */
	{PID_SWITCH1,p1_button2_open},			/* open 3, PLAYER 1 BLOCK */
	{PID_SWITCH1,p1_button0_open},			/* open 4, PLAYER 1 HI PUNCH */
	{PID_SWITCH1,p1_button3_open},			/* open 5, PLAYER 1 HI KICK */
	{PID_SWITCH1,p1_button4_open},			/* open 6, PLAYER 1 LOW KICK */
	{PID_SWITCH1,p1_button1_open},			/* open 7, PLAYER 1 LOW PUNCH */
	{0,NULL},								/* open 8 */
	{0,NULL},								/* open 9 */
	{0,NULL},								/* open a */
	{PID_SWITCH1,p1_start_open},			/* open b, clear pause thaw state */
	{0,NULL},								/* open c */
	{0,NULL},								/* open d */
	{0,NULL},								/* open e */
	{0,NULL},								/* open f */
	{0,NULL},								/* open 10 */
	{0,NULL},								/* open 11 */
	{PID_SWITCH2,p2_button5_open},			/* open 12, PLAYER 2 RUN */
	{PID_SWITCH2,p2_button2_open},			/* open 13, PLAYER 2 BLOCK */
	{PID_SWITCH2,p2_button0_open},			/* open 14, PLAYER 2 HI PUNCH */
	{PID_SWITCH2,p2_button3_open},			/* open 15, PLAYER 2 HI KICK */
	{PID_SWITCH2,p2_button4_open},			/* open 16, PLAYER 2 LOW KICK */
	{PID_SWITCH2,p2_button1_open},			/* open 17, PLAYER 2 LOW PUNCH */
	{0,NULL},								/* open 18 */
	{0,NULL},								/* open 19 */
	{0,NULL},								/* open 1a */
	{PID_SWITCH2,p2_start_open},			/* open 1b, clear pause thaw state */
	{0,NULL},								/* open 1c */
	{0,NULL},								/* open 1d */
	{0,NULL},								/* open 1e */
	{0,NULL},								/* open 1f */
	{PID_SWITCH1,p_profile},				/* close 20/0, poor mans profile */
	{PID_SWITCH1,p_grid},					/* close 21/1, grid */
	{PID_SWITCH1,p1_button5},				/* close 22/2, PLAYER 1 RUN */
	{PID_SWITCH1,p1_button2},				/* close 23/3, PLAYER 1 BLOCK */
	{PID_SWITCH1,p1_button0},				/* close 24/4, PLAYER 1 HI PUNCH */
	{PID_SWITCH1,p1_button3},				/* close 25/5, PLAYER 1 HI KICK */
	{PID_SWITCH1,p1_button4},				/* close 26/6, PLAYER 1 LOW KICK */
	{PID_SWITCH1,p1_button1},				/* close 27/7, PLAYER 1 LOW PUNCH */
	{PID_SWITCH1,p_colbox},					/* close 28/8, collision box */
	{PID_SWITCH1,p_profile},				/* close 29/9, poor mans profile */
	{PID_SWITCH1,p_grid},					/* close 2a/a, grid */
	{PID_SWITCH1,p1_start_button},			/* close 2b/b, PLAYER 1 START */
	{PID_SWITCH1,p1_joy_up},  				/* close 2c/c, PLAYER 1 JOYSTICK UP */
	{PID_SWITCH1,p1_joy_right},				/* close 2d/d, PLAYER 1 JOYSTICK RIGHT */
	{PID_SWITCH1,p1_joy_down},				/* close 2e/e, PLAYER 1 JOYSTICK DOWN */
	{PID_SWITCH1,p1_joy_left},				/* close 2f/f, PLAYER 1 JOYSTICK LEFT */
	{PID_SWITCH2,p_profile},				/* close 30/10, poor mans profile */
	{PID_SWITCH2,p_grid},					/* close 31/11, grid */
	{PID_SWITCH2,p2_button5},				/* close 32/12, PLAYER 2 RUN */
	{PID_SWITCH2,p2_button2},				/* close 33/13, PLAYER 2 BLOCK */
	{PID_SWITCH2,p2_button0},				/* close 34/14, PLAYER 2 HI PUNCH */
	{PID_SWITCH2,p2_button3},				/* close 35/15, PLAYER 2 HI KICK */
	{PID_SWITCH2,p2_button4},				/* close 36/16, PLAYER 2 LOW KICK */
	{PID_SWITCH2,p2_button1},				/* close 37/17, PLAYER 2 LOW PUNCH */
	{PID_SWITCH2,p_colbox},					/* close 38/18, collision box */
	{PID_SWITCH2,p_profile},				/* close 39/19, poor mans profile */
	{PID_SWITCH2,p_grid},					/* close 3a/1a, grid */
	{PID_SWITCH2,p2_start_button},			/* close 3b/1b, PLAYER 2 START */
	{PID_SWITCH2,p2_joy_up},  				/* close 3c/1c, PLAYER 2 JOYSTICK UP */
	{PID_SWITCH2,p2_joy_right},				/* close 3d/1d, PLAYER 2 JOYSTICK RIGHT */
	{PID_SWITCH2,p2_joy_down},				/* close 3e/1e, PLAYER 2 JOYSTICK DOWN */
	{PID_SWITCH2,p2_joy_left}				/* close 3f/1f, PLAYER 2 JOYSTICK LEFT */

};

#if CHECKSUM
extern ADDRESS *check_start;
extern ADDRESS *check_end;
LONG checkinit;
LONG checkcur;
ADDRESS checksum(void)
{
	ADDRESS value=0;
	ADDRESS *ptr;

	ptr=check_start;

	while ( ptr<check_end )
	{
		value+=*ptr++;
	}

	return(value);
}
#endif

extern void floor_code_setup(void);
WORD primmax=0;
extern WORD watchdog;

//********************
#ifndef BLOCK_FPS
extern int iWinFPS;
char *fpsbuffer;
FPS_Display()
{
	int clear;

	while(1)
	{
		if ( iWinFPS )
		{
			if ( fpsbuffer )
			{
				clear = TRUE;
				pds_left(fpsbuffer,20,10);
			}

			process_sleep(120);

			if ( fpsbuffer )
				dallobj(OID_TEXT);			// remove old text
		}
		else
		{
			if ( clear )
			{
				clear = FALSE;
				if ( fpsbuffer )
					dallobj(OID_TEXT);			// remove old text
			}
			process_sleep(1);
		}
	}
}
#endif

/* v249: the scroll planes' step. The original lets the camera run past left_edge and right_edge by up to two ticks' scroll (20 pixels
   at the fastest), where the near planes' pictures end: a strip without them showed at the screen's side. The step that would pass a
   limit is cut to end on it, every plane's by the same share, so that they stay in line. A camera outside its limits is left alone */
static void scroll249(void)
{
	static POS *const at[8]={&worldtlx8,&worldtlx7,&worldtlx6,&worldtlx5,&worldtlx4,&worldtlx3,&worldtlx2,&worldtlx1};
	static POS *const by[8]={&scrollx8,&scrollx7,&scrollx6,&scrollx5,&scrollx4,&scrollx3,&scrollx2,&scrollx1};
	long s=scrollx.pos,room=((long)(s<0 ? left_edge:right_edge)<<16)-worldtlx.pos;int i,f=2048;

	if (s!=0 && (s<0 ? room<=0 && room>s : room>=0 && room<s))
	{
		f=(int)((room<<11)/s);
		s=room;
	}
	for (i=0;i<8;i++)
		at[i]->pos+=f==2048 ? by[i]->pos:(by[i]->pos>>11)*f;
	worldtlx.pos+=s;
}

/******************************************************************************
 Function: void main(void)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: None

 Returns: None

 Description:	This is were the game starts.
******************************************************************************/
extern void rt_boot(void);
int rt252_kode,rt252_once,rt250_wins,rt250_back=-1,rt251_who=1;
#ifdef RT201_FIGHT
#include "filefunctions.h"	/* v202: ChangeDirectory */
/* v201: the fight program is started by the launcher as "MK3FIGHT <p1> <p2>" */
int rt201_argc;char **rt201_argv;
int main(int argc,char **argv)
{
#elif defined(RT205_DIAG)
int main(int argc,char **argv)   /* v205 diagnostic: the select program reads "nosnd" too */
{
#else
int main(int argc,char **argv)   /* v217: the button layout comes as an argument too */
{
#endif
	WORD swindex;
	WORD swpid;
	FUNC swproc_func;
	FUNC disp_func;
	ADDRESS *display_list;
	LONG *prnt;

	//WIN95: additions
	int skip_cnt = 0;
	int skip_frame = 0;
	int retval;
	long time;
	long realtime;
	long frametime;
#ifdef RT205_DIAG
	{extern int rt205_nosnd;int k;for(k=1;k<argc;k++)if(argv[k] && argv[k][0]=='n' && argv[k][1]=='o' && argv[k][2]=='s')rt205_nosnd=1;}
#endif
	/* v217, v248: the floor's and the scream's bits from the launcher ("K<n>", rt/rt_gpu.c rt217_cfg), then the settings ("S<n>", rt/rt_set248.inc) */
	{extern unsigned long rt217_cfg;extern void rt248_args(int argc,char **argv);extern int rt250_two,rt251_swap;int k;
	 for(k=1;k<argc;k++)if(argv[k]){unsigned long v=0;const char *q=argv[k]+1;while(*q>='0'&&*q<='9')v=v*10+(unsigned long)(*q++-'0');
	  switch(argv[k][0]){
	  case 'K':rt217_cfg=(rt217_cfg&0x1fffff)|(v&~0x1ffffful);break;
	  /* v251: who plays: A1 player 1, A2 player 2 (his controller is then the only one, and in a fight he stands where player 1 does), A3 both.
	     v250: W: who won the last match for two and how many in a row (the count << 8); B: the arena to start from on the select screen */
	  case 'A':rt251_who=(int)v;rt250_two=v==3;rt251_swap=v==2;break;
	  case 'E':rt252_kode=(int)v;break;	/* v252: the kombat kode put in on the VS screen (its number, mkr1.c) */
	  case 'X':rt252_once=1;break;	/* v252: one round: the winner against the kode's fighter */
	  case 'W':rt250_wins=(int)v;break;
	  case 'B':rt250_back=(int)v;break;}}
	 rt248_args(argc,argv);}
#ifdef RT201_FIGHT
	rt201_argc=argc;rt201_argv=argv;
	/* v202: on a disc with every arena, this program and its files are in the arena's folder; v228: the fighters' files are in F */
	if(argc>0 && argv[0]){extern void rt228_where(const char *program);rt228_where(argv[0]);}
#endif

//BuildSoundFiles();

	//WIN95 Allocate heaps
	#ifdef FORCE_ALLOCATES
	#endif
	
#if PROFILE	  
	int vstart,vend;
#endif

POWERUP:

WARMBOOT:
	system_marker=0;

	CPRT("MORTAL KOMBAT III LIVES!");

#if MK_EJBBUG
	pmax=0;
#endif

#if COLLISION_BOX
	f_colbox=0;
#endif

	ResetCallback();
	PadInit(0);											/* reset pad */
	//ResetGraph(0);
	//SetGraphDebug(0);

	/* Setup file system */
#ifndef BLOCK_FILE_IO
	module_io_init();
#endif
	psxcd_init();

	/* WMS Sound System Init */
	PsxSoundInit((char *)p1_heap);
	wess_master_sfx_vol_set(96);

	/* load sound stuff */
	sound_module_load(SMOD_SELECT);		// prime the pump

	// Load permanet sounds 
	PsxSoundLoadDataLoadPerm(20);

	VSync(0);							// init vscync stuff
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("init: main_init");}
#endif

	/* Initialize Game System and Stacks Switches */
	main_init();
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("init: main_init done");}
#endif

MAIN_GO:
	system_marker=SYSTEM_INIT_MARKER;
	coinflag=0;							/* not on coinpage, yet */

	/* create attact mode process */
	CREATE(PID_AMODE,rt_boot);

#if CHECKSUM
	checkinit=checksum();
#endif

	// Initilize frame clock 
	frametime = Win95_timeGetTime(0);

#ifndef BLOCK_FPS
	fpsbuffer = NULL;
	CREATE(0x8fff,FPS_Display);
#endif

	/* MAIN GAME LOOP (EXEC) */
	while (!iWinExit)
	{
		// Pump window's message que and return if quitting.
		do
		{
			if ( Win95_Pump() )
			{
				#ifdef FORCE_ALLOCATES
				#endif

				return 0;
			}
		} while ( !iWinActiveState );

	// Hack to find end of REDBOOK track
	psxcd_loop_callback();

/****************************************************************************
		 START VBLANK CODE STUFF (mkdisp.asm)
 ****************************************************************************/
		POLLING;

#if CHECKSUM
		if ( checkinit!=(checkcur=checksum()) )
		{
			LOCKUP;
		}
#endif

#if DEBUG
	if (cdb->primcnt>primmax)
		primmax=cdb->primcnt;
#endif
		/* perform page flipping if needed */
		cdb  = (cdb==db)? db+1: db;					/* swap double buffer ID */
		cdb->curr_prim=cdb->obj_prim;				/* setup prim ptr */
		cdb->primcnt=0;
		cdb->box_ptr=cdb->box_prim;					/* setup prim ptr for boxes */
		cdb->ot_ptr=cdb->ot+1;						/* set ot ptr */
	 	ClearOTag(cdb->ot+1, OTSIZE-1);				/* clear ordering table, leave clear primitive */

		/* setup image compression base, based on gstate */
		idcomp_ptr=idcomp_base;

		/* prof start */
#if PROFILE
		prof_start=GetRCnt(RCntCNT1);
		vstart=tick;
#endif

/****************************************************************************
		 START MAIN LOOP CODE STUFF (mkinit.asm)
 ****************************************************************************/
		/* unstack switch processes */
		current_proc=(PROCESS *)&active_head;
		while (swstack != swstmn)
		{
#ifdef RT161_GAMEPLAY
			{extern int process185_ensure_free(void);process185_ensure_free();}	/* v185: grow rather than hold the switch a tick */
#endif
			if (free_head==NULL) break;				/* if no free processes save for next loop */

			swstack--;								/* pop stack */

			swindex=*swstack;						/* retrieve index */

			swproc_func=swtab[swindex].proc_func;	/* create process if not NULL */
			if (swproc_func != NULL && f_pause<PAUSE_OFF)
			{
				swpid=swtab[swindex].pid;
				CREATE(swpid,swproc_func);
			}
		}

		RT_PHASE(1);
		process_dispatch();
		RT_PHASE(2);

//#ifdef MK_EJBBUG
//		if (current_proc->plink != NULL)
//			while (TRUE);
//#endif /* MK_EJBBUG */

		/* do sound update */

		/* player bar stuff */
		update_bar(&p1_bar,&p1_bar_view);				/* update player 1 strength bar */
		raise_turbo_bar(&p1_turbo,&p1_turbo_view,&p1_dont_raise);

		update_bar(&p2_bar,&p2_bar_view);				/* update player 2 strength bar */
		raise_turbo_bar(&p2_turbo,&p2_turbo_view,&p2_dont_raise);

		position_p2_bar();

		/* joystick switch process */
		current_proc=(PROCESS *)&active_head;

/****************************************************************************
		 END MAIN LOOP CODE STUFF (mkinit.asm)
 ****************************************************************************/
		/* palette transfers */
 		transfer_palettes();

		/* routine to run every vblank */
		if (call_every_tick!=NULL)
			call_every_tick();

		if (f_pause<PAUSE_OFF || f_pause==PAUSE_P1_INIT || f_pause==PAUSE_P2_INIT)
		{
  			/* gravity & keep in bounds */
			if (p1_obj !=NULL)
				gravity_n_bounds(p1_obj,left_edge+LEFT_PADDING,right_edge+(SCRRGT-RIGHT_PADDING));

			if (p2_obj !=NULL)
				gravity_n_bounds(p2_obj,left_edge+LEFT_PADDING,right_edge+(SCRRGT-RIGHT_PADDING));

			/* update scrolling */
			scroll249();								// v249: the camera stops on its limits
			worldtly.pos+=scrolly.pos;

			/* setup floor buffers */
			RT_PHASE(3);
			floor_code_setup();
		}

#if CD_DEBUG
		f_cdbug=1;
		dallobj(OID_CD);
		lm_setup(pf_15point_soff);
		fnt_state.fnt_posy=96;
		fnt_state.fnt_posx=32;
		printf_p1("%d   ",cdl_intr);
		fnt_state.fnt_posy=120;
		fnt_state.fnt_posx=32;
		printf_p1("%d   ",cdl_stat);
		fnt_state.fnt_posy=144;
		fnt_state.fnt_posx=32;
		printf_p1("%d   ",cdl_com);
		fnt_state.fnt_posy=96;
		fnt_state.fnt_posx=232;
		printf_p1("%d   ",cdl_errcount);
		fnt_state.fnt_posy=120;
		fnt_state.fnt_posx=232;
		printf_p1("%d   ",cdl_errintr);
		fnt_state.fnt_posy=144;
		fnt_state.fnt_posx=232;
		printf_p1("%d   ",cdl_errstat);
		fnt_state.fnt_posy=168;
		fnt_state.fnt_posx=232;
		printf_p1("%d   ",cdl_errcom);
		fnt_state.fnt_posy=192;
		fnt_state.fnt_posx=32;
		printf_p1("%d   ",g_place);
		fnt_state.fnt_posy=192+24;
		fnt_state.fnt_posx=32;
		printf_p1("%d   ",g_marker);
		f_cdbug=0;
#endif

		{ extern int rt_skip_prims; long now_ = Win95_timeGetTime(), next_ = frametime + 1000/60;	/* 3DO: will this tick be drawn? */
		  rt_skip_prims = next_ < now_ && abs(now_ - next_) < RT_SKIP_WINDOW && skip_cnt < RT_MAX_SKIP; }
		RT_PHASE(4);
		/* transfer display lists to primitives */
		if (dlists != NULL)
		{
			dlists_ptr=dlists;

			disp_world.u.ypos=worldtly.u.intpos;

			while ((display_list=(*((*(ADDRESS ** *)((char *)&(dlists_ptr) + (sizeof(dlists_ptr) > sizeof(ADDRESS **) ? sizeof(dlists_ptr) - sizeof(ADDRESS **) : 0))))++)) != 0)
			{
				if ((long)display_list==-1)
				{
					disp_func=(FUNC)(*(*(LONG **)&(dlists_ptr))++);			// get func to execute
					disp_func();
				}
				else
				{
					disp_world.u.xpos=*((WORD *)((*(*(LONG **)&(dlists_ptr))++)));

					display_object_lists(&disp_world,(OBJECT *)display_list);
				}
			}
		}

		if (f_doscore!=0)
			update_control_panel();

//******************************************************************
	/* display bogus NOW LOADING Message */
#ifndef RT201_FIGHT	/* v273: a fight loads behind the ladder's or the VS screen's picture (rt_gpu.c rt243_hold): never seen */
	if ( f_load )
	{
		switch ( f_load )
		{
			case 1: //VS
				setXYWH((*rt156_legacy_cursor(cdb)),114,50,92,14);
				SetUVWH((*rt156_legacy_cursor(cdb)),92,LOADING_BASE_Y+30,92,14);
				break;
			case 4: //LADDER
				setXYWH((*rt156_legacy_cursor(cdb)),114,79,92,14);
				SetUVWH((*rt156_legacy_cursor(cdb)),92,LOADING_BASE_Y+30,92,14);
				break;
			case 2:	// SELECT
				setXYWH((*rt156_legacy_cursor(cdb)),114,SCY(0xec)+12,92,14);
				SetUVWH((*rt156_legacy_cursor(cdb)),92,LOADING_BASE_Y+30,92,14);
				break;
			case 3: // MAIN
				setXYWH((*rt156_legacy_cursor(cdb)),83,108,153,23);
				SetUVWH((*rt156_legacy_cursor(cdb)),92,LOADING_BASE_Y,153,23);
				break;
		}

		(*rt156_legacy_cursor(cdb))->clut=get_fore_pal(LOADING_P);	//loading_pal;
		(*rt156_legacy_cursor(cdb))->tpage=load_tpage;
		SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
		cdb->primcnt++;
		AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
		(*rt156_legacy_cursor(cdb))++;						/* next prim */
	}
#endif

//******************************************************************

#if DEBUG_GRID
	  		/* Debug Grid */
		if (f_gridon!=0)
			debug_grid();
#endif

#if PROFILE
		prof_draw_start=prof_end=GetRCnt(RCntCNT1);
#endif

		DrawSync(0);									// wait for everything to finish


#if PROFILE
		prof_draw_end=GetRCnt(RCntCNT1);
		vend=tick-vstart;
		prof_draw_end+=(vend*240);
		profiler();
#endif


		/* Object Sort Routine, synced to irq_timer needed here */
#ifndef BLOCK_IRQ_TIMER
		do
#endif
		{
			RT_PHASE(5);
			yzsort();
			RT_PHASE(6);
		}
#ifndef BLOCK_IRQ_TIMER
		while (irq_timer==0);
#endif 

		// Sync game to 60hertz clock
		retval = 0;

		frametime += 1000/60;					// estimate game time 
		time = Win95_timeGetTime();		// get real time 

		{ extern int rt_skip_prims; if ( rt_skip_prims && frametime >= time ) time = frametime + 1; if ( !rt_skip_prims && frametime < time && abs(time - frametime) < RT_SKIP_WINDOW ) time = frametime; }	/* 3DO: no prims were built: skip; prims built: draw them */
		if ( frametime < time )
		{                                                                                                                                           
			if ( abs(time - frametime) < RT_SKIP_WINDOW && skip_cnt < RT_MAX_SKIP )	/* 3DO: see psxlib.h */                                                                                             
			{                                                                                                                                       
				skip_frame = TRUE;                                                                                                                  
				skip_cnt++;                                                                                                                         
		                                                                                                                                            
				//**** debuging only                                                                                                                
#ifndef BLOCK_FPS                                                                                                                           
				fpsbuffer = Win95_FPS( skip_cnt, TRUE );                                                                                            
#endif                                                                                                                                      
				goto Win95End;                                                                                                                     
			}

			// Reset clock frame time way out of sync
			skip_cnt  = 9999;                                                                                                                        
			frametime = time;                                                                                                                       
		}                                                                                                                                           
		else                                                                                                                                        
		{                                                                                                                                           
			// If by some mirical we are running to fast trottle the top.                                                                           
		                                                                                                                                            
			// ... just in case it's out of range                                                                                                   
			if ( abs(time - frametime) > 100 )
				frametime = time;
		                                                                                                                                            
			// .... idle				                                                                                                            
			while( frametime > Win95_timeGetTime() )                                                                                                
			{                                                                                                                                       
				if ( Win95_Pump() )                                                                                                                 
				{                                                                                                                                   
					#ifdef FORCE_ALLOCATES                                                                                                          
					#endif                                                                                                                          
		                                                                                                                                            
					return 0;                                                                                                                       
				}                                                                                                                                   
			}                                                                                                                                       
		}                                                                                                                                           
		skip_frame = FALSE;                                                                                                                         
		
		PutDrawEnv(&cdb->draw); 		/* update drawing environment */
		PutDispEnv(&cdb->disp); 		/* update display environment */
		
		/* update buffers and start draw */
		if ( irqskye & 0x8000 )
		{
			setRGB0(&cdb->clear,GET_RED(irqskye)|0x80,GET_GREEN(irqskye)|0x80,GET_BLUE(irqskye)|0x80);
		}
		else
		{
			setRGB0(&cdb->clear,GET_RED(irqskye),GET_GREEN(irqskye),GET_BLUE(irqskye));
		}
		
		if ( f_white==1 )
		{
			/* generate a white screen */
			DrawPrim((LONG *)&cdb->clear);
		}
		else
		{
			if (f_auto_erase)
				retval = mod_DrawOTag(cdb->ot);				/* draw */
			else 
				retval = mod_DrawOTag(cdb->ot+1);			/* draw w/no clear */
		}
		
		// blt or flip frame 
		if ( !retval )
		{
			if ( displayon )
				Win95_Blast_Frame();

			//**** debuging only 
#ifndef BLOCK_FPS
			fpsbuffer = Win95_FPS( skip_cnt, FALSE );
#endif
			skip_cnt = 0;
		}
		
Win95End:
	
		mk_vblank_int();		// Force V-BLANK and tick increment
	}

	return 0;
}

/******************************************************************************
 Function: void update_bar(WORD *bar,WORD *bar_view,WORD *bram,WORD type)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: *bar - ptr to player bar real strength variable
			 *bar_view - ptr to player bar strength view variable
			 *bram = ptr to player dont raise turbo flag
			  type = 1=raise_turbo bar 0=update_bar

 Returns: None

 Description:	update player's strength bar
******************************************************************************/
void update_bar_common(WORD *bar,WORD *bar_view,WORD *bram,WORD type)
{
	if ( f_pause>=PAUSE_OFF )
		return;

	/* raise_turbo_bar */
	if (type)
	{
		if (*bram)
		{
			(*bram)--;
		}
		else
		{
			(*bar)++;
			if (*bar>FULL_TURBO)
				*bar=FULL_TURBO;
		}
	}

	/* update bar */
	if (*bar & 0x8000)	return;					/* neg means effect going on, don't touch */

	if (*bar != 0)
	{
		/* upsb1, real power > 0 */
		if (*bar_view != *bar)
		{
			/* upsb4 */
			if (*bar_view<*bar)
				(*bar_view)++;			// viewable is smaller --> add
			else (*bar_view)--;			// viewable is biggger --> sub
		}

		/* upsb3 */
		if (*bar_view<3)
			*bar_view=3;
	}
	else
	{
		/* real power = 0 */
		if (*bar_view==0)					// viewable = 0 ---> stuff
			return;

		if ((--(*bar_view))<3)				// drop bar towards 0
			*bar_view=0;					// view<3 then zero it

		return;
	}
}

/******************************************************************************
 Function: void main_init(void)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: None

 Returns: None

 Description:	Main system initialize routine.
******************************************************************************/
void main_init(void)
{
	BLK_FILL clr;

#ifdef SONY_PSX
	init_sony_system();					/* init game platform */
#endif

	idcomp_base=image_dcomp_buffer;		/* init decompression buffer base */

	swstack=swstmn;						/* initialize switch stack */
	curback=0;							/* set current background to 0 */

	/* clear overlay stuff */
	load_bkgd=0xffff;					// set to nada loaded
	load_level=LVL_NONE;				// no data loaded at level_loadaddr

	/* clear screen */
	SetBlockFill(&clr);
	setRGB0(&clr,0,0,0);
	setXY0(&clr,BUF0_X_COORD,BUF0_Y_COORD);
	setWH(&clr,BUFFER_WIDTH,BUFFER_HEIGHT);
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: clear 1");}
#endif
	DrawPrim((u_long *)&clr);
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: clear 1 done");}
#endif

	SetBlockFill(&clr);
	setRGB0(&clr,0,0,0);
	setXY0(&clr,BUF1_X_COORD,BUF1_Y_COORD);
	setWH(&clr,BUFFER_WIDTH,BUFFER_HEIGHT);
	DrawPrim((u_long *)&clr);
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: clear 2 done");}
#endif

//WIN95: Generate a random seed 
{
	long time = Win95_timeGetTime();
{ extern long rt_seed(long); time = rt_seed(time); }	/* 3DO */
randomize((short)time,(short)time>>16);
//randomize(1,1);
}

#if CD_DEBUG
	g_marker=0;
	g_place=0;
#endif

	POLLING;

//win95:	dipinit();							/* init dipswitch settings */
#ifdef RT225_ROSTER
	f_smoke=1;							/* v228 (the user's call): Smoke is open from the start, in the middle square */
	/* v244: two more of dipinit's defaults (this port never runs it, nor the options screen): with these at 0 a player's
	   Shang Tsung could not morph at all, and the CPU's level could fall lower after a lost match than on the original's default */
	f_shang_morph=MORPH_QUASI;			/* "OPPONENT": into the other fighter only (there is no memory for the rest) */
	{extern void rt248_apply(void);rt248_apply();}	/* v248: the settings: cmos_diff (mkmain.c diff_adjust), blood ... */
#endif

#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: processes");}
#endif
	process_initialize();				/* init process list */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: objects");}
#endif

	object_initialize();				/* init object list */

	/* load permanent art into VRAM */
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: perm art");}
#endif
	load_perm_art();
#ifdef RT205_DIAG
	{extern void rt_debug(const char *fmt, ...);rt_debug("mi: perm art done");}
#endif

	f_load=0;
	p1_heap_char=p2_heap_char=0xffff;
//WIN95:	f_shang_morph=MORPH_QUASI;

#ifdef SONY_PSX
//	EnterCriticalSection();
//	EnableEvent(vbEvent);
//	ExitCriticalSection();

	DISPLAY_ON;
#endif

	return;
}

/******************************************************************************
 Function: void dipinit(void)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: None

 Returns: None

 Description:	Routine to initialize system according to dip switches (SECRET CODE SETTINGS)
******************************************************************************/
void dipinit(void)
{
	f_no_violence=0;
	f_no_blood=0;
	diff=4;
	cmos_diff=2;
	f_freeplay=0;					// no free play
	f_no_clock=0;
	f_smoke=0;
	f_cheat_menu=0;
	f_nopower=0;
	f_unlim_fatal=0;
	f_level_select=0;
	f_one_win=0;
	f_shang_morph=MORPH_QUASI;
	credits=GAME_CREDITS;
	f_no_sfx=0;
	f_music=2;
	f_no_pan=0;				// pan normal (OFF)
	f_stereo=1;				// stero on
	f_no_vs=0;
	f_blast=0;

	/* configure sound driver */
	sound_driver_config();

	return;
}

/******************************************************************************
 Function: void wipeout(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description: wipes the system clear of all other processes, objects	 	*
	  		and coordinates.						 			*
	  		it returns with the display system and auto-erase on,		*
	  		color ram cleared, and the bit map wiped clean.		 	*
	  		this is nice to use when switching between stuff.		 	*
******************************************************************************/
void wipeout(void)
{
	WORD pa0;

	coinflag=on_hstd=0;

	process_kill_class(0,0x8000);			// kill all procs except coin

	object_initialize();		// reinit object lists

	pa0=tick;
#ifndef BLOCK_VBLANK_INTERUPT
	while (tick==pa0);			// wait for new vblank
#endif

	clr_scrn();
	process_sleep(1);
	clr_scrn();
	process_sleep(1);
	irqskye=0;
	DISPLAY_ON;

	return;
}

/******************************************************************************
 Function: void p[1|2]_button[0..4][_open]

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: None

 Returns: None

 Description:	Various player switch processes.  These functions are expected to
				commit suicide at the end.  They will never return from the queue
				and jump routine!!!!!
******************************************************************************/
void p1_button0_open(void)
{
	queue_and_jump(SW_HI_PUNCH,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button1_open(void)
{
	queue_and_jump(SW_LO_PUNCH,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button2_open(void)
{
	queue_and_jump(SW_BLOCK,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button3_open(void)
{
	queue_and_jump(SW_HI_KICK,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button4_open(void)
{
	queue_and_jump(SW_LO_KICK,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button5_open(void)
{
	queue_and_jump(SW_RUN,p1_boq,PLAYER1_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button0_open(void)
{
	queue_and_jump(SW_HI_PUNCH,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button1_open(void)
{
	queue_and_jump(SW_LO_PUNCH,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button2_open(void)
{
	queue_and_jump(SW_BLOCK,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button3_open(void)
{
	queue_and_jump(SW_HI_KICK,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button4_open(void)
{
	queue_and_jump(SW_LO_KICK,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p2_button5_open(void)
{
	queue_and_jump(SW_RUN,p2_boq,PLAYER2_TYPE,SW_OPEN);
	process_suicide();
}

void p1_button0(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_HI_PUNCH,p1_bcq);

	queue_and_jump(SW_HI_PUNCH,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_button1(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LO_PUNCH,p1_bcq);

	queue_and_jump(SW_LO_PUNCH,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_button2(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_BLOCK,p1_bcq);

	queue_and_jump(SW_BLOCK,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_button3(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_HI_KICK,p1_bcq);

	queue_and_jump(SW_HI_KICK,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_button4(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LO_KICK,p1_bcq);

	queue_and_jump(SW_LO_KICK,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_button5(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_RUN,p1_bcq);

	queue_and_jump(SW_RUN,p1_bcq,PLAYER1_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button0(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_HI_PUNCH,p2_bcq);

	queue_and_jump(SW_HI_PUNCH,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button1(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LO_PUNCH,p2_bcq);

	queue_and_jump(SW_LO_PUNCH,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button2(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_BLOCK,p2_bcq);

	queue_and_jump(SW_BLOCK,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button3(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_HI_KICK,p2_bcq);

	queue_and_jump(SW_HI_KICK,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button4(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LO_KICK,p2_bcq);

	queue_and_jump(SW_LO_KICK,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p2_button5(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_RUN,p2_bcq);

	queue_and_jump(SW_RUN,p2_bcq,PLAYER2_TYPE,SW_CLOSE);
	process_suicide();
}

void p1_start_button(void)
{
	start_entry(&p1_state,0);
}

void p1_joy_up(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_UP,p1_jcq);

	queue_and_jump(SW_UP,p1_jcq,PLAYER1_TYPE,SW_CLOSE);
}

void p1_joy_right(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_RIGHT,p1_jcq);

	queue_and_jump(SW_RIGHT,p1_jcq,PLAYER1_TYPE,SW_CLOSE);
}

void p1_joy_down(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_DOWN,p1_jcq);

	queue_and_jump(SW_DOWN,p1_jcq,PLAYER1_TYPE,SW_CLOSE);
}

void p1_joy_left(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LEFT,p1_jcq);

	queue_and_jump(SW_LEFT,p1_jcq,PLAYER1_TYPE,SW_CLOSE);
}

void p2_start_button(void)
{
	start_entry(&p2_state,1);
}

void p2_joy_up(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_UP,p2_jcq);

	queue_and_jump(SW_UP,p2_jcq,PLAYER2_TYPE,SW_CLOSE);
}

void p2_joy_right(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_RIGHT,p2_jcq);

	queue_and_jump(SW_RIGHT,p2_jcq,PLAYER2_TYPE,SW_CLOSE);
}

void p2_joy_down(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_DOWN,p2_jcq);

	queue_and_jump(SW_DOWN,p2_jcq,PLAYER2_TYPE,SW_CLOSE);
}

void p2_joy_left(void)
{
	if (gstate==GS_AMODE)
		home_code_que(SW_LEFT,p2_jcq);

	queue_and_jump(SW_LEFT,p2_jcq,PLAYER2_TYPE,SW_CLOSE);
}

void p1_start_open(void)
{
	if (f_pause==PAUSE_P1_THAW)
		f_pause=0;

	process_suicide();
}

void p2_start_open(void)
{
	if (f_pause==PAUSE_P2_THAW)
		f_pause=0;

	process_suicide();
}

void p_grid(void)
{
	process_suicide();
#if DEBUG_GRID
	f_gridon^=1;
#else
	f_gridon=0;
#endif
	process_suicide();
}

void p_profile(void)
{
#if 1
#if PROFILE
	prof_max=0;
	f_profile^=1;
#else
	f_profile=0;
#endif
	process_suicide();
#endif
}

void p_colbox(void)
{
	//p2_bar=0;
	//process_suicide();

#if SCREEN_SHOTS
	while (!((swcurr.u.p1pad & P1_BUTTON_MASK) || (swcurr.u.p2pad & P2_BUTTON_MASK)))
		POLLING;

	process_suicide();
#endif

#if COLLISION_BOX
	kilobj2(OID_CBOX,0xffff);
	f_colbox^=1;
#else
	f_colbox=0;
#endif
	process_suicide();
}

WORD *last_switch_ram[]=
{
	l_hp,c_hp,			// 0
	l_lp,c_lp,	   		// 1
	l_block,c_block,	// 2
	l_hk,c_hk,			// 3
	l_lk,c_lk,			// 4
	l_run,c_run,		// 5
	l_up,c_up,			// 6
	l_down,c_down,		// 7
	l_left,c_left,		// 8
	l_right,c_right 	// 9
};

/******************************************************************************
 Function: queue_and_jump

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: WORD swoffset - switch offset (0-8) (a0)
			 LONG *b_queue - array button queue to queue switch offset (a1)
			 WORD poffset - player offset (0-1) (a2)
			 WORD swtype - open/close (0/1) (a3)

 Returns: process will terminate in suicide

 Description:	0)	determine if player active, if not process commits suicide
 				1)	queues up a switch equate
				2)	loads up a player's info into process ram
				3)	compute jump of switch address and jump
				4)	if returns then commit suicide
******************************************************************************/
void queue_and_jump(WORD swoffset,LONG *b_queue,WORD poffset,WORD swtype)
{
	PROCESS *ptemp;
	WORD *pbutton;
	JUMPTBL *sw_ptr;

	/* check if player active otherwise ignore input */
	if (poffset==PLAYER1_TYPE)
		pdie2(p1_state,0,swtype,swoffset);
	else pdie2(p2_state,1,swtype,swoffset);

	switch_queue(swoffset,b_queue);			/* queue switch */

	/* load info based on player type */
	ptemp=current_proc;
	ptemp->a0=(ADDRESS)swoffset;
	ptemp->a2=(ADDRESS)poffset;

	if (poffset==PLAYER1_TYPE)
	{
		ptemp->pdata.p_otherguy=p2_obj;

		ptemp->pdata.p_otherproc=p2_proc;

		(*(ADDRESS *)((char *)&(ptemp->pdata.p_store4) + (sizeof(ptemp->pdata.p_store4) > sizeof(ADDRESS) ? sizeof(ptemp->pdata.p_store4) - sizeof(ADDRESS) : 0)))=(ADDRESS)p1_proc;

		ptemp->pdata.p_joyport=p1_proc->pdata.p_joyport;

		ptemp->pa8=p1_obj;
	}
	else
	{
		ptemp->pdata.p_otherguy=p1_obj;

		ptemp->pdata.p_otherproc=p1_proc;

		(*(ADDRESS *)((char *)&(ptemp->pdata.p_store4) + (sizeof(ptemp->pdata.p_store4) > sizeof(ADDRESS) ? sizeof(ptemp->pdata.p_store4) - sizeof(ADDRESS) : 0)))=p2_proc;

		ptemp->pdata.p_joyport=p2_proc->pdata.p_joyport;

		ptemp->pa8=p2_obj;
	}

	if (swtype==SW_CLOSE)
	{
		/* button table jump?? */
		if (poffset==PLAYER1_TYPE)
		{
			pbutton=p1_button;
			ptemp=p1_proc;
		}
		else
		{
			pbutton=p2_button;
			ptemp=p2_proc;
		}

		if ((*(pbutton+swoffset)) != JI_JOY_IGNORE)
		{
			ptemp->joyindex=*(pbutton+swoffset);				// set joystick routine index var
			fastxfer(ptemp,joy_proc);								// transfer player to start of joystick routine
		}

		/* update "time since last" ram */
		if (poffset==PLAYER1_TYPE)
		{
			/* player 1 update */
			pbutton=*(last_switch_ram+swoffset*2);		// last ram
			*pbutton=tick;

			pbutton=*(last_switch_ram+swoffset*2+1);	// combo ram
			*pbutton=tick;

		}
		else
		{
			/* player 2 update */
			pbutton=(*(last_switch_ram+swoffset*2))+1;		// last ram
			*pbutton=tick;

			pbutton=(*(last_switch_ram+swoffset*2+1))+1;	// combo ram
			*pbutton=tick;
		}
	}

	/* qaj6 */
	if (!f_no_special_moves)
	{
		if (swtype==SW_CLOSE)
			sw_ptr=*(switch_close_jumps+swoffset);
		else sw_ptr=*(switch_open_jumps+swoffset);

#ifdef RT225_ROSTER
		/* v226: the button tables end at Smoke (14). Noob Saibot (17) has no special moves; the arcade never
		   put him under a player's control */
		if ((current_proc->pa8)->ochar<=FT_SMOKE)
#endif
		if (*(sw_ptr+(current_proc->pa8)->ochar) != NULL)
			(*(sw_ptr+(current_proc->pa8)->ochar))();		// address to jump to
	}

	process_suicide();						/* kill self if every gets back to this point */
}

/******************************************************************************
 Function: switch_queue(WORD swoffset,LONG *bqueue)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: WORD swoffset - switch offset (0-8)
			 LONG b_queue - array button queue to queue switch offset

 Returns: NONE

 Description:	adds a switch entry to the current queue
******************************************************************************/
void switch_queue(WORD swoffset,LONG *b_queue)
{
	LONG	index;

	index=b_queue[0];								/* next entry */
	b_queue[index++]=(LONG)((swoffset<<16)|tick);	/* stuff info, [switch,time] */

	if (index>=SQS+1) index=1;						/* update index, if end set to start */
	b_queue[0]=index;

	return;
}

/******************************************************************************
 Function: void shadow_p1p2(void)

 By: David Schwartz

 Date: Nov 1994

 Parameters: None

 Returns: None

 Description:	display shadows for player 1 and player 2
******************************************************************************/
void shadow_p1p2(void)
{
	if (f_shadows==1)							// shadows allowed?
	{
		shadow_code(p1_obj,p1_shadadj);

		shadow_code(p2_obj,p2_shadadj);

		cdb->ot_ptr++;								/* next priority level */
	}
}

/******************************************************************************
 Function: void pdie2(WORD pb0,WORD pb1,WORD pa3)

 By: David Schwartz

 Date: Feb 1995

 Parameters: pb0 - pstate
			 pb1 - PLAYER1 =0 PLAYER2=1
			 pa3 - switch open/close (0/1) (a3)

 Returns: None

 Description:	routine to die if the player who hit the button is not in game
******************************************************************************/
void pdie2(WORD pb0,WORD pb1,WORD pa3,WORD swoffset)
{
	WORD *pbutton;

	if (gstate==GS_UNLOCK_SMOKE)
		goto VS_SCREEN_BUTTON;

	if (pb0!=PS_ACTIVE)
		process_suicide();

	if (gstate==GS_VS)
	{
VS_SCREEN_BUTTON:

		if (pa3!=0)
		{
			pbutton=(pb1==PLAYER1_TYPE) ? *(last_switch_ram+swoffset*2):(*(last_switch_ram+swoffset*2))+1;	// "last ram to update "
			*pbutton=1;
		}

		process_suicide();
	}
	else
	{
		if (gstate!=GS_FIGHTING)
			process_suicide();
	}

	return;
}
