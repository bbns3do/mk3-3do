/******************************************************************************
 File: mkmain.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Main Game Flow Routines
******************************************************************************/
#include <win_port.h>

/* INCLUDES */
#include "system.h"

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkobj.h"
#include "psxcd.h"
#include "mkos.h"
#include "mkgame.h"
#include "mkinit.h"
#include "mkguys.h"
#include "mkr1.h"
#include "mkrepell.h"
#include "mkmain.h"
#include "mkutil.h"
#include "mkani.h"
#include "moves.h"
#include "mkmain.h"
#include "mksel.h"
#include "mkjoy.h"
#include "mkopt.h"
#include "mkdiag.h"
#include "mkamode.h"
#include "mkladder.h"
#include "mkscore.h"
#include "mktext.h"
#include "mkvs.h"
#include "mkfx.h"
#include "mkpal.h"
#include "mkfade.h"
#include "mkbonus.h"
#include "mkreact.h"
#include "mksound.h"
#include "mkend.h"
#include "mkhstd.h"
#include "mkfile.h"
#include "psxspu.h"
#include "psxsnd.h"
#include "mkbio.h"
#include "mkbuyin.h"
#ifdef RT201_PSEL
/* v201: the arena this build fights in, for the select screen's KOMBAT ZONE line (as set at round start below) */
WORD rt201_arena(void)
{
#if defined(RT201_ARENA)
	return RT201_ARENA;	/* a select program built on another arena's code, for this disc's arena */
#elif defined(RT172_KNOCK)
#include "knock179.h"
	return KNOCK_MOD_A;
#elif defined(RT182_SUBWAY)
	return BKGD_SUBWAY_MOD;
#elif defined(RT182_STREET)
	return BKGD_STREET_MOD;
#elif defined(RT179_BANK)
	return BKGD_BANK_MOD;
#elif defined(RT179_ROOF)
	return BKGD_ROOF_MOD;
#elif defined(RT199_PORTAL)
	return BKGD_HIDDEN_MOD;
#elif defined(RT245_KAHN)
	return BKGD_MOCKPIT_MOD;
#elif defined(RT198_PIT)
	return BKGD_PIT_MOD;
#elif defined(RT193_TEMPLE)
	return BKGD_TEMPLE_MOD;
#elif defined(RT176_BELL)
	return BKGD_BELL_MOD;
#elif defined(RT200_NOWALL)
	return BKGD_NOWALL_MOD;
#elif defined(RT172_TOWER)
	return BKGD_TOWER_MOD;
#elif defined(RT170_SOUL)
	return BKGD_SOUL_MOD;
#elif defined(RT168_BRIDGE)
	return BKGD_BRIDGE_MOD;
#else
	return BKGD_GRAVE_MOD;
#endif
}
#endif

/* local extern info */
extern FNTSETUP pf_15point_soff[];
extern FNTSETUP pf_entered[];
extern FNTSETUP pf_round_num[];
extern void *fl_entered[];
extern void *fl_finish[];
extern WORD LOADING_P[];

void force_char(void)
{
// Not used or working bogus
	return;
}

HSCORE factory_initials[]=
{
	{"MK4",10}, 		// 1
	{"WWF",9}, 			// 2
	{"NHL",9},  		// 3
	{"MK3",7},  		// 4
	{"MK2",6}, 			// 8
	{"MK1",6},  		// 5
	{"DOM",5},  		// 6
	{"CAR",5},  		// 7
	{"ROD",4}, 			// 9
	{"OFF",3}, 			// 10
	{"WIT",5}, 			// 11
	{"HOU",4}, 			// 12
	{"TTT",4}, 			// 13
	{"PKK",4}, 			// 14
	{"DAP",3} 			// 15
};

void ReadHighScores(int fileno)
{
	read(fileno,factory_initials,sizeof(factory_initials));
}

void WriteHighScores(int fileno)
{
	write(fileno,factory_initials,sizeof(factory_initials));
}

/******************************************************************************
 Function: void start_entry(WORD *pstate,WORD poffset)

 By: David Schwartz

 Date: Sept 1994

 Parameters: pstate - ptr to player state of whom start was pushed (a2)
			 poffset - (0=p1 1=p2) (a4)

 Returns: None

 Description:	Based on game start and/or player state react to the start button
				being pushed.
				1) start a new game
				2) barge into an existing game
				3) do nothing
				4) auto select player
******************************************************************************/
void start_entry(WORD *pstate,WORD poffset)
{
    extern void rt_boot(void);
#ifdef RT201_FIGHT
    extern unsigned long rt241_result;extern int rt252_once;
#endif
    f_start_pressed=1;
    if(gstate==GS_FIGHTING && *pstate==PS_ACTIVE) {
      if(f_pause || winner_status==3 || (clk_ones+clk_tens)==0)process_suicide();
      pause_setup(poffset);pause_hold(poffset);process_suicide();
    }
#ifdef RT201_FIGHT
    /* v273: do_pstate_jump, barge_game_start: the player who is not in presses Start during a fight: it ends here and both choose
       their fighters (6, launch/launch201.c; the ladder waits). Not once the match is won, and not against a kode's boss */
    if((gstate==GS_FIGHTING || gstate==GS_ROUND_INTRO) && *pstate!=PS_ACTIVE && !rt252_once && !f_pause && f_death==0
      && p1_bar && p2_bar && p1_matchw!=2 && p2_matchw!=2)
    {
      extern int rt251_swap;
      barge_in_message(1+((poffset!=PLAYER1_TYPE)^rt251_swap));
      rt241_result=6ul|(unsigned long)(diff&255)<<8|(unsigned long)curback<<16;
      stack_jump(rt_boot);
    }
#endif
    if(gstate==GS_AMODE || gstate==GS_GAMEOVER)stack_jump(rt_boot);
#ifdef RT201_SELPROG
    if(gstate==GS_PSEL && *pstate==0)		/* v250, v251: do_pstate_jump, start_a_game: whoever is not in joins on the select screen */
    {
      if(poffset==PLAYER1_TYPE)p1_wiar=p1_rwon=0;else p2_wiar=p2_rwon=0;
      dallobj(OID_R1);join_in_during_psel(pstate);
    }
#endif
#ifdef RT201_SELPROG
    if(gstate==GS_PSEL && *pstate==PS_PSEL)		/* v252: do_pstate_jump, auto select check: Start with up held, the cursor where it began: a random fighter */
    {
      extern void auto_player_select(void);
      int two=poffset!=PLAYER1_TYPE;PROCESS *p=process_exist(two ? PID_P2SEL:PID_P1SEL,-1);
      if(p && p->p_comp_flag==PC_CURSOR_LOOP && (two ? p2_char:p1_char)==(two ? FT_LK:FT_ST) && (swcurr.padvalue&(two ? MASK_JUP<<16:MASK_JUP)))
      {extern long rt252_field(void);extern short nrand(void);int n=(int)(rt252_field()&63);while(n--)nrand();	/* (nothing else stirs the numbers before the first pick) */
       fastxfer(p,auto_player_select);}
    }
#endif
    process_suicide();
}

void start_a_game(WORD *pstate,WORD poffset)
{
	WORD *pstate_tmp;

	idcomp_base=image_dcomp_buffer;			// reset buffer
	call_every_tick=NULL;					// dont call anything
	current_proc->procid=PID_MASTER;				/* i am the master game flow proc */

	/* sag3 */
	if (poffset==0) 								/* clear win in a row & total rounds won */
	{
		p1_wiar=p1_rwon=0;
		pstate_tmp=&p1_state;
	}
	else
	{
		p2_wiar=p2_rwon=0;
		pstate_tmp=&p2_state;
	}

	update_pmsg();

	if(gstate==GS_PSEL)
	{
		join_in_during_psel(pstate);
	}

GAME4:
	gstate=GS_PSEL;						/* game state = player select mode */
	*pstate_tmp=PS_PSEL;

	eliminate_buyins();

	match_init();
	player_select();

	if (count_active_players()==1 && f_freeplay==0)
		credits--;							// only 1 players, that going cost

	stack_jump(game_loop);
}

void game_loop(void)
{
    extern void rt_boot(void);
    stack_jump(rt_boot);
}

void round_loop(void)
{
	WORD pcount;

	check_battle_milestone();

	if ((pcount=count_active_players())==0)
	{
		stack_jump(game_over);
	}

	if (pcount !=2)
	{
		clear_combo_ram();
		gstate=GS_ROUND_INTRO;						/* game state: intro (1 player) */
		if (set_drone_ochar()==SYSTEM_CARRY_SET)
		{
			stack_jump(game_over);
		}
	}

PLAY2:
	/* play 1 round */
	f_play3=1;

	round_results=play_1_round();

#ifdef RT201_FIGHT
	{extern int rt252_once;extern void rt252_round_over(void);if(rt252_once)stack_jump(rt252_round_over);}
#endif
	if ( play3_pa14!=NULL )
	{
		stack_jump(play3_pa14);
	}
	else
	{
		stack_jump(play3);
	}
}

#ifdef RT201_FIGHT
unsigned long rt241_result;	/* v241: sent to the launcher as this program ends (rt/rt_boot.c) */
extern int rt252_kode,rt252_once;	/* v252: the launcher's E and X arguments (mkinit.c) */
int rt243_kred=-1;	/* v243: the one-player game's kredits (the launcher's C argument); -1: a test fight */
#endif
#ifdef RT201_FIGHT
/* v252: mkr1.c postw2(): "winner of this round battles ...". The round is over: the launcher starts the program with the other
   fighter (+32), and that one ends after one round: whoever lost the match is asked to go on, however it came out */
