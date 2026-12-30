/******************************************************************************
 File: mkpal.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Palette Routines
******************************************************************************/
#include "win_port.h"

/* INCLUDES */
#include "system.h"

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkos.h"
#include "mkpal.h"

/******************************************************************************
 Function: void init_paltrans_queue(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	initialize the queue for palette transfers
******************************************************************************/
__inline void init_paltrans_queue(void)
{
	paltrans_start=paltrans_end=paltrans_queue;				/* set empty queue (start=end=qstart) */

	return;
}

/******************************************************************************
 Function: WORD findpal(WORD *pal_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: pal_id - pal id to find

 Returns: color pal # the pal_id is using
		  0xffff - pal not found

 Description:	find the color map # to which the given palette is assigned
******************************************************************************/
WORD findpal(WORD *pal_id)
{
	WORD l;

	for (l=0;l<NUM_PALS;l++)
		if (palram[l].palid==pal_id)
			return(l);

	return(UNKNOWN_PAL);
}

/******************************************************************************
 Function: void clear_pal(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	clear out palette allocation ram
******************************************************************************/
void clear_pal(void)
{
	init_paltrans_queue();

	clear_fore_pal();

	clear_back_pal();


#if DEBUG
	usefpcnt=usebpcnt=0;
#endif

	return;
}

/******************************************************************************
 Function: void clear_fore_pal(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	clear out foreground palette map ram
******************************************************************************/
void clear_fore_pal(void)
{
	int l;

	for (l=0;l<NUM_F_PALS;l++)
		memset(fpalram+l,0,sizeof(PALINFO));

	return;
}

/******************************************************************************
 Function: void clear_back_pal(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	clear out background palette map ram
******************************************************************************/
void clear_back_pal(void)
{
	int l;

	for (l=0;l<NUM_B_PALS;l++)
		memset(bpalram+l,0,sizeof(PALINFO));

	return;
}

/******************************************************************************
 Function: void palset_xfer(WORD,WORD,WORD *)

 By: David Schwartz

 Date: Sept 1994

 Parameters: cx - vram x addr
 			 cy - vram y addr
 			 clut - ptr to CLUT data

 Returns: the clut # that this entry uses

 Description:	add a palette transfer to queue
******************************************************************************/
static short rt_flevel[PALQ_MAX_ENTRY];	/* 3DO: fade level of each queued transfer (-1: plain palette) */
void palset_xfer(WORD cx,WORD cy,WORD *clut)
{
	//WIN95 problem with bad pallets????
	if ( (ADDRESS)clut < RT_ADDR_MIN )	/* 3DO: see psxlib.h */
		return;

#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("px: end at",(int)(paltrans_end));}
#endif
	paltrans_end->csx=cx;
	paltrans_end->csy=cy;
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("px: xy",(int)(clut));}
#endif
	paltrans_end->count=(*(*(LONG **)&(clut))++);
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("px: count",(int)(paltrans_end->count));}
#endif
	paltrans_end->csrc=(ADDRESS *)clut;

	if ( 0 > paltrans_end->count || 256 < paltrans_end->count )
		return;

#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("px: index",(int)(paltrans_end-paltrans_queue));}
#endif
	rt_flevel[paltrans_end-paltrans_queue]=-1;	/* 3DO: a plain palette */
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("px: level set",(int)(rt_flevel));}
#endif
	paltrans_end=((paltrans_end+1)==paltrans_queue+PALQ_MAX_ENTRY) ? paltrans_queue:paltrans_end+1;

	return;
}

/* 3DO: a fade step of palette clut at level, queued like palset_xfer; the
   faded entries are computed only when cels use them (rt_gpu.c) */
void rt_fade_xfer(WORD cx,WORD cy,WORD *clut,WORD level)
{
	if ( (ADDRESS)clut < RT_ADDR_MIN )
		return;

	paltrans_end->csx=cx;
	paltrans_end->csy=cy;
	paltrans_end->count=(*(*(LONG **)&(clut))++);
	paltrans_end->csrc=(ADDRESS *)clut;

	if ( 0 > paltrans_end->count || 256 < paltrans_end->count )
		return;

	rt_flevel[paltrans_end-paltrans_queue]=level;
	paltrans_end=((paltrans_end+1)==paltrans_queue+PALQ_MAX_ENTRY) ? paltrans_queue:paltrans_end+1;
}

