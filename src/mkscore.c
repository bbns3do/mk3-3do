/******************************************************************************
 File: mkscore.c

 Date: Dec 1994

 (C) Williams Entertainment

 Mortal Kombat III vs Routines
******************************************************************************/
#include "../rt/rt_s255.h"
#include "win_port.h"

/* INCLUDES */
#include "system.h"

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkos.h"
#include "mkutil.h"
#include "mkani.h"
#include "mkmain.h"
#include "mkguys.h"
#include "mkgame.h"
#include "mkfile.h"
#include "mkscore.h"
#include "mkdiag.h"
#include "rt_native_hud45.h"
#include "rt_native_frame47.h"
/* 3DO: HUD sprites and bars go straight to the cel engine (rt_gpu.c rt_quad); the primitive is the fallback */
extern int rt_hud34(u_long *,int,int,int,int,int,int,int,int,int);
extern int rt_quad(u_long *ot, int tpage, int clut, int semi, int x, int y, int W, int H, int u, int v, int w, int h);
#define RT_ADDFT4(p) rt_quad(cdb->ot_ptr,(p)->tpage,(p)->clut,(p)->code&2,(p)->x0,(p)->y0,(p)->x1-(p)->x0,(p)->y2-(p)->y0,(p)->u0,(p)->v0,(p)->u1-(p)->u0,(p)->v2-(p)->v0)
/* x*80/100 without a division (bar sizes are small and never negative) */
#define RT_D80(x) ((x)>=0 ? (int)(((unsigned long)(x)*4u*52429u)>>18) : (x)*80/100)
#define RT_ADDSPRT(s) rt_quad(cdb->ot_ptr,control_floor_tpage,(s)->clut,(s)->code&2,(s)->x0,(s)->y0,(s)->w,(s)->h,(s)->u0,(s)->v0,(s)->w,(s)->h)

/* magic, panels, real widths[2], drawn widths[2], real changes[2],
   drawn changes[2], requests[2], overrides[2], real grows[2], real drops[2],
   full width, reserved */
volatile unsigned long rt51_bars[20]={0x56353142,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static int bar51_width(int player,int actual)
{
    int drawn=actual;
    rt51_bars[18]=RT_D80(FULL_STRENGTH);
#ifdef RT51_FIXED_BARS
    drawn=RT_D80(FULL_STRENGTH);
#endif
    rt51_bars[10+player]++;
    if(rt51_bars[10+player]>1)
      {
        if((int)rt51_bars[2+player]!=actual) rt51_bars[6+player]++;
        if((int)rt51_bars[4+player]!=drawn) rt51_bars[8+player]++;
        if(actual>(int)rt51_bars[2+player]) rt51_bars[14+player]++;
        if(actual<(int)rt51_bars[2+player]) rt51_bars[16+player]++;
      }
    rt51_bars[2+player]=actual;rt51_bars[4+player]=drawn;
    if(drawn!=actual) rt51_bars[12+player]++;
    return drawn;
}

CPTPAGE control_panel_info[]=
{
	{0,0,0,0},							// control panel: nothing to display
	{0,11,13,13},							// control panel: win medal knotches

	{14,12,134,13},							// control panel: power bar LA
	{14,12,134,13},							// control panel: power bar LB

	{0,26,76,10},							// control panel: insert coin
	{179,0,74,11},							// control panel: push start

	{91,0,10,11},							// control panel: shadow num 0
	{101,0,6,10},							// control panel: shadow num 1
	{107,0,10,10},							// control panel: shadow num 2
	{117,0,9,10},							// control panel: shadow num 3
	{126,0,8,10},							// control panel: shadow num 4
	{134,0,9,10},							// control panel: shadow num 5
	{143,0,9,11},							// control panel: shadow num 6
	{152,0,9,10},							// control panel: shadow num 7
	{161,0,9,11},							// control panel: shadow num 8
	{170,0,9,10},							// control panel: shadow num 9
	{76,26,34,10},							// control panel: shadow wins

	{149,11,9,13},							// control panel: clock digit num 0
	{158,11,6,13},							// control panel: clock digit num 1
	{164,11,9,13},							// control panel: clock digit num 2
	{173,11,9,13},							// control panel: clock digit num 3
	{182,11,9,13},							// control panel: clock digit num 4
	{191,11,9,13},							// control panel: clock digit num 5
	{200,11,9,13},							// control panel: clock digit num 6
	{209,11,9,13},							// control panel: clock digit num 7
	{218,11,9,13},							// control panel: clock digit num 8
	{227,11,9,13},							// control panel: clock digit num 9

	{110,34,132,7},							// control panel: powerbar spacer
	{72,36,38,3}							// control panel: turbobar spacer
};


short name_wh[][2]=
{
	{26,7},							// p kano
	{30,7},							// p sonya
	{19,7},							// p jax
	{53,7},							// p nightwolf
	{44,7},							// p subzero
	{41,7},							// p stryker
	{31,7},							// p sindle
	{36,7},							// p sektor
	{32,7},							// p cyrax
	{48,7},							// p kunglao
	{30,7},							// p kabal
	{34,7},							// p sheeva
	{66,7},							// p shang tsung
	{43,7},							// p liu kang
	{32,7},							// p smoke
	{39,7},							// p motaro
	{54,7},							// p shao kahn
	{62,7}							// p noob
};

short p1_powerbar_names[][3] =
{
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)},
	{P1_NAME_SPEC,SCY(0x1a),2+SCX(0x19)}
};

