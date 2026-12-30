/******************************************************************************
 File: mkos.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Operating System Routines
******************************************************************************/
#include "win_port.h"
#ifdef RT214_BBOX
extern void bb214_mark(unsigned long);
#endif
#include "system.h"

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkos.h"
#include "mkgame.h"
#include "mkutil.h"
#include "mkmain.h"
#include "mkani.h"

#include "rt_process161.inc"

/******************************************************************************
 Function: process_initialize()

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: None

 Returns: None

 Description:	This function sets up the active and free process link lists.
 				It also sets the active and process head ptrs.
******************************************************************************/
void process_initialize()
{
int loop;

	active_head = NULL;
#ifdef RT161_GAMEPLAY
	{extern void proc252(void);proc252();}
	process161_initialize();
#else
	free_head = process_ram;

#if MK_EJBBUG
	pcount=0;
#endif

	// link up process ram into a list

	for (loop=0;loop<NUM_PROCESS-1;loop++)
	{
		process_ram[loop].plink=&process_ram[loop+1];
#ifndef BLOCK_MEMOVERFLOW_CHECK
		process_ram[loop].endmark = 0xffffffff;
#endif
	}

	process_ram[NUM_PROCESS-1].plink=NULL;

#endif

	current_proc=(PROCESS *)&active_head;  // kludgy but will make a NULL

	context_init_main((CONTEXT *)&main_context);

	return;
}

/******************************************************************************
 Function: process_create(WORD procid,void(*func_ptr)())

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: func_ptr - ptr to code to execute for process
			 procid - id of process

 Returns: ptr to newly created process

 Description:	This function removes a process from the free list and links it
				into the active list.  If there are no available processes then
				the function returns with no new process created.
******************************************************************************/
PROCESS *process_create(WORD procid,void (*func)(void))
{
	PROCESS *new_proc=NULL;

#if DEBUG
	short	test;

	if (procid==0)
	{
		test=0;
		while (test==0)
			POLLING;
	}

#endif

#ifdef RT161_GAMEPLAY
	if(!free_head)process161_extend();
#endif
	if(free_head != NULL)
	{
		new_proc=free_head;			// remove a process from free list 
		free_head=free_head->plink;	// link free head to next free process 

		new_proc->plink=current_proc->plink; // link new process ahead of current process

		current_proc->plink = new_proc;	// link current process to new process

		// initialize context from current process
		new_proc->p_context = current_proc->p_context;

		InitProcessStack(new_proc);
		new_proc->p_context.c_wakeup=(ADDRESS)func;		// set wakeup point

		new_proc->ptime=1;	// set sleep time to start process right away 
		new_proc->procid=procid;	// set id 

		new_proc->joyindex=0;							// clear joy index 
		new_proc->p_comp_flag=PC_CLEAR;

#ifdef RT185_CLEAN_PDATA
		/* test builds only: no stale data from the record's last process */
		{WORD k0=new_proc->procid,k1=new_proc->ptime,k2=new_proc->joyindex,k3=new_proc->p_comp_flag;
		 memset((char*)new_proc+offsetof(PROCESS,Stack),0,sizeof(PROCESS)-offsetof(PROCESS,Stack));
		 new_proc->procid=k0;new_proc->ptime=k1;new_proc->joyindex=k2;new_proc->p_comp_flag=k3;}
#endif
		new_proc->pa8=current_proc->pa8;
		new_proc->pa9=current_proc->pa9;
		new_proc->a10=current_proc->a10;
		new_proc->a11=current_proc->a11;

#if MK_EJBBUG
		pcount++;
		if (pcount>pmax)
			pmax=pcount;
#endif

		return(new_proc);
	}

	ermac(16);
	return(NULL);
}