/******************************************************************************
 Function: WORD get_fore_pal(WORD *pal_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: pal_id - ptr to CLUT data

 Returns: the clut # that this entry uses

 Description:	allocate a palette for the incoming CLUT (FOREGROUNDS)
******************************************************************************/
WORD get_fore_pal(WORD *pal_id)
{
	PALINFO *palptr;
	short l=0;
	WORD cx,cy;

	palptr=palram;
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("gfp: in",(int)(pal_id));}
#endif

	/* search, if id already exists in palette maps */
	while (l<NUM_PALS)
	{
		if (palptr->palid==pal_id)
		{
			palptr->palcnt++;				/* inc # of objects using this palette */
			return(getClut((FORE_CLUT_START_X+((l%CLUT_FACTOR)<<CLUT_SHIFT_SIZE)),(FORE_CLUT_START_Y+(l/CLUT_FACTOR))));
		}
		palptr++;
		l++;
	}

	/* find a spare palette */
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("gfp: searched",(int)(palram));}
#endif
	l=0;
	palptr=fpalram;

	while (l<NUM_F_PALS)
	{
#ifdef BLOCK_PAL_TICK
		if (palptr->palcnt==0 ) 
#else
		if (palptr->palcnt==0 && (palptr->paltime==0 || palptr->paltime!=tick))
#endif
		{
			//setup palette transfer
#ifdef RT205_MARKS
	{extern void rt205_mark(const char *,int);rt205_mark("gfp: spare",(int)(l));}
#endif
			palset_xfer((cx=FORE_CLUT_START_X+((l%CLUT_FACTOR)<<CLUT_SHIFT_SIZE)),(cy=FORE_CLUT_START_Y+(l/CLUT_FACTOR)),pal_id);
			palptr->palcnt++;				/* inc # of objects using this palette */
			palptr->palid=pal_id;		/* set id */

#if DEBUG
			usefpcnt++;
#endif

			#ifdef RT205_MARKS
				{extern void rt205_mark(const char *,int);rt205_mark("gfp: done",(int)(cx));}
			#endif
			return(getClut(cx,cy));
		}

		l++;
		palptr++;

	}

#if DEBUG
	while (1)
	{
		POLLING;
	}
#endif

	return(0);									/* no available palettes */
}

/******************************************************************************
 Function: WORD get_back_pal(WORD *pal_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: clut - ptr to CLUT data

 Returns: the clut # that this entry uses

 Description:	allocate a palette for the incoming CLUT (BACKGROUNDS)
******************************************************************************/
WORD get_back_pal(WORD *pal_id)
{
	PALINFO *palptr;
	WORD l=0;
	WORD cx,cy;

	palptr=palram;

	/* search, if id already exists in palette maps */
	while (l<NUM_PALS)
	{
		if (palptr->palid==pal_id)
		{
			palptr->palcnt++;				/* inc # of objects using this palette */
			return(getClut((FORE_CLUT_START_X+((l%CLUT_FACTOR)<<CLUT_SHIFT_SIZE)),(FORE_CLUT_START_Y+(l/CLUT_FACTOR))));
		}
		palptr++;
		l++;
	}

	/* find a spare palette */
	l=0;
	palptr=bpalram;

	while (l<NUM_B_PALS)
	{
#ifdef BLOCK_PAL_TICK
		if (palptr->palcnt==0 )
#else
		if (palptr->palcnt==0 && (palptr->paltime==0 || palptr->paltime!=tick))
#endif 
		{
			//setup palette transfer
			palset_xfer((cx=FORE_CLUT_START_X+(((NUM_F_PALS+l)%CLUT_FACTOR)<<CLUT_SHIFT_SIZE)),(cy=FORE_CLUT_START_Y+((NUM_F_PALS+l)/CLUT_FACTOR)),pal_id);
			palptr->palcnt++;				/* inc # of objects using this palette */
			palptr->palid=pal_id;		/* set id */
#if DEBUG
			usebpcnt++;
#endif
			return(getClut(cx,cy));
		}
		l++;
		palptr++;

	}

		return(get_fore_pal(pal_id));
#if 0
	while (1)
	{
		POLLING;
	}
#endif

	return(0);									/* no available palettes */
}

/******************************************************************************
 Function: void free_pal(WORD clut_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: clut_id - clut id to free

 Returns: None

 Description:	free a palette
******************************************************************************/
void free_pal(WORD clut_id)
{
	short l;
	PALINFO *palptr;

	/* convert clut id into palram index */
	l=(clut_id-getClut(FORE_CLUT_START_X,FORE_CLUT_START_Y))>>CLUT_ID_SHIFT;

	if (l>=NUM_PALS) LOCKUP;

	palptr=palram+l;

	switch (palptr->palcnt)
	{
		case 0:
			LOCKUP;
			break;
		case 1:
			palptr->paltime=tick;			/* remember ticked freed, since can't allocate same tick */
#if DEBUG
		if (l<NUM_F_PALS)
			usefpcnt--;
		else usebpcnt--;
#endif
		default:
			palptr->palcnt--;
	}

	return;
}