short p2_powerbar_names[][3] =
{
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0153)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x014c)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x015a)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0132)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x013c)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0140)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0149)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0149)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0149)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0139)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x014f)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0149)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0123)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x013d)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0149)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0144)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0132)-2},
	{P2_NAME_SPEC,SCY(0x1a),SCX(0x0127)-2}
};

BYTE score_nums_tbl[]=
{
	X_SHADNUM0,
	X_SHADNUM1,
	X_SHADNUM2,
	X_SHADNUM3,
	X_SHADNUM4,
	X_SHADNUM5,
	X_SHADNUM6,
	X_SHADNUM7,
	X_SHADNUM8,
	X_SHADNUM9
};

BYTE clock_nums[] =
{
	COUNTDOWN_0,
	COUNTDOWN_1,
	COUNTDOWN_2,
	COUNTDOWN_3,
	COUNTDOWN_4,
	COUNTDOWN_5,
	COUNTDOWN_6,
	COUNTDOWN_7,
	COUNTDOWN_8,
	COUNTDOWN_9
};

/******************************************************************************
 Function: void setup_score_ram(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	init things so we can display the score area stuff
******************************************************************************/
void setup_score_ram(void)
{
	CPENTRY *sr_ptr;

	f_doscore=0;					// flag: dont do score area DMAS
	sr_ptr=score_ram;

	/* win knotches (4 entries, 1-2-3-4) */
	SET_SCORE_RAM(sr_ptr,P1_K1_X,P_KNOTCH_Y,MKMEDAL2,0);		// p1 notch #1 = NULL
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P1_K2_X,P_KNOTCH_Y,MKMEDAL2,0);		// p1 notch #2 = NULL
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_K1_X,P_KNOTCH_Y,MKMEDAL2,0);		// p2 notch #1 = NULL
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_K2_X,P_KNOTCH_Y,MKMEDAL2,0);		// p2 notch #2 = NULL
	sr_ptr++;

	/* coin message/ player score (2 entries) (5-6) */
	SET_SCORE_RAM(sr_ptr,0,0,BAR_NULL,0);		// p1 = null entry
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,0,0,BAR_NULL,0);		// p2 = null entry
	sr_ptr++;

	/* character names in front of powerbars (2 entries) (7-8) */
	SET_SCORE_RAM(sr_ptr,p1_powerbar_names[p1_name_char][2],p1_powerbar_names[p1_name_char][1],p1_powerbar_names[p1_name_char][0],1);		// p1 name
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,p2_powerbar_names[p2_name_char][2],p2_powerbar_names[p2_name_char][1],p2_powerbar_names[p2_name_char][0],1);		// p2 name
	sr_ptr++;

	/* solid color powerbars (2 entries) (9-10) */
	SET_SCORE_RAM(sr_ptr,P1_BACKBAR_X,BACKBAR_Y,P1_BACKPWR_SPEC,get_safe_powerbar(&p1_bar));		// p1 backdrop for powerbar
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_BACKBAR_X+BACKBAR_WIDTH-1,BACKBAR_Y,P2_BACKPWR_SPEC,get_safe_powerbar(&p2_bar));		// p2 backdrop for powerbar
	sr_ptr++;

	/* clock digits (2 entries) (11-12) */
	SET_SCORE_RAM(sr_ptr,CLOCK_TENS_X,CLOCK_TENS_Y,COUNTDOWN_9,1);		// clock tens init with 9
	sr_ptr++;

	SET_SCORE_RAM(sr_ptr,CLOCK_ONES_X,CLOCK_ONES_Y,COUNTDOWN_9,1);		// clock ones init with 9
	sr_ptr++;

	/* score digits for player "# of wins" (6 entries) (13-14-15-16-17-18) */
	SET_SCORE_RAM(sr_ptr,P1_MSG_X+0*DIGIT_SIZE,P1_MSG_Y,X_SHADNUM0,1);		// p1 digit #1 (hundreds)
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P1_MSG_X+1*DIGIT_SIZE,P1_MSG_Y,X_SHADNUM0,1);		// p1 digit #1 (tens)
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P1_MSG_X+2*DIGIT_SIZE,P1_MSG_Y,X_SHADNUM0,1);		// p1 digit #1 (ones)
	sr_ptr++;

	SET_SCORE_RAM(sr_ptr,P2_MSG_X+0*DIGIT_SIZE,P2_MSG_Y,X_SHADNUM0,1);		// P2 digit #1 (hundreds)
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_MSG_X+1*DIGIT_SIZE,P2_MSG_Y,X_SHADNUM0,1);		// P2 digit #1 (tens)
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_MSG_X+2*DIGIT_SIZE,P2_MSG_Y,X_SHADNUM0,1);		// P2 digit #1 (ones)
	sr_ptr++;

	/* turbo bars (19-20) */
	SET_SCORE_RAM(sr_ptr,P1_TURBO_X+1,P1_TURBO_Y+1,P1_TURBO_SPEC,1);
	sr_ptr++;
	SET_SCORE_RAM(sr_ptr,P2_TURBO_X+TURBOBAR_WIDTH-1,P2_TURBO_Y+1,P2_TURBO_SPEC,1);
	sr_ptr++;

	/* backdrops for powerbars (2 entries) (21-22) */
	SET_SCORE_RAM(sr_ptr,P1_BACKBAR_X,BACKBAR_Y,PWRBAR_LA,1);		// p1 bar backdrop
	sr_ptr++;

	SET_SCORE_RAM(sr_ptr,P2_BACKBAR_X,BACKBAR_Y,PWRBAR_RA,1);		// p2 bar backdrop
	sr_ptr++;

	return;

}