void rt252_round_over(void)
{
	extern int rt243_continue(int,int,int),rt248_kont(void),rt251_swap;int w;
	results_of_round(round_results);
	f_play3=0;f_thatsall=1;
	bonus_count();
	w=(p1_bar==0) ? 2:1;
	if(!rt252_once)rt241_result=(unsigned long)w|32ul|(unsigned long)((w==2 ? p2_wiar:p1_wiar)&255)<<8|(unsigned long)curback<<16;
	else{
		process_sleep(4);
		rt241_result=1ul|(rt243_continue(rt243_kred<0 ? rt248_kont():rt243_kred,2-rt251_swap,1) ? 16ul:0)|(unsigned long)curback<<16;
	}
	{ extern void rt_boot(void); stack_jump(rt_boot); }
}
#endif
void play3(void)
{
	WORD pcount;

	results_of_round(round_results);
	f_play3=0;
#if defined(RT245_KAHN) && defined(RT201_FIGHT)
	if (p1_matchw==2)			/* v245: results_of_round: Shao Kahn is beaten: his death (mkend.c), then back to the launcher */
	{
		extern void rt245_death(void),rt_boot(void);
		rt245_death();
		rt241_result=1ul|(unsigned long)(diff&255)<<8|(unsigned long)curback<<16;
		stack_jump(rt_boot);
	}
#endif

	if (p1_matchw==2 || p2_matchw==2)			/* anyone won 2 yet? */
	{
		inc_winners_wiar();
		update_win_counters();

		if ((clk_ones+clk_tens) != 0)			/* if time left, then allow finishing moves */
		{
#ifdef RT216_FINISH
			finish_him_sequence();				/* v216: "Finish him" and the finishers */
#else
			/* Fight-only prototype: no finishing-move phase. */
#endif
			set_winner_status();
		}
	}
PLAY7:
	f_thatsall=1;								/* flag: enough fighting already */
	bonus_count();

	if (p1_matchw!=2 && p2_matchw!=2)
	{
		stack_jump(round_loop);
	}

	end_of_match_chores();
#ifdef RT201_FIGHT
	{extern int rt250_two;		/* v250: two players: the winner's wins in a row in the level's place */
	 rt241_result=(unsigned long)winner_status|(unsigned long)((rt250_two ? winner_status==2 ? p2_wiar:p1_wiar:diff)&255)<<8|(unsigned long)curback<<16;}	/* v241 */
	/* v243: do_buyin and game_over (rt/rt_cont243.inc): winner 2 goes on, 3 is the end of the game */
	/* v251: two players: the loser is asked; +16: he plays again. One: 5: the other controller's player came in instead */
	{
		extern int rt243_continue(int,int,int),rt248_kont(void),rt250_two,rt251_swap;int k,who;
		if(rt250_two || (rt243_kred>=0 && winner_status!=1)){
			process_sleep(4);	/* do_buyin: "allow flash_msg to settle in" */
			who=rt250_two ? 3-winner_status:1+rt251_swap;
			k=rt243_continue(rt243_kred<0 ? rt248_kont():rt243_kred,who,rt250_two);
			if(rt250_two)rt241_result+=k ? 16:0;
			else if(!k)rt241_result=(rt241_result&~255ul)|3;
			else if(k!=who)rt241_result=(rt241_result&~255ul)|5;
		}
	}
#endif
	{ extern void rt_boot(void); stack_jump(rt_boot); }	/* 3DO: see rt_boot.c */

#ifndef RT225_LEAN	/* v225: never reached (tools/build_windows.py --keep-screens225): buy-ins, high scores, the ending */
	pcount=count_active_players();				// # of active players before buyin

	loser_in_buyin();								/* loser = buyin state */

	if ( pcount==1 && credits==0 && p1_state!=PS_ACTIVE && p2_state!=PS_ACTIVE)
	{
		check_enter_initials1();					// outta money for one player restart
		stack_jump(game_over);
	}

	check_enter_initials1();
	do_buyin();

	if (pcount!=1)
		check_enter_initials2();							/* if loser didn't buyin, check hstd */

	/* skip_inits */
	if (current_drone_a0()==SP_END)
	{
		stack_jump(game_over);
	}

	stack_jump(game_loop);
#endif /* RT225_LEAN */
}

#if 0
/******************************************************************************
 Function: void endurance_round(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	play an endurance round
******************************************************************************/
void endurance_round(void)
{
	return;
}
#endif

/******************************************************************************
 Function: void set_winner_status(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	set the winner status
******************************************************************************/
void set_winner_status(void)
{
	winner_status=(p1_bar==0)? 2:1;		// declare the winner
	return;
}

/******************************************************************************
 Function: void game_over(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	Game over routines
******************************************************************************/
char txt_gameover[]="GAME OVER";
void game_over(void)
{
    extern void rt_boot(void);
    stack_jump(rt_boot);
}

/******************************************************************************
 Function: void clear_combo_ram(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	clear combo ram stuff (briefcase)
******************************************************************************/
void clear_combo_ram(void)
{
	combo_1=combo_2=combo_3=0;
	combo_4=combo_5=combo_6=0;

	round_1_jsrp=round_23_jsrp=0;

	return;
}

/******************************************************************************
 Function: void game_init(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	Initialize variables for starting a game
******************************************************************************/
void game_init(void)
{
	curback=randu(9);							/* background 0 */

	f_secret=0;
	f_shadows=0;
	f_nosound=0;
	round_num=0;						/* round one !!! */
	winner_status=0;					/* no winner */
	coinflag=0;							/* flag: coin page not up */

	p1_xvel.pos=0;
	p1_obj=NULL;
	p1_proc=NULL;
	p1_state=0;
	p1_map.pos=0;
	p1_wiar=0;
	p1_rwon=0;

	p2_xvel.pos=0;
	p2_obj=NULL;
	p2_proc=NULL;
	p2_state=0;
	p2_map.pos=0;
	p2_wiar=0;
	p2_rwon=0;

	init_player_variables();

	return;
}

/******************************************************************************
 Function: void init_player_variables(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	Initialize variables for players 1 & 2
******************************************************************************/
__inline void init_player_variables(void)
{

	p1_matchw=p2_matchw=0;
	p1_perfect=p2_perfect=0;

	p1_button=p2_button=bt_null;			/* disable buttons */

	return;
}

/******************************************************************************
 Function: WORD play_1_round(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: 0 --> player 1 won round
		  1 --> player 2 won round
		  2 --> tied *
		  3 --> timeout (clock hit zero)

 Description:	Master process routine to play 1 round

	Note: Due to the arcade assembly code making this code reentrant at multiple spots
		  we have split the code up into small chunks so that we can keep the correct flow
******************************************************************************/
WORD play_1_round(void)
{
	call_every_tick=NULL;				//qwerty;

	send_code_a3(0);						// shut up all sounds

	play3_pa14=NULL;					// reset return func, if used, will be set in try_briefcase

	SET_GAME_STATE(GS_PFSETUP);

	if (gstate!=GS_AMODE)
	{
		murder_myoinit_score();					// amode = dont kill everyone
#ifdef RT161_GAMEPLAY
		{extern void process161_trim(void);process161_trim();}	/* v255: the last round's effects give their memory back */
#endif
	}

	/* play00 */
	object_initialize();
	force_char();

	p1_name_char=p1_char;
	p2_name_char=p2_char;

	setup_score_ram();

#if VS_OFF
	/* arcade display flow */
	DISPLAY_OFF;						// -VSON- remove if leave vs or ladder screen up
#endif


	if ( round_num==0 && f_load==0)
	{
		file_load_message(3);
	}

	if (p1_char==FT_MOTARO || p2_char==FT_MOTARO)
	{
		curback=BKGD_TOWER_MOD;		// play on motaros turf
	}
	else
	{
		if (p1_char==FT_SK || p2_char==FT_SK)
		{
			curback=BKGD_MOCKPIT_MOD;		// play on pit
		}
		else
		{
			if (p1_char==FT_NOOB || p2_char==FT_NOOB)
			{
				curback=BKGD_NOWALL_MOD;		// play on nowall balcony
			}
		}
	}

	/* playn */
	if (f_smoke==0) 			// adjustment is not set - this is special
	{
		if (p1_char==FT_SMOKE || p2_char==FT_SMOKE)
		{
			curback=BKGD_HIDDEN_MOD;		// play on hidden
		}
	}

#ifdef RT172_KNOCK
#include "knock179.h"
	/* v172: a match (round_num 0) starts in the Soul Chamber; after a knock-through the
	   original keeps curback on the Balcony for the following rounds. */
	{
		extern void rt172_use_bank(int);
#ifdef RT172_FORCE_THRU
		WORD before172=curback;
#endif
		if(round_num==0 || (curback!=KNOCK_MOD_A && curback!=KNOCK_MOD_B))curback=KNOCK_MOD_A;
		rt172_use_bank(curback);
#ifdef RT172_FORCE_THRU
		{extern volatile unsigned long rt172_hist[],rt63_bench[];int k=(int)(rt172_hist[0]++&7);
		 {extern unsigned long rt172_free(void);extern volatile unsigned long rt172[];if(round_num==1)rt172[11]=rt172_free();}
		 rt172_hist[1+k]=(rt63_bench[2]<<16)|((unsigned long)round_num<<8)|((unsigned long)(before172&15)<<4)|(unsigned long)curback;}
#endif
	}
#elif defined(RT182_SUBWAY)
	curback=BKGD_SUBWAY_MOD;
#elif defined(RT182_STREET)
	curback=BKGD_STREET_MOD;
#elif defined(RT179_BANK)
	curback=BKGD_BANK_MOD;
#elif defined(RT179_ROOF)
	curback=BKGD_ROOF_MOD;
#elif defined(RT199_PORTAL)
	curback=BKGD_HIDDEN_MOD;
#elif defined(RT245_KAHN)
	curback=BKGD_MOCKPIT_MOD;
#elif defined(RT198_PIT)
	curback=BKGD_PIT_MOD;
	{extern int rt198_fall;extern void rt198_fall_release(void),rt198_tail_load(void);rt198_fall=0;rt198_fall_release();rt198_tail_load();}	/* v198: the fall's files go, planes 1 and 2 come back */
#elif defined(RT193_TEMPLE)
	curback=BKGD_TEMPLE_MOD;
#elif defined(RT176_BELL)
	curback=BKGD_BELL_MOD;
	rt176_fall=0;		/* v176: a tower-fall fatality ends the round */
#elif defined(RT200_NOWALL)
	curback=BKGD_NOWALL_MOD;
#elif defined(RT172_TOWER)
	curback=BKGD_TOWER_MOD;
#elif defined(RT170_SOUL)
	curback=BKGD_SOUL_MOD;
#elif defined(RT168_BRIDGE)
	curback=BKGD_BRIDGE_MOD;
#elif defined(RT122_GRAVE)
	curback=BKGD_GRAVE_MOD;
#endif
	/* playm */
	do_background(curback);				// -VSON- need to adjust for process sleep

	round_init();
	update_knotches();
	update_pmsg();
	update_win_counters();
	SHOW_SCORES;

	/* load fight sound effects */
	sound_module_load(SMOD_FIGHT);

	CREATE(PID_REPELL,repell);
	CREATE(PID_SCROLL,scroller);

	setup_players();
	start_shadows();

	f_load=0;
#ifdef RT201_FIGHT
	{extern int rt243_hold;rt243_hold=0;}	/* v243: the ladder's picture goes, the round fades in */
#endif
	DISPLAY_OFF;

//	psxcd_seek_for_play_at((f_music==0)?TRK_FIGHT:get_background_tune(),(f_no_sfx==0)?2:300);
//	psxcd_play_at((f_music==0)?TRK_FIGHT:get_background_tune(),cd_vol_tbl[f_music],(f_no_sfx==0)?2:300);
#ifdef RT167_SOUND
	/* v167: the Win95 build only started the round tune at music level 1 (its
	   options screen clamps the level); our default is 2 */
	if ( f_music!=0 )
#else
	if ( f_music==1 )
#endif
		psxcd_play_at_andloop(get_background_tune(),cd_vol_tbl[f_music],0,0,get_background_tune(),cd_vol_tbl[f_music],450,3000);


	SET_GAME_STATE(GS_ROUND_INTRO);

	if (gstate!=GS_AMODE)
	{
#ifndef RT225_LEAN	/* v225: the kombat kodes are entered on the VS screen, which this port does not show */
		try_briefcase();
		do_round_jsrps();
#elif defined(RT201_FIGHT)	/* v252: it comes with its number from the VS screen's program (launch/versus252.c) */
		if(rt252_kode){stuff_round_123((WORD)rt252_kode);rt252_kode=0;}
		do_round_jsrps();
#endif
	}

PLAY1A:
	f_sync=0;
	CREATE(PID_FX,round_intro_fx);
	process_sleep(1);

#if MK_EJBBUG
	if (f_fastrun!=0)
		goto SKIP_INTRO;
#endif

	fast_fadein_jsrp(0x020);

	while ( f_sync==0 )
		process_sleep(1);

SKIP_INTRO:
#if MK_EJBBUG
	DISPLAY_ON;
#endif

POST_SEC_TRASH:

	/* cheat code */
	if (f_nopower)
		p1_bar=p2_bar=1;

	/* cheat code */
	if (f_one_win)
		p1_matchw=p2_matchw=1;

	return(master_mercy_entry());
}