/******************************************************************************
 Function: process_kill(PROCESS *kill_proc)

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: kill_proc - ptr to process to remove from the active list and add
						 the process to the start of the free list

 Returns: None

 Description:	 This routine will remove the kill_proc from the active list and
				 place it on the free list.  This routine cannot kill the currently
				 active process, use suicide.  If you try to kill yourself, the
				 routine will just return
******************************************************************************/
void process_kill(PROCESS *kill_proc)
{
	PROCESS *proc_ptr;

	if (kill_proc==NULL || kill_proc==current_proc)			/* don't kill self, use suicide */
		return;

	proc_ptr=(PROCESS *)&active_head;

	while (proc_ptr->plink != NULL)
	{

		if (kill_proc==proc_ptr->plink)
		{
			proc_ptr->plink=kill_proc->plink;		/* unlink kill node from active */

#ifdef RT185_LIGHT
			if (RT185_IS_LIGHT(kill_proc)) return;	/* v185: a blood drop's small record: off the list is free */
#endif
			kill_proc->plink=free_head;		/* insert killed node at the top of the free list */
			free_head=kill_proc;

#if MK_EJBBUG
			pcount--;
#endif
			return;
		}

		proc_ptr=proc_ptr->plink;			/* next process */
	}

#if MK_EJBBUG
	wait_forever();
#endif /* MK_EJBBUG */

	return;
}

/******************************************************************************
 Function: process_kill_class(WORD killid,WORD mask)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters:	killid - class of processes to kill
				mask - mask bits of zero are don't cares

 Returns: None

 Description:	 This routine will kill a class of process from the active list
				 and place them on the free list.  This routine will not kill
				 the currently active process.
******************************************************************************/
void process_kill_class(WORD killid,WORD mask)
{
	PROCESS *proc_ptr;
	PROCESS *proc_prev;

	killid &=mask;							/* form match */

	proc_ptr=(PROCESS *)&active_head;

	while (proc_ptr->plink != NULL)
	{
		proc_prev=proc_ptr;					/* save previous process */

		proc_ptr=proc_ptr->plink;			/* point to next process */

		if (killid == (proc_ptr->procid & mask) && (proc_ptr != current_proc))
		{
			proc_prev->plink=proc_ptr->plink;	/* unlink killed node from active */

#ifdef RT185_LIGHT
			if (!RT185_IS_LIGHT(proc_ptr))		/* v185: a blood drop's small record: off the list is free */
#endif
			{
			proc_ptr->plink=free_head;		/* insert killed node at the top of the free list */

			free_head=proc_ptr;
			}

			proc_ptr=proc_prev;				/* go back to prev */

#if MK_EJBBUG
			pcount--;
#endif
		}
	}

	return;
}

/******************************************************************************
 Function: PROCESS *process_exist(WORD existid,WORD mask)

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters:	existid - class of proc id to check
				mask - mask bits of zero are don't cares, mask to check

 Returns: pointer to process or NULL

 Description:	 This routine will find one calling process, other than the current process
******************************************************************************/
PROCESS *process_exist(WORD existid,WORD mask)
{
	PROCESS *proc_ptr;

	existid &=mask;							/* form match */

	proc_ptr=(PROCESS *)&active_head;

	while (proc_ptr->plink != NULL)
	{
		proc_ptr=proc_ptr->plink;

		if (existid == (proc_ptr->procid & mask) && (proc_ptr != current_proc))
			return(proc_ptr);
	}

	return(NULL);
}

/******************************************************************************
 Function: process_suicide(void)

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: None

 Returns: None

 Description:	 This routine will kill the current process and set the current
				 process to the previous process in the active list
******************************************************************************/
void process_suicide()
{
	PROCESS *proc_ptr,*proc_prev;
	PROCESS *proc_kill;

	proc_ptr=(PROCESS *)&active_head;

	proc_kill = current_proc;

	while (proc_ptr->plink != NULL)
	{
		proc_prev=proc_ptr;
		proc_ptr=proc_ptr->plink;

		if (proc_ptr==proc_kill)
		{
			proc_prev->plink=proc_kill->plink;		/* unlink killed node from active */

			proc_kill->plink=free_head;		/* insert killed node at the top of the free list */
			free_head=proc_kill;

			current_proc=proc_prev;

#if MK_EJBBUG
			pcount--;
#endif

			context_kill_switch((CONTEXT *)&main_context);

		}
	}

	wait_forever();

	return;
}