/******************************************************************************
 Function: void update_win_counters(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	update p1 & p2 win counters
******************************************************************************/
void update_win_counters(void)
{
	/* update player 1*/
	if (p1_state==PS_ACTIVE)
	{
		uwc_stuff(p1_wiar,entry_13,P1_MSG_X+SCX(0x2d),P1_MSG_Y);

		entry_6->x0=P1_MSG_X;				// coordinate for player 1 "WINS:" image
		entry_6->y0=P1_MSG_Y;
	}

	/* update player 2*/
	if (p2_state==PS_ACTIVE)
	{
		uwc_stuff(p2_wiar,entry_16,P2_MSG_X-SCX(0x0e),P2_MSG_Y);

		entry_5->y0=P2_MSG_Y;				// coordinate for player 1 "WINS:" image

		if (p2_wiar>100)
			entry_5->x0=P2_MSG_X-SCX(0x3a)-DIGIT_SIZE;
		else entry_5->x0=P2_MSG_X-SCX(0x3a);
	}

	return;
}

/******************************************************************************
 Function: void uwc_stuff(WORD pwiar,CPENTRY *sr_ptr,WORD xpos,WORD ypos)

 By: David Schwartz

 Date: Dec 1994

 Parameters: pwiar - # of wins in a row
			 sr_ptr - ptr to start of score ram to fill
		  	 xpos - x position for message
			 ypos - y position for message

 Returns: None

 Description:	setup ram entry for wins counter stuff
******************************************************************************/
void uwc_stuff(WORD pwiar,CPENTRY *sr_ptr,WORD xpos,WORD ypos)
{
	short h_flag=0;
	WORD digit;
	short adjust;

	/* clear ones, tens, hundreds digit display */
	(sr_ptr+0)->disp_flag=0;
	(sr_ptr+1)->disp_flag=0;
	(sr_ptr+2)->disp_flag=0;

	/* make each digit prove it should be displayed */
	if ((digit=(pwiar/100))!=0)
	{
		h_flag=1;
		pwiar%=100;							// take off 100's

		/* update_score_digit (100's) */
		adjust=(digit==1)?2:0;				// if 1's digit then nudge coord
		SET_SCORE_RAM(sr_ptr,xpos+adjust,ypos,score_nums_tbl[digit],1);
		xpos+=DIGIT_SIZE;
	}

	sr_ptr++;								// next entry

	digit=(pwiar/10);
	//if ((digit=(pwiar/10))!=0) // || h_flag==1)
	{
		pwiar%=10;							// take off 10's

		/* update_score_digit (10's) */
		adjust=(digit==1)?2:0;				// if 1's digit then nudge coord
		SET_SCORE_RAM(sr_ptr,xpos+adjust,ypos,score_nums_tbl[digit],1);
		xpos+=DIGIT_SIZE;
	}

	sr_ptr++;								// next entry
	digit=pwiar;

	/* update_score_digit (1's) */
	adjust=(digit==1)?2:0;				// if 1's digit then nudge coord
	SET_SCORE_RAM(sr_ptr,xpos+adjust,ypos,score_nums_tbl[digit],1);
	xpos+=DIGIT_SIZE;

	return;
}

/******************************************************************************
 Function: void update_clock_digit(CPENTRY *sr_ptr,WORD xpos,WORD ypos,WORD digit)

 By: David Schwartz

 Date: Dec 1994

 Parameters: sr_ptr - score ram entry
			 xpos - xpos of digit
			 ypos - ypos of digit
			 digit - digit to display

 Returns: None

 Description:	update a clock digit
******************************************************************************/
void update_clock_digit(CPENTRY *sr_ptr,WORD xpos,WORD ypos,WORD digit)
{
	short adjust;

	adjust=(digit==1)?2:0;				// if 1's digit then nudge coord
	SET_SCORE_RAM(sr_ptr,xpos+adjust,ypos,clock_nums[digit],1);
}

