/* MK3 3DO port: boot process.

   Replaces the attract-mode process with what pressing START does in
   start_entry() (MKMAIN.C, attract case: "WIN95: Force Player 1"), then
   start_a_game() and game_loop(), with two stand-ins:
     - player_select(): the test picks Kano for player 1
     - vs_or_ladder():  skipped (ladder/VS art is not part of this port)
   The CPU opponent comes from current_drone_a0() (forced to Noob Saibot
   there, using the developers' own Win95 hook) inside the untouched
   round_loop().  Built with -DRT_P2_IDLE, player 2 is instead a human Noob
   Saibot whose pad is never touched: a standing target for move tests. */
#include <win_port.h>
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#ifdef RT205_DIAG
extern void rt_debug(const char *fmt, ...);
#endif
#include "psxcd.h"
#include "mkos.h"
#include "mkgame.h"
#include "mkinit.h"
#include "mkguys.h"
#include "mkmain.h"
#include "mkutil.h"
#include "mkani.h"
#include "mksel.h"
#include "mkjoy.h"
#include "mkscore.h"
#include "mkpal.h"
#include "mktext.h"
#include "mkbuyin.h"
#include "mkladder.h"

#if defined(RT201_FIGHT) || defined(RT201_SELPROG)
#include "msgport.h"
/* v206: tell the launcher we are about to exit, so it need not guess from free memory */
static void rt206_bye(void)
{
	Item port=FindMsgPort("MK3V201"),rp,msg;
	if(port<0)return;
	rp=CreateMsgPort(0,0,0);msg=rp>=0?CreateSmallMsg(0,0,rp):-1;
	/* v217: the button layout first, so the launcher hands it to the next program */
	{extern u32 rt217_cfg;if(msg>=0 && SendSmallMsg(port,msg,(u32)rt217_cfg,0x50414432)>=0)WaitPort(rp,msg);}
#ifdef RT201_FIGHT
	/* v241: how the match ended, for the one-player game: the winner, the CPU's level and the arena to come (mkmain.c end_of_match_chores) */
	{extern u32 rt241_result;if(rt241_result && msg>=0 && SendSmallMsg(port,msg,rt241_result,0x52534C54)>=0)WaitPort(rp,msg);}
#endif
	if(msg>=0 && SendSmallMsg(port,msg,0,0x42594521)>=0)WaitPort(rp,msg);
}
#endif
#ifdef RT201_FIGHT
#include <stdlib.h>
static int rt201_p2;
static int rt201_atoi(const char *s){int v=0,n=0;if(*s=='-'){n=1;s++;}while(*s>='0'&&*s<='9')v=v*10+*s++-'0';return n?-v:v;}
#endif
#ifdef RT201_SELPROG
/* v201: the select program hands the picks to the launcher (launch/launch201.c) and exits */
#include "msgport.h"
#include <stdlib.h>
#ifdef RT225_ROSTER
#include "../launch/arena202.h"
/* v251: player 2's fighter (0xff: none), then who plays: 1 player 1, 2 player 2, 3 both */
#define RT225_OPP (u32)((p2_char&255)|((short)p1_char>=0)<<8|((short)p2_char>=0)<<9)
#else
#define RT225_OPP (u32)(p1_char==FT_LAO?FT_SUBZERO:FT_LAO)
#endif
static void rt201_send_picks(void)
{
	Item port=FindMsgPort("MK3V201"),rp,msg;
#ifdef RT205_DIAG
	rt_debug("picks: launcher port %x",(int)port);
#endif
	if(port<0)return;		/* no launcher: fight in this program, as before */
	rp=CreateMsgPort(0,0,0);msg=rp>=0?CreateSmallMsg(0,0,rp):-1;
#ifdef RT205_DIAG
	rt_debug("picks: reply port %x msg %x",(int)rp,(int)msg);
#endif
	/* v202: player 1 | player 2 << 8, and the arena (curback) picked on the KOMBAT ZONE line */
	if(msg>=0 && SendSmallMsg(port,msg,(u32)(p1_char&255)|RT225_OPP<<8,(u32)curback)>=0){
#ifdef RT205_DIAG
		rt_debug("picks: sent; waiting for reply");
#endif
		WaitPort(rp,msg);
	}
#ifdef RT205_DIAG
	rt_debug("picks: reply received");
#endif
	{extern void rt204_quiet(void);rt204_quiet();}	/* v204: no click as the program ends */
#ifdef RT205_DIAG
	rt_debug("picks: sound quiet; exiting");
#endif
	rt206_bye();
	exit(0);
}
#endif
void rt_boot(void)
{
	/* start_entry(): attract case */
	DISPLAY_ON;
#ifdef RT205_DIAG
	rt_debug("boot: game_init");
#endif
	c_1p_tries=0;
	game_init();
#ifdef RT205_DIAG
	rt_debug("boot: game_init done");
#endif
	battle_num=1;

	/* start_a_game(&p1_state,0) */
	idcomp_base=image_dcomp_buffer;
	call_every_tick=NULL;
	current_proc->procid=PID_MASTER;
	p1_wiar=p1_rwon=0;
	update_pmsg();
	gstate=GS_PSEL;
	p1_state=PS_PSEL;
	eliminate_buyins();
	match_init();
	/* v250: two players: the last match's winner and his wins in a row (the badge on the select screen, the count in the fight) */
	{extern int rt250_wins;winner_status=(WORD)(rt250_wins&255);if(winner_status==2)p2_wiar=(WORD)(rt250_wins>>8);else if(winner_status==1)p1_wiar=(WORD)(rt250_wins>>8);}

#ifdef RT201_PSEL
	/* v201: the original select screen; player 1 picks Sub-Zero or Kung Lao, the CPU is the other */
	{
		extern void player_select(void),rt201_before_psel(void),rt201_after_psel(void);
		extern WORD rt201_arena(void);
		curback=rt201_arena();	/* the KOMBAT ZONE line names the arena of this build */
		{extern int rt251_who;p1_state=rt251_who&1 ? PS_ACTIVE:0;p2_state=rt251_who&2 ? PS_ACTIVE:0;}	/* v250, v251: who is in already */
		rt201_before_psel();
#ifdef RT205_DIAG
		rt_debug("select screen: starting");
#endif
		player_select();
#ifdef RT205_DIAG
		rt_debug("select done: p1 %d arena %d",(int)p1_char,(int)curback);
#endif
		{extern volatile unsigned long rt201[8];rt201[3]=p1_char;rt201[4]=p2_char;}
#ifdef RT225_ROSTER
		if(p1_state!=PS_ACTIVE)p1_char=0xffff;else if(p1_char>FT_SMOKE)p1_char=FT_SUBZERO;
#else
		if(p1_char!=FT_SUBZERO && p1_char!=FT_LAO)p1_char=FT_SUBZERO;
#endif
#ifdef RT201_BENCH
		p1_char=RT109_P1;	/* benchmarks: the scripted match (--fighters), whatever the random pad picked */
#endif
#ifdef RT225_ROSTER
		if(p2_state!=PS_ACTIVE || p2_char>FT_SMOKE)p2_char=0xffff;
#else
		p2_char=0xffff;
#endif
#ifdef RT201_SELPROG
		rt201_send_picks();	/* to the launcher; returns only when there is none */
#endif
		curback=rt201_arena();	/* a single program fights in its own arena, whatever was picked */
		rt201_after_psel();
	}
#elif defined(RT201_FIGHT)
	/* v201: the picks come from the launcher's command line; one match, then back to it */
	{
		extern int rt201_argc;extern char **rt201_argv;static int matches;
#ifndef RT201_BENCH	/* benchmarks keep fighting in the same program */
#ifdef RT216_FATALTEST
		if(matches){extern volatile u32 rt216miss[36],rt63_bench[];if(!rt216miss[17])rt216miss[17]=rt63_bench[2];while(1)process_sleep(60);}	/* v228 test: stays, so its counters can be read */
#endif
		if(matches++){extern void rt204_quiet(void);rt204_quiet();rt206_bye();exit(0);}
#endif
		p1_char=rt201_argc>1?rt201_atoi(rt201_argv[1]):RT109_P1;
		rt201_p2=rt201_argc>2?rt201_atoi(rt201_argv[2]):RT109_P2;
		{extern const unsigned char *rt201_host;extern long rt201_host_len;   /* the launcher's copy of MK3FIGHT.HST */
		 if(rt201_argc>4 && rt201_argv[3][0]>='0' && rt201_argv[3][0]<='9'){rt201_host=(const unsigned char *)rt201_atoi(rt201_argv[3]);rt201_host_len=rt201_atoi(rt201_argv[4]);}}
		/* v241: the one-player game: D the CPU's level (game_init has just set the usual one), O the tower */
		{int k;for(k=3;k<rt201_argc;k++){if(rt201_argv[k][0]=='D')diff=(short)rt201_atoi(rt201_argv[k]+1);if(rt201_argv[k][0]=='O')ladder_order=(short)rt201_atoi(rt201_argv[k]+1);
		 if(rt201_argv[k][0]=='C'){extern int rt243_kred;rt243_kred=rt201_atoi(rt201_argv[k]+1);}}}	/* v243: C the kredits left: this is the one-player game */
		{extern int rt252_kode;extern void rt252_msg_load(int);if(rt252_kode>0)rt252_msg_load(rt252_kode);}	/* v252 */
#ifdef RT201_BENCH
		p1_char=RT109_P1;rt201_p2=RT109_P2;	/* benchmarks: the scripted match (--fighters), whatever was picked */
#endif
#ifdef RT205_DIAG
		{extern long rt201_host_len;rt_debug("fight: p1 %d p2 %d host %d",(int)p1_char,(int)rt201_p2,(int)rt201_host_len);}
#endif
	}
#elif defined(RT_KANO_NOOB)
	p1_char=RT109_P1;		/* 3DO: the earlier test match (Kano vs Noob Saibot) */
#else
	p1_char=FT_SG;			/* 3DO: worst-case test match: Sheeva vs Motaro */
#endif
#ifdef RT_P2_IDLE
	p2_char=RT109_P2;
#else
	p2_char=0xffff;
#ifdef RT201_FIGHT
	{extern int rt250_two;if(rt250_two)p2_char=(WORD)rt201_p2;}	/* v250: player 2, not the CPU */
#endif
#endif
	p1_state=((short)p1_char!=-1) ? PS_ACTIVE:0;
	p2_state=((short)p2_char!=-1) ? PS_ACTIVE:0;
	gstate=GS_POST_PSEL;

	if (count_active_players()==1 && f_freeplay==0)
		credits--;

	/* game_loop() minus vs_or_ladder() */
	p1_preload=bkgd_preload=0;
	p1_heap_char=p2_heap_char=0xffff;
	stack_jump(round_loop);
}

/* the CPU opponent of the test match (mkmain.c current_drone_a0) */
int rt_opponent(void)
{
#ifdef RT201_PSEL
	return p1_char==FT_LAO?FT_SUBZERO:FT_LAO;	/* v201: the other fighter */
#elif defined(RT201_FIGHT)
	return rt201_p2;		/* v201: the launcher's second pick */
#elif defined(RT_KANO_NOOB)
	return RT109_P2;
#else
	return FT_MOTARO;
#endif
}