/******************************************************************************
 Function: process_dispatch(void)

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: None

 Returns: None

 Description:	 This routine is the main loop for the MK Operating System.  It
 				 will traverse the link list of active process and perform a context
				 switch on each active process.  The process will then run until completion
				 and a process_Suicide is invoked or until process_Sleep is invoked.  In either
				 case a context switch will bring the program flow back to this routine, which
				 will then move to the next process to invoke.
******************************************************************************/
#if 0
void validate_process(void)
{
	PROCESS *ptemp;

	ptemp=(PROCESS *)&active_head;

	while ( ptemp->plink != NULL )
	{
		if ( ptemp->plink<process_ram || ptemp->plink>(process_ram+sizeof(process_ram)) )
			LOCKUP;
		else ptemp=ptemp->plink;
	}
}
#endif

extern void Win95_OUT(char*buff);
extern int pheap_beginmark;
extern int pheap_endmark;

int InMainProc = 1;	// kludgy but will make a NULL
#ifdef RT214_SPCHECK
/* v214 test: per call site, the least stack room left (bytes above Stack[0]) when it ran on a game
   process's stack; [15] the site that went lowest (+1) */
volatile long rt214s[16]={0x53503134,99999,99999,99999,99999,99999,99999,99999,99999,99999,99999,99999,99999,99999,99999,0};
void rt214_sp(int k)
{
	char here;long room;
	if(InMainProc || !current_proc)return;
	room=(long)(&here-(char *)&current_proc->Stack[0]);
	if(room<rt214s[k]){rt214s[k]=room;if(room<rt214s[14]){rt214s[14]=room;rt214s[15]=k;}}
}
#endif