/******************************************************************************
 Function: void update_knotches(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	updates the ram so the correct "knotches" state
                is represented in the score area.
******************************************************************************/
void update_knotches(void)
{
	switch (p1_matchw)
	{
		case 0:
			p1_knotch1->disp_flag=0;
			p1_knotch2->disp_flag=0;
			break;
		case 1:
			p1_knotch1->disp_flag=1;
			p1_knotch2->disp_flag=0;
			break;
		case 2:
			p1_knotch1->disp_flag=1;
			p1_knotch2->disp_flag=1;
			break;
	}

	switch (p2_matchw)
	{
		case 0:
			p2_knotch1->disp_flag=0;
			p2_knotch2->disp_flag=0;
			break;
		case 1:
			p2_knotch1->disp_flag=1;
			p2_knotch2->disp_flag=0;
			break;
		case 2:
			p2_knotch1->disp_flag=1;
			p2_knotch2->disp_flag=1;
			break;
	}
}

/******************************************************************************
 Function: void qwerty(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	update the powerbar dither every vblank
******************************************************************************/
void qwerty(void)
{

#if 0			// routine not needed since, we are using hardware to do what that do here
	if (entry_21->cpentry==PWRBAR_LA)
	{
		entry_21->cpentry=PWRBAR_LA;	//b
		entry_22->cpentry=PWRBAR_RA;
	}
	else
	{
		entry_21->cpentry=PWRBAR_LA;
		entry_22->cpentry=PWRBAR_RA;
	}
#endif

	return;
}

/******************************************************************************
 Function: void update_pmsg(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	Update player messages
******************************************************************************/
void update_pmsg(void)
{
	PROCESS *ptemp;

	/* player 1 message */
	if (p1_state==PS_ACTIVE)
	{
		SET_SCORE_RAM(entry_6,SCX(0x0034),18+SCY(0x000c),X_SHADWINS,1);
	}
	else
	{
		entry_13->disp_flag=0;
		entry_14->disp_flag=0;
		entry_15->disp_flag=0;
		SET_SCORE_RAM(entry_6,P1_SIC_X,P1_SIC_Y,start_or_insertcoin(),1);
	}

	/* player 2 message */
	if (p2_state==PS_ACTIVE)
	{
		SET_SCORE_RAM(entry_5,SCX(0x012d),18+SCY(0x000c),X_SHADWINS,1);
	}
	else
	{
		entry_16->disp_flag=0;
		entry_17->disp_flag=0;
		entry_18->disp_flag=0;
		SET_SCORE_RAM(entry_5,P2_SIC_X,P2_SIC_Y,start_or_insertcoin(),1);
	}

	if ((ptemp=process_exist(PID_FLASHER,0xffff))!=NULL)
		fastxfer(ptemp,flash_pmsg2);
}

/******************************************************************************
 Function: WORD start_or_insertcoin(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: display index

 Description:	determine which message to display based on # of credits
******************************************************************************/
WORD start_or_insertcoin(void)
{
#if 0
	if (cr_strtp()==FALSE)
		return(INSERT_COIN);
	else return(PUSHSTART);
#endif
	return(PUSHSTART);
}

/******************************************************************************
 Function: void recharge_bars(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	give both players full power and cancel any bar drop values
******************************************************************************/
void recharge_bars(void)
{
	p1_bar=p1_bar_view=FULL_STRENGTH;
	p2_bar=p2_bar_view=FULL_STRENGTH;

	p1_turbo=p1_turbo_view=FULL_TURBO;
	p2_turbo=p2_turbo_view=FULL_TURBO;

	position_p2_bar();

	return;
}

/******************************************************************************
 Function: void position_p2_bar(void)

 By: David Schwartz

 Date: Feb 1995

 Parameters: None

 Returns: None

 Description:	pos p2 turbo and power bar
******************************************************************************/
void position_p2_bar(void)
{
	p2_bar_xpos=FULL_STRENGTH-p2_bar_view+P2_BACKBAR_X+1;

	p2_turbo_xpos=FULL_TURBO-p2_turbo_view+P2_TURBO_X+1;

	return;
}