WORD master_mercy_entry(void)
{
	f_start=1;								/* flag: start fighting !! */
#ifdef RT208_SHAKETEST
	{extern void shake_a11(WORD,WORD);shake_a11(4,0x7fff);}   /* v208 test: the world shakes the whole round */
#endif

	if (gstate==GS_AMODE)
		process_suicide();

	/* clock countdown */
	SET_GAME_STATE(GS_FIGHTING);

	clk_ones=clk_tens=CLOCK_INIT_DIGIT;					/* set clock */

	while (TRUE)
	{
CLOCK3:
#ifndef RT206_FPSCLOCK
		update_clock_ones(entry_12,clk_ones);
#endif

		if (clk_tens<2)
			tsound(0x17);							/* tick sound */
CLOCK5:
		if (clk_ones+clk_tens!=0)
		{
			(*(LONG *)((char *)&(current_proc->pa8) + (sizeof(current_proc->pa8) > sizeof(LONG) ? sizeof(current_proc->pa8) - sizeof(LONG) : 0)))=CLOCK_SPEED;					/* clock speed counter */
			do
			{
CLOCK4:
				process_sleep(3);							/* sleep */
#ifdef RT206_FPSCLOCK
				/* v206 hardware tests: the round clock shows frames drawn per second instead of the time */
				{extern int rt206_fps(void);int f=rt206_fps();   /* 0..60: 60 fields a second at most */
				 /* v208: 40 rows lower than the clock, below the health bars: TVs crop the top rows (overscan) */
				 update_clock_digit(entry_12,CLOCK_ONES_X,CLOCK_ONES_Y+40,(WORD)(f%10));update_clock_digit(entry_11,CLOCK_TENS_X,CLOCK_TENS_Y+40,(WORD)(f/10));}
#endif

				if (p1_bar==0 || p2_bar==0)
				{
					/* round_is_over */
					killfx();
					weed_out_cheaters();

					if (p1_bar==p2_bar)						/* tie game */
						return(ROUND_P1_P2_TIE);

					if (p1_bar>p2_bar)						/* p1 or p2 won */
						return(ROUND_P1_WON);
					else return(ROUND_P2_WON);
				}
			} while (--((*(LONG *)((char *)&(current_proc->pa8) + (sizeof(current_proc->pa8) > sizeof(LONG) ? sizeof(current_proc->pa8) - sizeof(LONG) : 0)))) !=0);

			if (!f_no_clock)
				clk_ones--;

			if (clk_ones<0)
			{
				clk_ones=CLOCK_INIT_DIGIT;
#if CLOCK_ON
				if (!f_no_clock)
					clk_tens--;
#endif
#ifndef RT206_FPSCLOCK
				update_clock_tens(entry_11,clk_tens);
#endif
			}
		}
		else
		{
			/* round_timeout */
			clk_ones=clk_tens=0;					// zero clock

			/* prend */
			killfx();
			weed_out_cheaters();
			return(ROUND_TIMEOUT);
		}
	}
}

/******************************************************************************
 Function: void results_of_round(WORD results)

 By: David Schwartz

 Date: Sept 1994

 Parameters: results - results of round of fight

 Returns: None

 Description:	Acts on the results of the round based on:
		results =
			0 - player 1 won
			1 - player 2 won
			2 - tied
			3 - timeout (clock hit zero)
******************************************************************************/
void results_of_round(WORD results)
{
	if (results==ROUND_TIMEOUT)
	{
		f_thatsall=1;							// flag: enough fighting already
		print_timeout_msg();

		/* round_is_over */
		killfx();
		weed_out_cheaters();

		if (p1_bar==p2_bar)						/* tie game */
			results=ROUND_P1_P2_TIE;
		else results=(p1_bar>p2_bar) ? ROUND_P1_WON:ROUND_P2_WON;		/* p1 or p2 won */
	}

	switch (results)
	{
		case ROUND_P1_P2_TIE:
			return;
			break;
		case ROUND_P1_WON:
			winner_status=1;						// winner status=player 1
			p1_matchw++;							// add to his match wins
			p1_rwon++;								// add to his total rounds won
			break;
		case ROUND_P2_WON:
			winner_status=2;						// winner status=player 2
			p2_matchw++;							// add to his match wins
			p2_rwon++;								// add to his total rounds won
 			break;
	}

	/* results_retp */
	update_knotches();

//WIN95: FORCE ENDING 
//	shao_kahn_death_fx();

	if (winner_status==1)
	{
		if (p1_matchw!=2 || p1_state!=PS_ACTIVE || count_active_players()==2)
			return;
	}
	else
	{
		if (p2_matchw!=2 || p2_state!=PS_ACTIVE || count_active_players()==2)
			return;
	}

	if (map_start==NULL)
		return;

	if (*(map_start+map_position+1)!=SP_END)
		return;							// player hasn't beat game yet

	/* game_finished */
	reset_map_variables();

	gstate=GS_GAMEOVER;						/* game over */

#ifndef RT216_STAGES
	shao_kahn_death_fx();					/* v216: no Shao Kahn in this build */
#endif
}

/******************************************************************************
 Function: void master_proc_mercy(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	mercy process
******************************************************************************/
void master_proc_mercy(void)
{
	f_start=f_thatsall=0;				// dont finish fight yet

	if (p1_bar!=0)
	{
		/* player 1 is the mericful one */
		current_proc->a10=p1_char;
		if (p1_wiar!=0)
			p1_wiar--;				// take "win in a row" from the winner
	}
	else
	{
		/* player 2 is the mericful one */
		current_proc->a10=p2_char;
		if (p2_wiar!=0)
			p2_wiar--;				// take "win in a row" from the winner
	}

	/* merc3 */
	restore_power(&p1_bar,&p2_matchw);
	restore_power(&p2_bar,&p1_matchw);			// more power to the loser

	if (clk_tens<4)
		clk_tens=4;				// make sure enough time to fight

	/* merc4 */
	update_knotches();
	update_pmsg();
	update_win_counters();
	SHOW_SCORES;

	/* fade down tune to prevent popping */
  	psxspu_start_cd_fade(FADE_TIME*2,0);

#ifdef RT216_FINISH
	{extern void rt_cels_load(const char *binname);rt_cels_load("FXDATA\\MERCY.BIN");}	// v224: the MERCY picture's cel (its pixels are no longer in the fight data)
#endif
	(create_fx(FX_MERCY))->a10=current_proc->a10;			// pass merciful character

	gstate=GS_ROUND_INTRO;				// game state: intro;
	process_sleep(0x40);

	fastxfer(p1_proc,mercy_start);
	fastxfer(p2_proc,mercy_start);			// both players in stance animation

	process_sleep(0x40);

	winner_status=0;

	round_results=current_proc->a10=master_mercy_entry();
	stack_jump(play3);
}

void restore_power(WORD *pa5,WORD *pa6)
{
	if (*pa5==0)
	{
		*pa5=5;			// restore a little power
		*pa6=1;			// match wins = 1
	}

	return;
}

void mercy_start(void)
{
	back_to_normal();
	face_opponent(current_proc->pa8);
	disable_all_buttons;
	wait_for_start();
	reaction_exit(current_proc->pa8);
}

/******************************************************************************
 Function: void check_enter_initials(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	check if its time to enter initials, if so
				setup variables and call the routine
******************************************************************************/
#ifndef RT225_LEAN
void check_enter_initials1(void)
{
	if (p1_state==0 || p2_state==0)
		return;

	check_enter_initials2();
}