/******************************************************************************
 Function: void unget_pal(WORD clut_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: clut_id - clut id to free

 Returns: None

 Description:	clears out a palettes allocation count
******************************************************************************/
void unget_pal(WORD clut_id)
{
	short l;
	PALINFO *palptr;

	/* convert clut id into palram index */
	l=(clut_id-getClut(FORE_CLUT_START_X,FORE_CLUT_START_Y))>>CLUT_ID_SHIFT;

	if (l>=NUM_PALS) LOCKUP;

	palptr=palram+l;

	if (palptr->palcnt>0)
		palptr->paltime=tick;			/* remember ticked freed, since can't allocate same tick */

	palptr->palcnt=0;

#if DEBUG
	if (l<NUM_F_PALS)
		usefpcnt--;
	else usebpcnt--;
#endif

	return;
}

/******************************************************************************
 Function: void blow_pal(WORD *pal_id)

 By: David Schwartz

 Date: Sept 1994

 Parameters: clut_id - clut id to free

 Returns: None

 Description:	zero out the address and color count of a palette map entry
******************************************************************************/
void blow_pal(WORD *pal_id)
{
	short l=0;
	PALINFO *palptr=palram;

	/* find entry to blow up */
	while (l<NUM_PALS)
	{
		if (palptr->palid==pal_id)
		{
			palptr->palcnt=0;				/* kill count */
			palptr->palid=0;				/* kill id */
#if DEBUG
	if (l<NUM_F_PALS)
		usefpcnt--;
	else usebpcnt--;
#endif
			return;
		}
		palptr++;
		l++;
	}
	return;
}


/******************************************************************************
 Function: void transfer_palettes(void)

 By: David Schwartz

 Date: Sept 1994

 Parameters: None

 Returns: None

 Description:	transfers all palettes in queue
******************************************************************************/

void LoadMk3Palette(u_short *srcpal,int nelem, int x,int y);

void transfer_palettes(void)
{
#ifdef RT166_VDL
	/* 3DO v166: a tick whose queued transfers are all fade steps at one level
	   is shown through the display colour table; anything else falls back. */
	{
		extern int rt166_vdl_active(void);extern void rt166_vdl_abort(void);
		extern int rt166_vdl_step(const u_short *,int,int,int,int);extern void rt166_vdl_set(int);
		if(rt166_vdl_active() && paltrans_start!=paltrans_end)
		{
			PALQENT *e=paltrans_start;int level=-1,uniform=1;
			while(e!=paltrans_end)
			{
				int l=rt_flevel[e-paltrans_queue];
				if(((u_short)(e->count))>256 || l<0 || (level>=0 && l!=level)){uniform=0;break;}
				level=l;
				e=((e+1)==paltrans_queue+PALQ_MAX_ENTRY) ? paltrans_queue:e+1;
			}
			if(uniform)
			{
				e=paltrans_start;
				while(e!=paltrans_end && uniform)
				{
					if(!rt166_vdl_step((u_short *)e->csrc,e->count,level,e->csx,e->csy))uniform=0;
					else e=((e+1)==paltrans_queue+PALQ_MAX_ENTRY) ? paltrans_queue:e+1;
				}
				paltrans_start=e;
				if(uniform){rt166_vdl_set(level);return;}
			}
			rt166_vdl_abort();
		}
	}
#endif
	while (paltrans_start != paltrans_end)
	{
		if(((u_short)(paltrans_start->count)) > 256)
			continue;

		if ( rt_flevel[paltrans_start-paltrans_queue]>=0 )	/* 3DO */
		{ extern void rt_fade_palette(const u_short *, int, int, int, int);
		  rt_fade_palette((u_short *)paltrans_start->csrc,paltrans_start->count,rt_flevel[paltrans_start-paltrans_queue],paltrans_start->csx,paltrans_start->csy); }
		else
		LoadMk3Palette((u_short *)paltrans_start->csrc,paltrans_start->count,
					   paltrans_start->csx, paltrans_start->csy );

		if ((++paltrans_start)==(paltrans_queue+PALQ_MAX_ENTRY))		/* wrap ptr if needed */
			paltrans_start=paltrans_queue;
	}
	return;
}