/******************************************************************************
 Function: void update_control_panel

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description:	This routine updates the control panel.  The panel consists of:
			1)	p1 & p2 win knotches
			2)	p1 & p2 coin messages (start pause etc)
			3)	p1 & p2 character names
			4)	p1 & p2 power bars
			5)	clock digits (10's 1's)
			6)	p1 wins (100's 10's 1's)
			7)	p2 wins (100's 10's 1's)
******************************************************************************/
#ifndef RT45_NATIVE_HUD
void update_control_panel(void)
{
	short loop;
	short sindex=0;
	CPENTRY *sr_ptr;
	SPRT *sprt;
	CPTPAGE *cp;
	RECT_PSX area;
    unsigned long hud45_start=rt_hud45_clock();
    S255(rt45_hud[1]++);

	setRECT(&area,0,0,255,255);
	/* change default tpage directive */
	SetDrawMode(&(cdb->dm_score),0,0,control_floor_tpage,&area);
	AddPrim(cdb->ot_ptr,&(cdb->dm_score));
	cdb->primcnt++;
	cdb->ot_ptr++;								/* next priority level */

	for (loop=0;loop<SCORE_RAM_CNT;loop++)
	{
		sr_ptr=score_ram+loop;
		/* v24 diagnostic: score RAM slots 9-10, 19-22 are bars. */
#if defined(RT_HIDE_BARS) || defined(RT_HIDE_OTHER_HUD)
		{ int is_bar = (loop == 8 || loop == 9 || (loop >= 18 && loop <= 21));
#ifdef RT_HIDE_BARS
		  if (is_bar) continue;
#endif
#ifdef RT_HIDE_OTHER_HUD
		  if (!is_bar) continue;
#endif
		}
#endif

		if (sr_ptr->disp_flag!=0)
		{
			switch (sr_ptr->cpentry)
			{
				case P1_BACKPWR_SPEC:
					cp=control_panel_info+ENERGY_FILL_BAR;
//WIN95 COMPENSATE FOR PLAYSTATION ALIGN BUG
//WIN95					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0+2,sr_ptr->y0+1,RT_D80(p1_bar_view)-1,POWERBAR_Y_SIZE);
					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0+1,sr_ptr->y0+1,RT_D80(p1_bar_view),POWERBAR_Y_SIZE);
					(*rt156_legacy_cursor(cdb))->clut=score_pal;
					(*rt156_legacy_cursor(cdb))->tpage=control_floor_tpage;
					setUVWH((*rt156_legacy_cursor(cdb)),cp->u0,cp->v0,cp->w,cp->h);
					SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
					cdb->primcnt++;
					if (!RT_ADDFT4((*rt156_legacy_cursor(cdb)))) {	/* 3DO */
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
					(*rt156_legacy_cursor(cdb))++; }						/* next prim */
					break;

				case P2_BACKPWR_SPEC:
					cp=control_panel_info+ENERGY_FILL_BAR;
//WIN95 COMPENSATE FOR PLAYSTATION ALIGN BUG
//WIN95					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0+1-RT_D80(p2_bar_view),sr_ptr->y0+1,RT_D80(p2_bar_view)-1,POWERBAR_Y_SIZE);
					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0-RT_D80(p2_bar_view),sr_ptr->y0+1,RT_D80(p2_bar_view),POWERBAR_Y_SIZE);
					(*rt156_legacy_cursor(cdb))->clut=score_pal;
					(*rt156_legacy_cursor(cdb))->tpage=control_floor_tpage;
					setUVWH((*rt156_legacy_cursor(cdb)),cp->u0,cp->v0,cp->w,cp->h);
					SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
					cdb->primcnt++;
					if (!RT_ADDFT4((*rt156_legacy_cursor(cdb)))) {	/* 3DO */
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
					(*rt156_legacy_cursor(cdb))++; }						/* next prim */
					break;

				case P1_TURBO_SPEC:
					cp=control_panel_info+TURBO_FILL_BAR;
					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0,sr_ptr->y0,RT_D80(p1_turbo_view),TURBOBAR_Y_SIZE);
					(*rt156_legacy_cursor(cdb))->clut=score_pal;
					(*rt156_legacy_cursor(cdb))->tpage=control_floor_tpage;
					setUVWH((*rt156_legacy_cursor(cdb)),cp->u0,cp->v0,cp->w,cp->h);
					SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
					cdb->primcnt++;
					if (!RT_ADDFT4((*rt156_legacy_cursor(cdb)))) {	/* 3DO */
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
					(*rt156_legacy_cursor(cdb))++; }						/* next prim */
					break;

				case P2_TURBO_SPEC:
					cp=control_panel_info+TURBO_FILL_BAR;
					setXYWH((*rt156_legacy_cursor(cdb)),sr_ptr->x0-RT_D80(p2_turbo_view),sr_ptr->y0,RT_D80(p2_turbo_view),TURBOBAR_Y_SIZE);
					(*rt156_legacy_cursor(cdb))->clut=score_pal;
					(*rt156_legacy_cursor(cdb))->tpage=control_floor_tpage;
					setUVWH((*rt156_legacy_cursor(cdb)),cp->u0,cp->v0,cp->w,cp->h);
					SetSemiTrans((*rt156_legacy_cursor(cdb)),0);
					cdb->primcnt++;
					if (!RT_ADDFT4((*rt156_legacy_cursor(cdb)))) {	/* 3DO */
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
					(*rt156_legacy_cursor(cdb))++; }						/* next prim */
					break;

				case P1_NAME_SPEC:
					if (rt_hud34(cdb->ot_ptr,0,control_floor_tpage,score_pal,sr_ptr->x0+0,sr_ptr->y0+18,P1_NAME_TXT_X,P1_NAME_TXT_Y,name_wh[p1_name_char][0],name_wh[p1_name_char][1])) break;
					sprt=&(cdb->cp[sindex++]);
					sprt->clut=score_pal;
					sprt->u0=P1_NAME_TXT_X;
					sprt->v0=P1_NAME_TXT_Y;
					sprt->w=name_wh[p1_name_char][0];
					sprt->h=name_wh[p1_name_char][1];
					sprt->x0=sr_ptr->x0;
					sprt->y0=sr_ptr->y0+18;
					SetSemiTrans(sprt,0);
					cdb->primcnt++;
					if (!RT_ADDSPRT(sprt))	/* 3DO */
					AddPrim(cdb->ot_ptr,sprt);							// add to order table
					break;
				case P2_NAME_SPEC:
					if (rt_hud34(cdb->ot_ptr,1,control_floor_tpage,score_pal,sr_ptr->x0+2,sr_ptr->y0+18,P2_NAME_TXT_X,P2_NAME_TXT_Y,name_wh[p2_name_char][0],name_wh[p2_name_char][1])) break;
					sprt=&(cdb->cp[sindex++]);
					sprt->clut=score_pal;
					sprt->u0=P2_NAME_TXT_X;
					sprt->v0=P2_NAME_TXT_Y;
					sprt->w=name_wh[p2_name_char][0];
					sprt->h=name_wh[p2_name_char][1];
					sprt->x0=sr_ptr->x0+2;
					sprt->y0=sr_ptr->y0+18;
					SetSemiTrans(sprt,0);
					cdb->primcnt++;
					if (!RT_ADDSPRT(sprt))	/* 3DO */
					AddPrim(cdb->ot_ptr,sprt);							// add to order table
					break;
				case BAR_NULL:
					break;
				case PWRBAR_RA:			// special to flip texture
					cp=control_panel_info+sr_ptr->cpentry-1;
					setXY4((*rt156_legacy_cursor(cdb)), \
							sr_ptr->x0+cp->w,sr_ptr->y0, \
							sr_ptr->x0,sr_ptr->y0, \
							sr_ptr->x0+cp->w,sr_ptr->y0+cp->h, \
							sr_ptr->x0,sr_ptr->y0+cp->h);
					(*rt156_legacy_cursor(cdb))->clut=score_pal;
					(*rt156_legacy_cursor(cdb))->tpage=control_floor_tpage;
					SetUVWH((*rt156_legacy_cursor(cdb)),cp->u0,cp->v0,cp->w,cp->h);
					SetSemiTrans((*rt156_legacy_cursor(cdb)),1);
					cdb->primcnt++;
					if (!RT_ADDFT4((*rt156_legacy_cursor(cdb)))) {	/* 3DO */
					AddPrim(cdb->ot_ptr,(*rt156_legacy_cursor(cdb)));
					(*rt156_legacy_cursor(cdb))++; }						/* next prim */
					break;

				default:
					cp=control_panel_info+sr_ptr->cpentry;
					if (sr_ptr->cpentry>=4 && sr_ptr->cpentry<=25 && sr_ptr!=entry_21 && sr_ptr!=entry_22 && rt_hud34(cdb->ot_ptr,sr_ptr->cpentry-2,control_floor_tpage,score_pal,sr_ptr->x0,sr_ptr->y0,cp->u0,cp->v0,cp->w,cp->h)) break;
					sprt=&(cdb->cp[sindex++]);
					cp=control_panel_info+sr_ptr->cpentry;

					sprt->clut=score_pal;
					sprt->u0=cp->u0;
					sprt->v0=cp->v0;
					sprt->w=cp->w;
					sprt->h=cp->h;
					sprt->x0=sr_ptr->x0;
					sprt->y0=sr_ptr->y0;

					if (sr_ptr==entry_21 || sr_ptr==entry_22) 			// set semi trans for score bar
						SetSemiTrans(sprt,1);
					else SetSemiTrans(sprt,0);

					cdb->primcnt++;
					if (!RT_ADDSPRT(sprt))	/* 3DO */
					AddPrim(cdb->ot_ptr,sprt);							// add to order table
					break;
			}
		}
	}

	cdb->ot_ptr++;								/* next priority level */

    S255(rt45_hud[10]+=rt_hud45_clock()-hud45_start);
	return;
}