void check_enter_initials2(void)
{
	if ( (p1_state+p2_state)==0 )
		return;								// nobody playing anymore = no initials

	if (p1_state!=PS_ACTIVE || (p1_state==PS_ACTIVE && p2_state!=PS_BUYIN))
	{
		if ( does_a0_cut_it(p1_wiar)==SYSTEM_CARRY_SET )
		{
	 		/* cei1, p1 enter initals */
	 		current_proc->pdata.p_flags=0;
	 		(*(ADDRESS *)((char *)&(current_proc->pdata.p_anitab) + (sizeof(current_proc->pdata.p_anitab) > sizeof(ADDRESS) ? sizeof(current_proc->pdata.p_anitab) - sizeof(ADDRESS) : 0)))=p1_wiar;
	 		enter_initials();
	 		return;
		}
	}

	if ( p2_state!=PS_ACTIVE || (p2_state==PS_ACTIVE && p1_state!=PS_BUYIN))
	{
		if (does_a0_cut_it(p2_wiar)==SYSTEM_CARRY_SET)
		{
		 	/* cei2, p2 enter initals */
	 		current_proc->pdata.p_flags=1;
	 		(*(ADDRESS *)((char *)&(current_proc->pdata.p_anitab) + (sizeof(current_proc->pdata.p_anitab) > sizeof(ADDRESS) ? sizeof(current_proc->pdata.p_anitab) - sizeof(ADDRESS) : 0)))=p2_wiar;
	 		enter_initials();
	 		return;
		}
	}

	return;
}
#endif /* RT225_LEAN */

/******************************************************************************
 Function: void match_init(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	setup match
******************************************************************************/
void match_init(void)
{
	round_23_jsrp=0;
	clear_combo_ram();
}

/******************************************************************************
 Function: void round_init(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	Initialize things at the start of a round
******************************************************************************/
void round_init(void)
{
	int loop;
#ifdef RT112_COMBAT
    extern void rt112_begin_round(void);
    rt112_begin_round();
#endif

	round_num++;						/* next round */

	if (++c_three >= 4)					/* keep track of 1-2-3 */
		c_three=1;

	/* initialize switch queue ram */
	p1_bcq[0]=(LONG)(1);					/* set ptr to first entry */
	p1_jcq[0]=(LONG)(1);					/* set ptr to first entry */
	p1_boq[0]=(LONG)(1);					/* set ptr to first entry */
	p1_joq[0]=(LONG)(1);					/* set ptr to first entry */

	p2_bcq[0]=(LONG)(1);					/* set ptr to first entry */
	p2_jcq[0]=(LONG)(1);					/* set ptr to first entry */
	p2_boq[0]=(LONG)(1);					/* set ptr to first entry */
	p2_joq[0]=(LONG)(1);					/* set ptr to first entry */

	for (loop=1;loop<=SQS;loop++)
	{
		p1_bcq[loop]=0;
		p1_jcq[loop]=0;
		p1_boq[loop]=0;
		p1_joq[loop]=0;

		p2_bcq[loop]=0;
		p2_jcq[loop]=0;
		p2_boq[loop]=0;
		p2_joq[loop]=0;
	}

	recharge_bars();					/* set strength for players */

	clk_ones=clk_tens=9;				/* set clock */

	zero_round_init_words();

	zero_round_init_longs();

	/* rinit5 */
	l_sz_decoy[0]=0;
	l_sz_decoy[1]=0;
	l_morph[0]=0;
	l_morph[1]=0;
	l_slide[0]=0;
	l_slide[1]=0;
	l_liazap[0]=0;
	l_liazap[1]=0;
	l_net[0]=0;
	l_net[1]=0;
	l_angle[0]=0;
	l_angle[1]=0;
	f_aabuse=0;
	f_upcut_rec=0;
	f_unlim_run=0;
	lem4[0]=0;
	lem4[1]=0;
	l_jaxzap2[1]=0;
	l_jaxzap2[0]=0;
	l_empty6[0]=0;
	l_empty6[1]=0;
	l_empty7[0]=0;
	l_empty7[1]=0;
	l_empty8[0]=0;
	l_empty8[1]=0;

	f_victory_start=0;
	f_no_bonus=0;

	CREATE(PID_FLASHER,flash_pmsg);

	return;
}

/******************************************************************************
 Function: void round_intro_fx(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	Announce the start of a round and give clues away if needed
******************************************************************************/
void round_intro_fx(void)
{
	create_fx(FX_CHARGE_BARS);

//**********************************************************
#if 0
	/* starts the round # phrase */
	if (round_num<=4)
	{
		psxcd_seek_for_play_at(triple_sndtab[0x11+round_num-1],2);
		print_round_num();

#if _CD_VERSION_==1
		while (psxcd_elapsed_sectors()<150)
			process_sleep(1);
#endif
	}
	else
	{
		lm_printf_p1(pf_round_num,round_num);
		process_sleep(0x30);
	}
#endif
//**********************************************************

		//-DHS-psxcd_seek_for_play_at(get_background_tune(),2);
		print_round_num();

//**********************************************************
//WIN95:
//#if _CD_VERSION_==1
//		while (psxcd_seeking_for_play() )
//			process_sleep(1);
//#endif
//
//		if ( f_music==0 )
//			play_generic_stream(TRK_FIGHT);
//		else 
//			psxcd_play_at_andloop(get_background_tune(),cd_vol_tbl[f_music],(f_no_sfx==0)?2:300,0,get_background_tune(),cd_vol_tbl[f_music],450,3000);
		//psxcd_play_at(get_background_tune(),cd_vol_tbl[f_music],(f_no_sfx==0)?2:300);
//**********************************************************
		tsound(0x10);

		process_sleep(0x10);

#if _CD_VERSION_==1
		while (psxcd_elapsed_sectors()==0)
			process_sleep(1);
#endif

		create_fx(FX_FIGHT_INTRO);

		dallobj(OID_TEXT);						// erase round #

	process_suicide();
}

/******************************************************************************
 Function: void print_round_num(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	prints the round number
******************************************************************************/
void print_round_num(void)
{
	short i=0;
#ifdef RT53_SHOWCASE
    {extern void rt_fixed53_showcase(void);rt_fixed53_showcase();}
#endif
	//if (round_num<=4)
	//	triple_sound(round_num+0x10);		// speech: ROUND #

	lm_printf_p1(pf_round_num,round_num);

#if 0
#if _CD_VERSION_==1
		while (psxcd_seeking_for_play() )
		{
			process_sleep(1);
			i++;
		};
#endif

		play_generic_stream(triple_sndtab[0x11+round_num-1]);

#if _CD_VERSION_==1
		while (psxcd_elapsed_sectors()==0)
		{
			process_sleep(1);
			i++;
		}
#endif

	if ( i<30 )
		process_sleep(30-i);
#endif

	process_sleep(0x30);

	//dallobj(OID_TEXT);						// erase round #

	return;
}

/******************************************************************************
 Function: void check_battle_milestone(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: None

 Description:	check for special event conditions as follows:
		1)	must be 2 player game
		2)	must be on battle 100
		3)  must be in round 1

******************************************************************************/
void check_battle_milestone(void)
{
	WORD ta0,ta1;
#ifndef RT225_LEAN	/* v225: a fight program plays one match: no 100th two-player battle, no hidden game */

	if (count_active_players()==2 && battle_num==100 && round_num==0)
	{
		ta0=p1_state;
		ta1=p2_state;
		hidden_game_load();				// take it away mark & kent
		murder_myoinit();
		p1_state=ta0;
		p2_state=ta1;
	}
#endif

	return;
}

/******************************************************************************
 Function: void weed_out_cheaters(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	Jump to GAME OVER if:
			a.	Both players are at full strength
			b.	5th or later round
******************************************************************************/
void weed_out_cheaters(void)
{
	if (((p1_bar+p2_bar)==FULL_STRENGTH*2) || round_num>=5)
	{
 		/* weed6 */
 		stack_jump(game_over);
	}

	return;
}

/******************************************************************************
 Function: void zero_round_init_words(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	initializes vars for a round to 0 (WORD type only)
******************************************************************************/
void zero_round_init_words(void)
{
	round_1_jsrp=0;
	f_sans_throws=0;
	f_sans_block=0;
	f_shadows=0;
	f_fade=0;
	f_dark=0;
	f_norepell=0;
	tick=0;
	f_timeout=0;
	winner_status=0;
	f_start=0;
	f_novel=0;
	f_death=0;
	f_final_act=0;
	f_warnsound=0;
	f_thatsall=0;
	c_goro_dummy=0;
	c_kahn_dummy=0;
	f_pause=PAUSE_CLEAR;
	f_superjumps=0;
	f_no_combos=0;
	f_no_special_moves=0;
	f_p1_half_damage=f_p2_half_damage=0;
	return;
}

/******************************************************************************
 Function: void zero_round_init_longs(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	initializes vars for a round to 0 (LONG type only)
******************************************************************************/
void zero_round_init_longs(void)
{
	int i;

	for (i=0;i<HQS;i++)
		p1_hitq[i]=p2_hitq[i]=0;

	l_hp[0]=l_hp[1]=0;
	l_lp[0]=l_lp[1]=0;
	l_block[0]=l_block[1]=0;
	l_hk[0]=l_hk[1]=0;
	l_lk[0]=l_lk[1]=0;

	p1_xvel.pos=p2_xvel.pos=0;

	return;
}

/******************************************************************************
 Function: WORD count_active_players(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: # of active players

 Description:	Determines number of human players in game
******************************************************************************/
__inline WORD count_active_players(void)
{
	WORD i=0;

	if (p1_state==PS_ACTIVE)
		i++;

	if (p2_state==PS_ACTIVE)
		i++;

	return(i);
}

/******************************************************************************
 Function: WORD set_drone_ochar(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: SYSTEM_CARRY_SET - end of game reached
		  SYSTEM_CARRY_CLR  - end of game not reached

 Description:	Determines who is the next drone opponent based on the player
				up's map position
******************************************************************************/
WORD set_drone_ochar(void)
{
	WORD *pchar;
	WORD ta0;
	WORD i;

	pchar=drone_char_point_a6();
	ta0=current_drone_a0();

	if (ta0==SP_END)
		return(SYSTEM_CARRY_SET);

	*pchar=ta0;
	return(SYSTEM_CARRY_CLR);
}


WORD *drone_char_point_a6(void)
{
	if (who_is_alone()==1)
	{
		return(&p2_char);
	}
	else
	{
		return(&p1_char);
	}
}

WORD current_drone_a0(void)
{
	{ extern int rt_opponent(void); return rt_opponent(); }	/* 3DO test: forced opponent (developers' hook below) */
	if (map_start==NULL)
		return(0);

//WIN95: Force charater
//	return FT_SK;
//	return FT_MOTARO;
	return(*(map_start+map_position));		// next "enemy offset" to battle with
}