#ifdef RT185_LIGHT
/* the running drop process becomes the small record at its place in the list */
void rt185_swap(PROCESS *light,WORD ticks)
{
	PROCESS *cur=current_proc,*pp=(PROCESS *)&active_head;
	memcpy(&light->pdata,&cur->pdata,sizeof(PROCESS)-offsetof(PROCESS,pdata));
	light->p_context=cur->p_context;light->p_context.c_wakeup=(ADDRESS)RT185_TAG;light->endmark=0xffffffff;
#if PAL_VERSION==1
	ticks=(ticks*50)/60;if(ticks==0)ticks=1;
#endif
	light->ptime=ticks;
	while(pp->plink && pp->plink!=cur) pp=pp->plink;
	pp->plink=light;light->plink=cur->plink;
	cur->plink=free_head;free_head=cur;
	current_proc=light;{extern volatile unsigned long rt185[8];rt185[1]++;}
	context_kill_switch((CONTEXT *)&main_context);
}
#endif
void process_dispatch()
{
#ifdef RT161_GAMEPLAY
	unsigned long clock161;
#endif
#ifdef RT161_CHECK
	if(!rt161[10] && !rt161[22]){rt161[22]=1;process161_selftest();}
#endif
	InMainProc = 0;
		
	current_proc=(PROCESS *)&active_head;				/* set current to start of list */

	POLLING;

	timer_interrupt();

	irq_timer=0;

#ifndef BLOCK_MEMOVERFLOW_CHECK
	{
	int loop;
#ifdef RT161_GAMEPLAY
	process161_guards();
#else
	for (loop=0;loop<NUM_PROCESS-1;loop++)
		if ( process_ram[loop].endmark != 0xffffffff )
			Win95_OUT("Stack overflow\n\r");
#endif

	if ( pheap_beginmark != 0xFFFFFFFF )
		Win95_OUT("Player heap corubted\n\r");

	if ( pheap_endmark != 0xFFFFFFFF )
		Win95_OUT("Player heap corubted\n\r");
	}
#endif

#ifdef RT161_GAMEPLAY
	if (f_pause<PAUSE_OFF) {
		while(current_proc->plink) {
			current_proc=current_proc->plink;
			if(PROCESS161_TICK(current_proc,clock161)) {
#ifdef RT185_LIGHT
				if(RT185_IS_LIGHT(current_proc)) rt185_light_step(); else
#endif
				{
#ifdef RT214_BBOX
				bb214_mark(0x10000000ul|((unsigned long)(current_proc->procid&0xffff)<<8)|(((unsigned long)current_proc>>4)&0xff));
#endif
				context_switch(&current_proc->p_context,&main_context);
#ifdef RT214_BBOX
				bb214_mark(0x11000000ul|(unsigned long)(current_proc->procid&0xffff));
#endif
				}
			}
		}
	} else {
		while(current_proc->plink) {
			current_proc=current_proc->plink;
			if((current_proc->procid&0xff00)==PID_PAUSE && PROCESS161_TICK(current_proc,clock161))
				context_switch(&current_proc->p_context,&main_context);
		}
	}
#else
	if (f_pause<PAUSE_OFF)
	{
		/* normal dispatch routine */
		while (current_proc->plink != NULL)
		{
			current_proc=current_proc->plink;

			if ( current_proc->ptime > 14000 )
			{
				if (--(current_proc->ptime)==0)		/* sleep until process time is zero */
				{
					context_switch(&(current_proc->p_context),(CONTEXT *)&main_context);
//					validate_process();
				}
			}
			else 
			{
				if (--(current_proc->ptime)==0)		/* sleep until process time is zero */
				{
					context_switch(&(current_proc->p_context),(CONTEXT *)&main_context);
//					validate_process();
				}
			}
		}
	}
	else
	{
		/* pause dispatch, only look at pause class processes */
		while (current_proc->plink != NULL)
		{
			current_proc=current_proc->plink;
			if ((current_proc->procid & 0xff00)== PID_PAUSE)		// only check paused processes
			{
				if ( current_proc->ptime > 14000 )
				{
					if (--(current_proc->ptime)==0)		/* sleep until process time is zero */
						context_switch(&(current_proc->p_context),(CONTEXT *)&main_context);
				}
				else
				{
					if (--(current_proc->ptime)==0)		/* sleep until process time is zero */
						context_switch(&(current_proc->p_context),(CONTEXT *)&main_context);
				}
			}

		}
	}

#endif

	InMainProc = 1;

	return;

}

/******************************************************************************
 Function: process_sleep(WORD sleep_time)

 By: David Schwartz

 Date: Aug 5, 1994

 Parameters: None

 Returns: None

 Description:	 This routine will set a process's sleep time and then context switch
				 back to the dispatch routine.
******************************************************************************/
void process_sleep(WORD sleep_time)
{
#if PAL_VERSION==1
	current_proc->ptime=(sleep_time*50)/60;			/* set sleep time */
	if ( current_proc->ptime==0 )
		current_proc->ptime=1;
#else



	current_proc->ptime=sleep_time;			/* set sleep time */
#endif

	context_switch((CONTEXT *)&main_context,&(current_proc->p_context));

	return;
}

/******************************************************************************
 Function: timer_interrupt()

 By: David Schwartz

 Date: Aug 8, 1994

 Parameters: None

 Returns: None

 Description:	This function runs once every time through the exec loop (MAIN DISPATCHER)
			    It is responsible for updating a timer.  This routine can be used for auditing
				and other timeing issues if needed.
******************************************************************************/
void timer_interrupt(void)
{
	timecnt +=irq_timer;

	if (timecnt>ONE_SECOND)
	{
		timecnt=0;
	}

	return;
}