#else
void update_control_panel(void)
{
    int loop,asset,x,y,W,H,flip,semi,reused,logical=0,keys[8];
    unsigned long flags=rt147[1];
#ifdef RT147_TIMING
    unsigned long profile_start=rt147_clock();
#endif
    CPTPAGE *cp;
    CPENTRY *sr;
    unsigned long start=rt_hud45_clock();
    S255(rt45_hud[1]++);rt51_bars[1]++;
    /* Keep the original priority levels and reverse submission order. */
    cdb->ot_ptr++;S255(rt147[2]++);
    if(flags&2){
      extern int rt_skip_prims;
      if(rt_skip_prims){S255(rt147[3]++);cdb->ot_ptr++;
#ifdef RT147_TIMING
        rt147_record(profile_start);
#endif
        return;}
      keys[0]=RT_D80(p1_bar_view);keys[1]=RT_D80(p2_bar_view);
      keys[2]=RT_D80(p1_turbo_view);keys[3]=RT_D80(p2_turbo_view);
      keys[4]=p1_name_char;keys[5]=p2_name_char;keys[6]=(int)(flags&1);keys[7]=0;
      reused=rt147_hud_begin(cdb->ot_ptr,score_ram,sizeof(score_ram),keys,8,control_floor_tpage,score_pal);
#ifdef RT166_HUD
      /* v166: only the bar lengths changed. Move the four bar CELs of the
         cached HUD chain in place; any bar that cannot move rebuilds as before. */
      if(reused==-2){
        extern int rt166_hud_bar(int,int,int,int,int,int,int);
        extern int rt166_hud_commit(u_long *,const int *);
        extern void rt166_hud_abort(void);
        int ok=(flags&6)==6;
        for(loop=0;loop<SCORE_RAM_CNT && ok;loop++){
          sr=score_ram+loop;
          if(!sr->disp_flag || sr->cpentry==BAR_NULL) continue;
          if((flags&1) && (sr->cpentry==PUSHSTART || sr->cpentry==X_SHADWINS || (loop>=12 && loop<=17)))continue;
          switch(sr->cpentry){
          case P1_BACKPWR_SPEC:W=bar51_width(0,keys[0]);ok=rt166_hud_bar(loop,ENERGY_FILL_BAR,sr->x0+1,sr->y0+1,W,POWERBAR_Y_SIZE,keys[0]);break;
          case P2_BACKPWR_SPEC:W=bar51_width(1,keys[1]);ok=rt166_hud_bar(loop,ENERGY_FILL_BAR,sr->x0-W,sr->y0+1,W,POWERBAR_Y_SIZE,keys[1]);break;
          case P1_TURBO_SPEC:ok=rt166_hud_bar(loop,TURBO_FILL_BAR,sr->x0,sr->y0,keys[2],TURBOBAR_Y_SIZE,keys[2]);break;
          case P2_TURBO_SPEC:ok=rt166_hud_bar(loop,TURBO_FILL_BAR,sr->x0-keys[3],sr->y0,keys[3],TURBOBAR_Y_SIZE,keys[3]);break;
          }
        }
        if(ok)reused=rt166_hud_commit(cdb->ot_ptr,keys);
        else {rt166_hud_abort();reused=rt147_hud_begin(cdb->ot_ptr,score_ram,sizeof(score_ram),keys,8,control_floor_tpage,score_pal);}
      }
#endif
      if(reused>0){cdb->primcnt+=reused-1;cdb->ot_ptr++;
#ifdef RT147_TIMING
        rt147_record(profile_start);
#endif
        return;}
    }
    for(loop=0;loop<SCORE_RAM_CNT;loop++)
    {
        sr=score_ram+loop;
        if(!sr->disp_flag || sr->cpentry==BAR_NULL) continue;
        if((flags&1) && (sr->cpentry==PUSHSTART || sr->cpentry==X_SHADWINS || (loop>=12 && loop<=17)))continue;

        if((flags&6)==6){
          int key=0;
          switch(sr->cpentry){
          case P1_BACKPWR_SPEC:key=keys[0];break;
          case P2_BACKPWR_SPEC:key=keys[1];break;
          case P1_TURBO_SPEC:key=keys[2];break;
          case P2_TURBO_SPEC:key=keys[3];break;
          case P1_NAME_SPEC:key=keys[4];break;
          case P2_NAME_SPEC:key=keys[5];break;
          }
          if(rt147_hud_role(cdb->ot_ptr,loop,sr,sizeof(*sr),key)){
            cdb->primcnt++;logical++;continue;
          }
        }

#if defined(RT_HIDE_BARS) || defined(RT_HIDE_OTHER_HUD)
        { int is_bar=(loop==8 || loop==9 || (loop>=18 && loop<=21));
#ifdef RT_HIDE_BARS
          if(is_bar) continue;
#endif
#ifdef RT_HIDE_OTHER_HUD
          if(!is_bar) continue;
#endif
        }
#endif
        asset=sr->cpentry; x=sr->x0; y=sr->y0; flip=0; semi=0;
        switch(asset)
        {
        case P1_BACKPWR_SPEC:
            asset=ENERGY_FILL_BAR; x++; y++; W=bar51_width(0,RT_D80(p1_bar_view)); H=POWERBAR_Y_SIZE; break;
        case P2_BACKPWR_SPEC:
            asset=ENERGY_FILL_BAR; W=bar51_width(1,RT_D80(p2_bar_view)); x-=W; y++; H=POWERBAR_Y_SIZE; break;
        case P1_TURBO_SPEC:
            asset=TURBO_FILL_BAR; W=RT_D80(p1_turbo_view); H=TURBOBAR_Y_SIZE; break;
        case P2_TURBO_SPEC:
            asset=TURBO_FILL_BAR; x-=RT_D80(p2_turbo_view); W=RT_D80(p2_turbo_view); H=TURBOBAR_Y_SIZE; break;
        case P1_NAME_SPEC:
            asset=rt_hud45_name_asset(0); y+=18; W=name_wh[p1_name_char][0]; H=name_wh[p1_name_char][1]; break;
        case P2_NAME_SPEC:
            asset=rt_hud45_name_asset(1); x+=2; y+=18; W=name_wh[p2_name_char][0]; H=name_wh[p2_name_char][1]; break;
        case PWRBAR_RA:
            asset--; cp=control_panel_info+asset; W=cp->w; H=cp->h; flip=1; semi=1; break;
        default:
            cp=control_panel_info+asset; W=cp->w; H=cp->h;
            semi=(sr==entry_21 || sr==entry_22); break;
        }
#ifdef RT47_PERSISTENT_HUD
        if(!rt_hud47_draw(cdb->ot_ptr,loop,asset,control_floor_tpage,score_pal,x,y,W,H,flip,semi))
#endif
          rt_hud45_draw(cdb->ot_ptr,asset,control_floor_tpage,score_pal,x,y,W,H,flip,semi);
        cdb->primcnt++;logical++;
    }
    if(flags&2)rt147_hud_end(logical);
    cdb->ot_ptr++;
#ifdef RT147_TIMING
    rt147_record(profile_start);
#endif
    S255(rt45_hud[10]+=rt_hud45_clock()-start);
}