/******************************************************************************
 Function: WORD who_is_alone(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: 1 ----> player 1 is the only human
		  2 ----> player 2 is the only human

 Description:	Determines which player is human
******************************************************************************/
WORD who_is_alone(void)
{
	if (p1_state==PS_ACTIVE)
	{
		if (p2_state==PS_ACTIVE)					/* error if player 2 active */
			while (TRUE);
		return(1);
	}
	else if (p2_state==PS_ACTIVE)
			return(2);

	return(1);
}

/******************************************************************************
 Function: void inc_winners_wiar(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	Increment winners (WIAR variable)
******************************************************************************/
void inc_winners_wiar(void)
{
	WORD *pstate,*pwiar;

	if ((winner_status-1)!=0)
	{
		pstate=&p2_state;					/* player 2 wins in a row  */
		pwiar=&p2_wiar;
	}
	else
	{
		pstate=&p1_state;					/* player 1 wins in a row  */
		pwiar=&p1_wiar;
	}

	if (*pstate!=PS_ACTIVE)					/* winner active (ie..human)??? */
		*pwiar=0;							/* nope... */
	else (*pwiar)++;						/* human get another win in a row */
}

/******************************************************************************
 Function: void is_finish_him_allowed(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: SYSTEM_CARRY_SET - allow finish him
 		  SYSTEM_CARRY_CLR - disallow finish him

 Description:	handle things for FINISH HIM
******************************************************************************/
WORD is_finish_him_allowed(void)
{
	switch (p1_char)
	{
		case FT_MOTARO:
		case FT_SK:
		case FT_NOOB:
			return(SYSTEM_CARRY_CLR);
			break;
	}

	switch (p2_char)
	{
		case FT_MOTARO:
		case FT_SK:
		case FT_NOOB:
			return(SYSTEM_CARRY_CLR);
			break;
	}

	if ((clk_ones+clk_tens)==0)
		return(SYSTEM_CARRY_CLR);	// no time left
	else return(SYSTEM_CARRY_SET);

}

/******************************************************************************
 Function: void finish_him_sequence(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	handle things for FINISH HIM
******************************************************************************/
#if defined(RT249_ONEBUTTON) && defined(RT216_FINISH)
/* v217 test discs: one-button finishers (the pause screen's low punch switches them). While "FINISH HIM"
   is up and player 1 has won, one action button starts a finisher, with the fighters moved to the
   distance its real input asks for (moves.c q_close_fatal, q_half_screen_fatal, q_lao_hat_fatal,
   q_mercy_req); the real inputs still work as well.
     high punch: fatality 1      low punch: fatality 2
     high kick: the stage fatality (the Pit, the Bell Tower, the Subway)
     low kick: mercy (in round 3, when each fighter has won a round); after a mercy, the animality
     block: the babality          run: the friendship (v224) */
extern void do_fatality_1(void),do_fatality_2(void),do_pit_fatality(void),do_mercy(void);
static void rt217_place(short d)	// the two fighters d apart about the screen's middle, each on its own side
{
	short mid=worldtlx.u.intpos+160,s=(p1_obj->oxpos.u.intpos<=p2_obj->oxpos.u.intpos)?-1:1;
	p1_obj->oxpos.u.intpos=mid+s*(d/2);
	p2_obj->oxpos.u.intpos=mid-s*(d-d/2);
	p1_obj->oxvel.pos=p2_obj->oxvel.pos=0;	// v240: and there they stay
}
/* v228: how far apart each fighter's finishers start, in the middle of the range the game asks for (moves.c q_*):
   fatality 1, fatality 2, animality, friendship, in pixels, SCX(8*n) worked out here: with a table SCX would need the floating-point library; 0: anywhere */
static const short rt228_dist[15][4]=
{
	{121,44,44,0},		// Kano: laser half screen
	{0,185,44,0},		// Sonya: kiss anywhere, crushing bubble far
	{44,185,44,0},		// Jax: grows far away
	{44,153,44,140},	// Nightwolf: axe to the sky
	{121,44,44,0},		// Sub-Zero: ice blow half screen
	{224,44,83,0},		// Stryker: taser from the far side
	{44,89,0,0},		// Sindel: hair
	{96,179,44,166},	// Sektor: crusher, flame
	{44,0,44,0},			// Cyrax: helicopter anywhere
	{0,57,44,0},			// Kung Lao: tornado anywhere, hat
	{128,44,0,0},		// Kabal: inflator
	{44,44,44,0},			// Sheeva
	{44,44,108,0},		// Shang Tsung
	{0,0,89,0},		// Liu Kang
	{185,108,179,179}	// Smoke: bombs the Earth from the far side; arm
};
void rt217_onebutton(void)
{
	extern unsigned long rt217_cfg;
	int two=p1_bar==0;							// v273: player 2 has won: his buttons
	PROCESS *me=two ? p2_proc:p1_proc,*him=two ? p1_proc:p2_proc;
	WORD was=two ? swcurr.u.p2pad:swcurr.u.p1pad,now,n;
	short dist=-1;
	void (*func)(void)=0;
	int wait=0;
	WORD act=me->pdata.p_action,had;		// v240: what the winner is doing, and was doing a tick ago
	while (winner_status==3 && f_death==0)
	{
		process_sleep(1);
		had=act;act=me->pdata.p_action;
		now=two ? swcurr.u.p2pad:swcurr.u.p1pad;n=now&~was;was=now;
		if (!(rt217_cfg&(1ul<<30)) || (two ? p2_state:p1_state)!=PS_ACTIVE || (two ? p1_bar:p2_bar)!=0 || (two ? p2_bar:p1_bar)==0)
			continue;			// switched off, or the winner is not a player
#ifndef RT235_OLD
		if (act==ACT_COMBO || (act==had && (act==ACT_ELBOW || act==ACT_KNEE)))
			continue;			// v235: the presses of the combo that won the match ask for no finisher
#endif
		if (act!=had)			// v240: a press in the last ticks of that combo becomes a punch or kick right after it: that asks too
		{
			if (act==ACT_HIPUNCH) n|=MASK_JHIP;
			else if (act==ACT_LOPUNCH) n|=MASK_JLOP;
			else if (act==ACT_HIKICK) n|=MASK_JHIK;
			else if (act==ACT_LOKICK) n|=MASK_JLOK;
		}
		if (func==0 && n)
		{
			WORD who=(two ? p2_obj:p1_obj)->ochar;const short *d=rt228_dist[who>FT_SMOKE?0:who];
#define D228(k) (d[k]?d[k]:-1)
			if (n & MASK_JHIP) {func=do_fatality_1;dist=D228(0);}
			else if (n & MASK_JLOP) {func=do_fatality_2;dist=D228(1);}
			else if ((n & MASK_JHIK) && (curback==BKGD_PIT_MOD || curback==BKGD_BELL_MOD || curback==BKGD_SUBWAY_MOD))
				{func=do_pit_fatality;dist=SCX(0x38);}
			else if ((n & MASK_JLOK) && f_mercy==0 && p1_matchw && p2_matchw)
				{func=do_mercy;dist=SCX(0xa8);}
			else if ((n & MASK_JLOK) && f_mercy!=0)
				{extern void do_animality(void);func=do_animality;dist=D228(2);}	// v224: the animality, after a mercy
			else if (n & MASK_JBLOCK)
				{extern void stat_do_babality(void);func=stat_do_babality;dist=-1;}	// v224: the babality
			else if (n & MASK_JRUN)
				{extern void do_friendship(void);func=do_friendship;dist=D228(3);}	// v224: the friendship
			wait=0;
		}
		/* start it once he is standing (a move under way finishes first), while the time lasts */
		/* v240: and once the loser is on his feet and dizzy, not still falling. The press also throws an ordinary
		   punch or kick: it is cut off here, since landing on a dizzy man it would end the chance */
		if (func && (him->pdata.p_flags & PM_SITDUCK) && (act==ACT_STANCE || (act>=ACT_HIPUNCH && act<=ACT_ELBOW)
			|| act==ACT_SWEEP || act==ACT_UPPERCUT))
		{
			if (dist>=0) rt217_place(dist);
			me->pdata.p_action=ACT_STANCE;	// v240
			fastxfer(me,func);
			break;
		}
		if (func && ++wait>160) func=0;
	}
	process_suicide();
}
#endif

void finish_him_sequence(void)
{
	WORD fatal_timer;

	if (is_finish_him_allowed()==SYSTEM_CARRY_CLR)
		return;

	{	/* v254: the winning move, if it still goes on: a combo or a special move, not a single punch */
		PROCESS *won=(p1_bar==0) ? p2_proc:p1_proc;
		WORD act=won->pdata.p_action;

		rt254_dizzy=0;
		rt254_move=(((act & 0xff00)==ACT_ATTACKS && act!=ACT_HIPUNCH && act!=ACT_LOPUNCH) || (act & 0xff00)==ACT_BODY_PROPELL
			|| (act & 0xff00)==(ACT_SWEEP_SD & 0xff00) || act==ACT_BODYSLAM || act==ACT_BACKBREAK) ? won:0;
	}
	winner_status=3;						// flag: finish him mode

	f_no_special_moves=0;					// allow fatalities to happen
#if defined(RT249_ONEBUTTON) && defined(RT216_FINISH)
	CREATE(PID_FX,rt217_onebutton);		// v217 test discs: one-button finishers
#endif

#ifdef RT161_GAMEPLAY
	{extern void process161_trim(void);process161_trim();}	/* v255: room for the finisher */
#endif
	finish_him_or_her();

	fatality_wait(0x28);

	/* over? */
	if (f_thatsall==0)
	{
		//play_finish_tune();							// proper "finish him" tune

		fatal_timer=fatality_wait(0x80);

		/* check if fatality started */
		if (fatal_timer!=0)
		{
			fatal_timer=0x40*8;
			do
			{
				process_sleep(1);		// wait until death blow complete or time up
			}
			while((f_death!=-1) && (--fatal_timer>0));
		}
	}

	return;
}

/******************************************************************************
 Function: WORD fatality_wait(WORD waittime)

 By: David Schwartz

 Date: Oct 1994

 Parameters: waittime - max time i will wait

 Returns: timed out = 0
		  fatality started > 0

 Description:	wait around for the FATALITY to start
******************************************************************************/
WORD fatality_wait(WORD waittime)
{
	do
	{
		current_proc->p_comp_flag=PC_FATAL_WAIT;
		process_sleep(1);
		current_proc->p_comp_flag=PC_CLEAR;

		/* fatality_waiting */
		if (f_death!=0)					// death blow happened
			return(waittime);

		if (f_thatsall!=0)				// ran outta game time
			return(0);

		if (f_unlim_fatal && f_victory_start==0)				// unlimited time, keep timer big
			waittime=20;

	}
	while(--waittime != 0);

	return(0);
}

/******************************************************************************
 Function: void end_of_match_chores(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	do this when a match is over (2 out of 3)
******************************************************************************/
void end_of_match_chores(void)
{
	curback=(curback<MAX_BACKGROUNDS-1) ? curback+1:0;		// match over --> next bkgnd

	battle_num++;											// next battle please !!

	round_num=c_three=f_mercy=0;

	dallobj(OID_TEXT);										// erase msg

	p1_matchw=p2_matchw=p1_perfect=p2_perfect=0;			// reset match wins and perfect for both dudes

	adv_winner_map();										// winner: move on!!
	diff_adjust();											// end of round diff adjust

	/* check "winning streak" reset counter, -SONY- needed for arcade only */

	return;

}

/******************************************************************************
 Function: void loser_in_buyin(void)

 By: David Schwartz

 Date: Nov 1994

 Parameters: None

 Returns: None

 Description:	stick loser in buyin state
******************************************************************************/
void loser_in_buyin(void)
{
	WORD *pstate;

	pstate=(winner_status==1)? &p2_state:&p1_state;

	if (*pstate==PS_ACTIVE)			// loser a human
		*pstate=PS_BUYIN;			// loser = human --> he is in buyin mode

	return;
}

/******************************************************************************
 Function: void print_timeout_msg(void)

 By: David Schwartz

 Date: Nov 1994

 Parameters: None

 Returns: None

 Description:	when a round times out we call this to interupt things & print "TIMES UP"
******************************************************************************/
char txt_times_up[]="TIME IS UP";
void print_timeout_msg(void)
{
	PROCESS *ptemp;

	send_code_a3(0);				// stop music

	//send_code_a3(ST_SZ_ICE_UP);			// gong

	f_novel=f_timeout=1;

	scrolly.pos=0;
	stop_scrolling();

	MURDER;

	p15_centered(txt_times_up,SCX(0xc8),SCY(0x38)+16);

	/* rto6 */
	process_sleep(0x50);

	dallobj(OID_FX);

	return;
}

/******************************************************************************
 Function: void reset_map_variable(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: None

 Description:	reset map variables
******************************************************************************/
void reset_map_variables(void)
{
	map_position=0;
	map_start=0;
	perform=0;
	credits=GAME_CREDITS;			// # of 1 player credits
	return;
}

/******************************************************************************
 Function: void adv_winner_map(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	advance winners map pointer to next position
******************************************************************************/
void adv_winner_map(void)
{
	WORD winner;

	if (count_active_players()!=2) 						// both human players -->skip
	{
		/* adv2 */
		winner=(p1_state==PS_ACTIVE)? 1:2;				// set which player won

		if (winner_status==winner) 						// check if winner is human
		{
			map_position++;
		}
		else
		{
			/* adv7 */
			c_1p_tries++;								// count # of 1p tries!!
		}
	}

	return;
}

short diff_advance_tbl[] = {1,1,1,2,3};

short diff_min_1[] =
{
	0,0,0,1,1,2,2,2,2,2,2,3,				// regular characters
	5,5,5,5,5,5								// bosses
};

short diff_min_2[] =
{
	0,0,1,2,2,2,2,2,3,3,4,4,				// regular characters
	5,5,5,5,5,5		   						// bosses
};

short diff_min_3[] =
{
	0,1,1,2,2,2,3,3,3,3,5,5,				// regular characters
	6,6,6,6,6,6		   						// bosses
};

short diff_min_4[] =
{
	1,2,3,3,3,4,5,6,6,6,7,7,				// regular characters
	7,8,8,8,8,8		   						// bosses
};

short diff_min_5[] =
{
	4,4,4,5,5,5,6,7,7,8,8,8,				// regular characters
	8,8,8,8,8,8		   						// bosses
};

short *diff_min_tables[] = {diff_min_1,diff_min_2,diff_min_3,diff_min_4,diff_min_5};

/******************************************************************************
 Function: void diff_adjust(void)

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: None

 Description:	end of round adjustment of the variable @diff
******************************************************************************/
WORD mhe_minimums_1[]={0,1,0};
WORD mhe_minimums_2[]={1,2,0};
WORD mhe_minimums_3[]={1,3,0};
WORD mhe_minimums_4[]={3,4,2};
WORD mhe_minimums_5[]={4,5,3};

WORD *game_adjustment_minimums[]=
{
	mhe_minimums_1,
	mhe_minimums_2,
	mhe_minimums_3,
	mhe_minimums_4,
	mhe_minimums_5
};

void diff_adjust(void)
{
	WORD *pstate;
	short *adjtbl;

	pstate=(winner_status==1) ? &p1_state:&p2_state;

	if (*pstate==PS_ACTIVE)
	{
		/* winner is a human ---> get harder */
		if (count_active_players()==2)
			return;						// don't adjust if a two player game

		perform++;						// performance = better

		if (++diff>9)
			diff=9;						// diff max = 9
	}
	else
	{
		/* winner is a drone */
		if (diff>0)
			diff--;
	}

	/* dadj5 */
	adjtbl=(short *)game_adjustment_minimums[get_adj_diff()];

	/* ladder_order_a1 */
	current_proc->a1=ladder_order;
	if (current_proc->a1>=3)
		current_proc->a1=1;

	if (*(adjtbl+current_proc->a1)>diff)
		diff=*(adjtbl+current_proc->a1);		// minimum diff level

	/* stuff_a0_diff */
	if (diff>9)
		diff=5;				// to big=just use 5
	if (cmos_diff==0 && diff>5)
		diff=5;				/* v248: easy: no higher than the middle */

	return;
}

/******************************************************************************
 Function: short get_adj_diff_word(short *difftbl)

 By: David Schwartz

 Date: Oct 1994

 Parameters: difftbl - diff adjust table to use

 Returns: delta diff

 Description:	get delta adjustment
******************************************************************************/
__inline short get_adj_diff_word(short *difftbl)
{
	return(*(difftbl+get_adj_diff()));
}

/******************************************************************************
 Function: void amode_demo_game(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	attract mode game process
******************************************************************************/
void amode_demo_game(void)
{
	WORD ta1;
	WORD ta2;

	ta1=f_nosound;
	ta2=curback;
	game_init();
	f_nosound=ta1;
	curback=ta2;

	object_initialize();
	//clear_sound_ram();
	setup_score_ram();
	get_fore_pal(SCORE_P);
	get_fore_pal(LOADING_P);

	diff=5;

	play_1_round();

	wait_forever();
}

/******************************************************************************
 Function: short add_to_diff(short deltadiff)

 By: David Schwartz

 Date: Oct 1994

 Parameters: deltadiff - amount to add

 Returns: None

 Description:	add a value to the variable @diff
******************************************************************************/
void add_to_diff(short deltadiff)
{
	diff=diff+deltadiff;				// set diff

	if (diff<0) diff=0;					// bounds check min

	if (diff>9) diff=9;					// bounds check max

	return;
}

/******************************************************************************
 Function: void flash_pmsg(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	process to flash player messages, wait until there is one to flash
******************************************************************************/
void flash_pmsg(void)
{
	while (entry_5->disp_flag!=0 || entry_6->disp_flag!=0)
	{
		process_sleep(3);					// wait for legitimate message
	}

	flash_pmsg2();
}

/******************************************************************************
 Function: void flash_pmsg2(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	process to flash the player messages
******************************************************************************/
void flash_pmsg2(void)
{
	BYTE da10,da11;

	/* pmsg_blink_loop */
	while (TRUE)
	{
		da10=entry_6->disp_flag;
		da11=entry_5->disp_flag;

		if (p1_state!=PS_ACTIVE)
			entry_6->disp_flag=0;

		/* fpmsg5 */
		if (p2_state!=PS_ACTIVE)
			entry_5->disp_flag=0;

		/* fpmsg6 */
		process_sleep(14);

		/* fpmsg7 */
		if (entry_6->disp_flag==0)				// p1 still zero
			entry_6->disp_flag=da10;			// yes, then restore to normal

		/* fpmsg8 */
		if (entry_5->disp_flag==0)				// p2 still zero
			entry_5->disp_flag=da11;			// yes, then restore to normal

		/* fpmsg9 */
		process_sleep(14);
	}
}

/******************************************************************************
 Function: void finish_him_or_her(void)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description:	tell player to finish off the other dude
******************************************************************************/
void finish_him_or_her(void)
{
	WORD *pchar;

	pchar=(p1_bar==0)? &p1_char : &p2_char;

	switch (*pchar)
	{
		case FT_LIA:
		case FT_SONYA:
		case FT_SG:
			create_fx(FX_FINISH_HER);
			break;
		default:
			create_fx(FX_FINISH_HIM);
			break;
	}

	return;
}

/******************************************************************************
 Function: void advance_curback(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: None

 Description:	change current background
******************************************************************************/
void advance_curback(void)
{
	if (curback>=BKGD_MK3_BUYIN)
		curback=BKGD_SUBWAY_MOD;
	return;
}

/******************************************************************************

 By: David Schwartz

 Date: Oct 1994

 Parameters: None

 Returns: adjustment diff

 Description:	retrieves the adjustment diff (0-4)
******************************************************************************/
short get_adj_diff(void)
{
	current_proc->a0=cmos_diff;

	if (current_proc->a0>4)
		current_proc->a0=2;
	return(current_proc->a0);				// return in (0-4) offset form
}

/******************************************************************************
 Function: short get_adj(WORD offset)

 By: David Schwartz

 Date: Jan 1995

 Parameters: adjustment # to get

 Returns: adjustment value

 Description:	gets an adjustment value
******************************************************************************/
short get_adj(WORD offset)
{
	return(3);
}