#endif

/******************************************************************************
 Function: void refresh_score(void)

 By: David Schwartz

 Date: May 1995

 Parameters: None

 Returns: None

 Description:	reinit the score panel stuff
******************************************************************************/
void refresh_score(void)
{
	setup_score_ram();
	SHOW_SCORES;
	update_knotches();
	update_pmsg();
	update_win_counters();
	if ( current_proc->pa8==p1_obj )
		load_p1_name();
	else load_p2_name();
	return;
}

/******************************************************************************
 Function: void load_control_page(void)

 By: David Schwartz

 Date: Mar 1995

 Parameters: None

 Returns: None

 Description:	load control page texture page and the p1 & p2 char names
******************************************************************************/
extern ADDRESS *name_anim_imgs[];
extern void *combo_heap[];
extern void *damage_s[];
extern void *hit_s[];
extern void *DANGER[];
extern void *TOASTY[];

ADDRESS *combo_perm_list[]=
{
	(ADDRESS *)damage_s,
	(ADDRESS *)hit_s,
	(ADDRESS *)DANGER,
	NULL
};

ADDRESS *misc_perm_list[]=
{
	(ADDRESS *)TOASTY,
	NULL
};

void load_control_page(void)
{
	WORD pchar;
	ADDRESS *src;
	RECT_PSX img;

	load_p1_name();
	load_p2_name();

	/* make combo text permanent */
	pchar=bkgd_base_tpage;					// save bkgd tpage
	bkgd_base_tpage=control_floor_tpage;		// fool routine to where bkgds are
	alloc_vram_perm_bg_list((ADDRESS *)combo_perm_list,&combo_heap);
	bkgd_base_tpage=pchar;					// restore bkgd tpage

	/* make misc (toasty) text permanent */
	pchar=bkgd_base_tpage;					// save bkgd tpage
	bkgd_base_tpage=load_tpage;		// fool routine to where bkgds are
	alloc_vram_perm_bg_list((ADDRESS *)misc_perm_list,&combo_heap);
	bkgd_base_tpage=pchar;					// restore bkgd tpage

	DrawSync(0);

	return;
}