#ifdef RT201_FIGHT
/******************************************************************************
 Function: void barge_in_message(int player)

 By: David Schwartz

 Date: Jan 1995

 Parameters: player - 1 or 2: who came in (v273: by his controller)

 Returns: None

 Description:	print that a player has intrupted game
				v273: compiled out in the Win95 source, which goes to the select screen without a word; here it is used
******************************************************************************/
/* data/mktextdt.s txt_p1_entered, txt_p2_entered, as pictures: the fight's text only knows its own lines (tools/make_cont243.py, CONT/KODE.BIN) */
void barge_in_message(int player)
{
	extern int rt243_hold;extern void rt273_load(int),rt273_sting(void),msg252_at(short),rt273_msg_colour(int);
	int k;

	while (rt243_hold || (gstate==GS_ROUND_INTRO && p1_bar<FULL_STRENGTH))	// v273: the ladder is still on the screen, or the round fades in: once it shows
		process_sleep(1);

	gstate=GS_BARGE;			// game start = barge!

	f_timeout=1;				// flag: this round was timedout
	MURDER;

	f_novel=1;					// freeze_2_pages
	scrolly.pos=0;
	stop_scrolling();
	dallobj(OID_TEXT);			// v273: "ROUND 1", "FIGHT!" and the combo's count
	dallobj(OID_GROW);
	dallobj(OID_COMBO_MSG);

	psxspu_start_cd_fade(200,0);	// v273: the arena's music goes
	process_sleep(13);
	rt273_load(player);
	msg252_at(0x40);			// pf_entered
	rt273_sting();				// tsound 0x3b, "player buys in": the source's only call is commented out (join_in_during_psel)

	for (k=0;k<0x32-2;k++)		// boonpal_stuff with fl_entered: blue and white, four ticks each. Two ticks less: it ends white, easier to read than blue
	{
		rt273_msg_colour((k & 4) ? 0x7fff:0x001f);
		process_sleep(1);
	}

	process_sleep(155-0x32+2);	// (0x40 in the source: here until the sting is over, 2.6 seconds)

	return;
}
#endif

/******************************************************************************
 Function: void pause_setup(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	setup to pause the game
			1)	set pause flag
			2)	set process ID to pause class
			3)	dim screen
			4)	print pause message
******************************************************************************/
char txt_paused[]="PAUSED";
int rt209_noshake,rt209_noblood;	/* v209, v248: the settings (rt/rt_set248.inc rt248_apply) */
void pause_setup(WORD poffset)
{
	PROCESS *proc_ptr;

	f_pause=(poffset==PLAYER1_TYPE) ? PAUSE_P1_INIT:PAUSE_P2_INIT;	// game is now paused

	process_kill_class(PID_FADE,0xffff);

	current_proc->procid=PID_PAUSE;			// set id, so process can run during pause
	/* v248: the pause menu says PAUSED (launch/pause248.c); pause_hold prints it if the menu can't be loaded */

	/* change all PID_FADE process to PID_PAUSE_FADE */
  psxspu_start_cd_fade(FADE_TIME,0);			// fade volume of cd

	//if (f_blast==0 && process_exist(PID_ROCK,0xffff)==NULL)
	//	pause_dimmer();						// fade screen, if not blasting through background, (pause bug)

	proc_ptr=(PROCESS *)&active_head;
	while (proc_ptr->plink != NULL)
	{
		proc_ptr=proc_ptr->plink;

		if (proc_ptr->procid==PID_FADE)
			proc_ptr->procid=PID_PAUSE_FADE;
	}

	return;
}

/******************************************************************************
 Function: void pause_hold(WORD poffset)

 By: David Schwartz

 Date: Mar 1995

 Parameters: poffset - offset of player that paused game

 Returns: None

 Description:	wait for pause to be released and then clear pause state
			1) kill pause message objects
			2) undim screen
			3) clear pause flag
******************************************************************************/
/* v232, v236: how long Sindel's scream leaves him helpless (src/mkreact.c r_scream), in ticks: 1.5 seconds */
int rt232_stun(void)
{
	return 90;
}
#ifdef RT201_FIGHT
/* v248: the CPU's level after a change of the difficulty: a single fight's own, or the ladder's limits (diff_adjust) */
void rt248_diff(void)
{
	extern int rt243_kred;static short one[3]={2,4,7};short low;
	if (rt243_kred<0)
	{
		diff=one[cmos_diff>>1];
		return;
	}
	low=(short)game_adjustment_minimums[cmos_diff][ladder_order>=3 ? 1:ladder_order];
	if (diff<low && cmos_diff>2)
		diff=low;
	if (cmos_diff==0 && diff>5)
		diff=5;
}
/* v248: the music heard at its new level while the menu is up */
void rt248_music(void)
{
	if (f_music!=0)
	{
		psxcd_restart(cd_vol_tbl[f_music]);
		psxspu_set_cd_vol(cd_vol_tbl[f_music]);
	}
}
#endif

void pause_hold(WORD poffset)
{
	LONG mask;

	lights_on_hit();				// turn lights on to see pause message

	mask=(poffset==PLAYER1_TYPE) ? MASK_START:MASK_START<<16;

	/* pause music and kill effects */
	wess_seq_stopall();

	//psxspu_start_cd_fade(FADE_TIME/2,0);
	//process_sleep(1);
	psxcd_pause();

	f_pause-=2;

	/* wait for start to be released */
	while (swcurr.padvalue & mask)
	{
		process_sleep(1);
//		psxcd_pause();
	}

#ifdef RT201_FIGHT
	/* v248: the pause menu (rt/rt_set248.inc, launch/pause248.c), until it is left */
	{extern int rt248_state,rt248_result,rt248_click;extern unsigned long rt248_buttons[2];extern void rt248_done(void),rt_boot(void);
	 int k=0;
	 rt248_result=rt248_click=0;rt248_state=1;
	 while (!rt248_result)
	 {
		if (rt248_state<0)			/* no menu: as the original, until start */
		{
			if (!k++)p15_centered(txt_paused,160,75);
			if (swcurr.padvalue & mask)rt248_result=1;
		}
		if (rt248_click){rt248_click=0;tsound(0x17);}
		process_sleep(1);
	 }
	 for (k=0;k<120 && (rt248_buttons[0]|rt248_buttons[1]);k++)process_sleep(1);		/* the button that chose must not be a punch */
	 k=rt248_result;rt248_done();
	 if (k==2)						/* quit: the start screen */
	 {
		extern unsigned long rt241_result;
		rt241_result=4;f_pause=PAUSE_CLEAR;
		stack_jump(rt_boot);
	 }}
#endif

	/* start been pushed time to fight again */
	dallobj(OID_TEXT);								// kill all text

	//if ( f_blast==0 && process_exist(PID_ROCK,0xffff)==NULL)
	//	pause_undimmer();					// un fade screen

	/* start music up */
	if ( f_music!=0 )
	{
		psxcd_restart(cd_vol_tbl[f_music]);
		psxspu_set_cd_vol(cd_vol_tbl[f_music]);
//WIN95: CD HACK
#if 0 
		while ( psxcd_seeking_for_play() )
			process_sleep(1);

		psxspu_start_cd_fade(2000,cd_vol_tbl[f_music]);
#endif
	}

	f_pause=PAUSE_CLEAR;				// v248: (every button is up already)

	return;
}

/******************************************************************************
 Function: void play_background_tune(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: None

 Description:	start a background tune playing
******************************************************************************/
BYTE round_1_tunes[]=
{
	TRK_SUBWAY,				// 0 -
	TRK_STREET,				// 1 -
	TRK_BANK,				// 2 -
	TRK_ROOF,				// 3 -
	TRK_PIT,				// 4 -
	TRK_BRIDGE,				// 5 -
	TRK_SOUL,				// 6 -
	TRK_ROOF,				// 7 -
	TRK_CHURCH,				// 8 -
	TRK_GRAVE,				// 9 -
	TRK_PIT,				// A -
};

BYTE round_23_tunes[]=
{
	TRK_SUBWAY,				// 0 -
	TRK_STREET,				// 1 -
	TRK_BANK,				// 2 -
	TRK_ROOF,				// 3 -
	TRK_PIT,				// 4 -
	TRK_BRIDGE,				// 5 -
	TRK_SOUL,				// 6 -
	TRK_ROOF,				// 7 -
	TRK_CHURCH,				// 8 -
	TRK_GRAVE,				// 9 -
	TRK_PIT				// A -
};

#if 0
BYTE finish_tunes[]=
{
	TRK_SUBWAY_FIN,				// 0 -
	TRK_STREET_FIN,				// 1 -
	TRK_BANK_FIN,				// 2 -
	TRK_ROOF_FIN,				// 3 -
	TRK_PIT_FIN,				// 4 -
	TRK_BRIDGE_FIN,				// 5 -
	TRK_SOUL_FIN,				// 6 -
	TRK_ROOF_FIN,				// 7 -
	TRK_CHURCH_FIN,				// 8 -
	TRK_GRAVE_FIN,				// 9 -
	TRK_PIT_FIN,				// A -
	TRK_PIT_FIN,				// B - HIDDEN
	TRK_PIT_FIN,				// C - HIDDEN
	TRK_PIT_FIN,				// D - HIDDEN
	TRK_PIT_FIN,				// E - HIDDEN
	TRK_PIT_FIN,				// F - HIDDEN
	TRK_PIT_FIN,				// 10 -	HIDDEN
	TRK_PIT_FIN,				// 11 -	HIDDEN
	TRK_PIT_FIN,				// 12 -	HIDDEN
	TRK_PIT_FIN,				// 13 -	HIDDEN
	TRK_PIT_FIN					// 14 -	HIDDEN
};
#endif

WORD winner_tunes[]=
{
	TUNE_END_TRAIN,
	TUNE_END_STREET,
	TUNE_END_BANK,
	TUNE_END_ROOF,
	TUNE_END_PIT,
	TUNE_END_BRIDGE,
	TUNE_END_SOUL,
	TUNE_END_ROOF,
	TUNE_END_CHURCH,
	TUNE_END_GRAVE,
	TUNE_END_PIT,
	TUNE_END_FRENZY
};

WORD get_background_tune(void)
{
	/* start da tune */
	if ( curback==BKGD_MOCKPIT_MOD )
	{
		return(TRK_PIT);
	}
	else
	{
		if ( curback>BKGD_PIT_MOD )
		{
			return(TRK_HIDDEN);
		}
		else
		{
			if (round_num==1)
				return(round_1_tunes[curback]);
			else return(round_23_tunes[curback]);
		}
	}
}