void load_p1_name(void)
{
	WORD pchar;
	ADDRESS *src;
	RECT_PSX img;
#ifdef RT45_NATIVE_HUD
    rt_hud45_name(0,p1_name_char); return;
#else
	/* load p1 Name */
	pchar=p1_name_char;
	if (pchar>FT_NOOB)
		pchar=0;
	setRECT(&img,CP_TEXT_X+P1_NAME_TXT_X/2,(CP_TEXT_Y+P1_NAME_TXT_Y),((name_wh[pchar][0]+3)&(~3))/2,name_wh[pchar][1]);

	src=(ADDRESS*)uncompress_image((BYTE *)(name_anim_imgs[pchar]));
	LOADIMAGE(&img,src);
#endif
}

void load_p2_name(void)
{
	WORD pchar;
	ADDRESS *src;
	RECT_PSX img;
#ifdef RT45_NATIVE_HUD
    rt_hud45_name(1,p2_name_char); return;
#else
	/* load p2 Name */
	pchar=p2_name_char;
	if (pchar>FT_NOOB)
		pchar=0;
	setRECT(&img,CP_TEXT_X+P2_NAME_TXT_X/2,(CP_TEXT_Y+P2_NAME_TXT_Y),((name_wh[pchar][0]+3)&(~3))/2,name_wh[pchar][1]);

	src=(ADDRESS*)uncompress_image((BYTE *)(name_anim_imgs[pchar]));
	LoadImage(&img,src);
#endif
}