void play_background_tune(void)
{
	play_generic_tune(get_background_tune());
	return;
}

void play_finish_tune(void)
{
	//play_generic_tune(finish_tunes[curback]);
}

void play_ending_chord(void)
{
	WORD song;
	/* music on */
	if (f_death!=-1)			 // if death blow = let gloom linger
	{
		/* start da tune */
		if ( sound_background>BKGD_PIT_MOD )
			song=winner_tunes[BKGD_PIT_MOD+1];
		else song=winner_tunes[sound_background];

		if ( f_music )
			wess_seq_trigger(song);
	}

	return;
}

void start_tune(void)
{
	WORD results;

		current_proc->p_comp_flag=999;				// quick hack before airport to prevent music during babality after mercy??????

	/* wait until fight intro stream done */
	do
	{
		results=psxcd_elapsed_sectors();
		process_sleep(1);
	} while ( results<250 );

	if ( winner_status!=3 && f_death==0)
	{
		//play_background_tune();
		//psxcd_play_at(get_background_tune(),0,1100);

		psxcd_play_at_andloop(get_background_tune(),cd_vol_tbl[f_music],1100,2500,get_background_tune(),cd_vol_tbl[f_music],450,3000);
	}
	process_suicide();
}

/*************************************************************************
	BRIEF CASE STUFF
*************************************************************************/
#if FINAL_BRIEF==0
BCC brief_case_codes[]=
{
	{0x100000,bc_throwing_disabled},
	{0x200000,bc_blocking_disabled},
	{0x300000,bc_p1_handicap},
	{0x400000,bc_p2_handicap},
	{0x500000,bc_dark_fighting},
	{0x600000,bc_switcheroo},
	{0x700000,bc_jackbot},
	{0x800000,bc_p1_supercap},
	{0x900000,bc_p2_supercap},
	{0x010000,bc_space_game},
	{0x020000,bc_wf_motaro},
	{0x030000,bc_wf_sk},
	{0x040000,bc_wf_noob},
	{0x050000,bc_nofear_clue},
	{0x060000,bc_no_powerbars},
	{0x070000,bc_uppercut_recovery},
	{0x080000,bc_unlim_run},
	{0x090000,bc_psycho_kombat2},
	{0x001000,bc_intro_message},
	{0x002000,bc_wf_smoke},
	{0x003000,bc_no_combos},
	{0x004000,bc_superjumps},
	{0x005000,bc_no_special_moves},
	{0x006000,bc_p1_half_damage},
	{0x007000,bc_p2_half_damage},
	{0x008000,bc_p1p2_half_damage},
	{0x009000,bc_bar_regenerate},
	{0x000100,bc_super_endur},
	{0x000200,bc_real_kombat},
	{0,NULL}
};
#else
BCC brief_case_codes[]=
{
	{0x100100,bc_throwing_disabled},
	{0x020020,bc_blocking_disabled},
	{0x033000,bc_p1_handicap},
	{0x000033,bc_p2_handicap},
	{0x688422,bc_dark_fighting},
	{0x460460,bc_switcheroo},
	{0x987666,bc_jackbot},
	{0x707000,bc_p1_supercap},
	{0x000707,bc_p2_supercap},
	{0x642468,bc_space_game},
	{0x969141,bc_wf_motaro},
	{0x033564,bc_wf_sk},
	{0x769342,bc_wf_noob},
	{0x282282,bc_nofear_clue},
	{0x987123,bc_no_powerbars},
	{0x688433,bc_uppercut_recovery},
	{0x466466,bc_unlim_run},
	{0x985125,bc_psycho_kombat2},
	{0x123926,bc_intro_message},
	{0x205205,bc_wf_smoke},
	{0x722722,bc_no_combos},
	{0x321789,bc_superjumps},
	{0x555556,bc_no_special_moves},
	{0x390000,bc_p1_half_damage},
	{0x000390,bc_p2_half_damage},
	{0x390390,bc_p1p2_half_damage},
	{0x975310,bc_bar_regenerate},
	{0x024689,bc_super_endur},
	{0x040404,bc_real_kombat},
	{0,NULL}
};
#endif

/******************************************************************************
 Function: void try_briefcase(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	try brief case, search for secret codes
******************************************************************************/
void try_briefcase(void)
{
	LONG ta5=0;						// a5-players attempt to open
	BCC *ta0;

	ta5|=(combo_6<<(4*0));
	ta5|=(combo_5<<(4*1));
	ta5|=(combo_4<<(4*2));
	ta5|=(combo_3<<(4*3));
	ta5|=(combo_2<<(4*4));
	ta5|=(combo_1<<(4*5));

	/* walk down the table of codes */
	ta0=brief_case_codes;

	/* brief3 */
	while (ta0->b_code!=NULL)
	{
		if (ta0->b_code==ta5)
		{
			ta0->b_func();
			break;
		}

		ta0++;
	}

	/* briefcase_failure */
	combo_1=combo_2=combo_3=0;
	combo_4=combo_5=combo_6=0;

	return;
}

void bc_real_kombat(void)
{
	stuff_round_123(29);
}

void bc_super_endur(void)
{
	stuff_round_123(28);
}

void bc_bar_regenerate(void)
{
	stuff_round_123(27);
}


void bc_p1p2_half_damage(void)
{
	stuff_round_123(26);
}

void bc_p2_half_damage(void)
{
	stuff_round_123(25);
}

void bc_p1_half_damage(void)
{
	stuff_round_123(24);
}

void bc_no_special_moves(void)
{
	stuff_round_123(23);
}

void bc_superjumps(void)
{
	stuff_round_123(22);
}

void bc_no_combos(void)
{
	stuff_round_123(21);
}

void bc_wf_smoke(void)
{
	stuff_round_123(20);
}

void bc_intro_message(void)
{
	stuff_round_123(19);
}

void bc_psycho_kombat2(void)
{
	stuff_round_123(18);
}

void bc_unlim_run(void)
{
	stuff_round_123(17);
}

void bc_uppercut_recovery(void)
{
	stuff_round_123(16);
}

void bc_no_powerbars(void)
{
	stuff_round_123(15);
}

void bc_nofear_clue(void)
{
	stuff_round_123(14);
}

void bc_wf_noob(void)
{
	stuff_round_123(13);
}

void bc_wf_sk(void)
{
	stuff_round_123(12);
}

void bc_wf_motaro(void)
{
	stuff_round_123(11);
}

void bc_space_game(void)
{
	stuff_round_123(10);
}

void bc_p2_supercap(void)
{
	stuff_round_123(9);
}

void bc_p1_supercap(void)
{
	stuff_round_123(8);
}

void bc_jackbot(void)
{
	stuff_round_123(7);
	return;
}

void bc_switcheroo(void)
{
	stuff_round_123(6);
	return;
}

void bc_dark_fighting(void)
{
	stuff_round_123(5);
	return;
}

void bc_p2_handicap(void)
{
	stuff_round_123(4);
	return;
}

void bc_p1_handicap(void)
{
	stuff_round_123(3);
	return;
}

void bc_blocking_disabled(void)
{
	stuff_round_123(2);
	return;
}

void bc_throwing_disabled(void)
{
	stuff_round_123(1);
	return;
}

/******************************************************************************
 Function: void stuff_round_123(WORD pa0)

 By: David Schwartz

 Date: Mar 1995

 Parameters:  pa0 - setup code

 Returns: None

 Description:  setup for speical codes
******************************************************************************/
void stuff_round_123(WORD pa0)
{
	round_1_jsrp=pa0;
	round_23_jsrp=pa0;
	return;
}

/******************************************************************************
******************************************************************************/
extern char txt_space_game_intro[];

void hidden_game(void);


void hidden_game_load(void)
{
	gstate=GS_SPACE_GAME;
	amode_init_no_score();

	/* clear preload bs */
	p1_preload=0;
	bkgd_preload=0;

	sound_module_load(SMOD_HIDDEN);

	clr_scrn();
	mk3_gradient(GREEN_GRAD);
	play_generic_tune(TRK_YOUWIN);		// SCA3(0x45)

	pds_centered_soff(txt_space_game_intro,160,SCY(0x50)-8-10);

	while ( psxcd_seeking_for_play());
	DISPLAY_ON;
	fadein_jsrp(0x40*6);

	generic_overlay_load(OVL_SINVADE);
	hidden_game();
}

/******************************************************************************
******************************************************************************/
/******************************************************************************
 Function: void player_heap_adj(void)

 By: David Schwartz

 Date: June 1995

 Parameters:  current_proc->pa8 - p1 or p2 object

 Returns: None

 Description:  this code is called to make sure that p1_obj heap and p2_obj heap
				point to two different locations.  This code should be called before
				any fatalites type load happens.  If p1 and p2 point to the same heap there
				is the potential that the dude who is going to die will need some art that is going
				to be loaded over by the dude who is about to commit fatality.  Therefore the caller
				should be the one that is about to have is heap info/art data updated!

				This routine also sets the finish_heap_ptr.  This ptr is the end of the victors heap.  The
				character_texture_load routine will take this ptr - length (4 byte aligned) and load the data
				correctly.  To do this one must insure that the winners victories, stances knockdowns, stumbles, and
				stunnes are near the beginning of the heap!
******************************************************************************/
void player_heap_adj(void)
{
	OBJECT *obj=current_proc->pa8;
	void *freeheap;

	if (p1_obj->oheap==p2_obj->oheap)				// heap ptrs are different, no problem will exists
	{
		freeheap=(obj->oheap==p1_heap)?p2_heap:p1_heap;		// determine which heap not being used
		(*(BYTE * *)((char *)&(finish_heap_ptr) + (sizeof(finish_heap_ptr) > sizeof(BYTE *) ? sizeof(finish_heap_ptr) - sizeof(BYTE *) : 0)))=((BYTE *)freeheap)+PLAYER_HEAP_SIZE/2;
	}
	else (*(BYTE * *)((char *)&(finish_heap_ptr) + (sizeof(finish_heap_ptr) > sizeof(BYTE *) ? sizeof(finish_heap_ptr) - sizeof(BYTE *) : 0)))=((BYTE *)obj->oheap)+PLAYER_HEAP_SIZE/2;

	return;
}



