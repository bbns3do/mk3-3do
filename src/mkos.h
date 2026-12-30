/******************************************************************************
 File: mkos.h

 By: David Schwartz

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III Operating System Header
******************************************************************************/

#ifndef __mk_os_h__
#define __mk_os_h__

/*
 *	DEFINITIONS
 */
#if defined(RT225_ROSTER)
#define NUM_PROCESS	96			/* v225: Kano's laser fatality passes 48 (smoke and body parts); a ceiling only: the pool grows as needed (the original has 94) */
#elif defined(RT182_KNOCK)
#define NUM_PROCESS	80			/* v182: the Street rounds after the knock-through (the pool grows as needed) */
#elif defined(RT168_BRIDGE) || defined(RT182_STREET)
#define NUM_PROCESS	64			/* v168: the Bridge's blowing papers add about 20 processes (v182: so do the Street's) */
#else
#define NUM_PROCESS	48			/* 3DO: 36 at most measured in a fight (was 94) */
#endif

/* p_comp_flag sync values */
#define PC_CLEAR			0x0000				// no sync
#define PC_DIZZY			0x0002				// dude dizzy sync
#define PC_ROBO_AIR			0x0003				// robo2 air grab slam sync
#define PC_SCREAM_WAKE		0x0004				// lia scream sync
#define PC_PSEL_JOIN		0x0005				// psel join in sync
#define PC_FLASH_WAKE		0x0006				// psel white box flash sync
#define PC_SPEECH_WAKE		0x0007				// psel speech call sync
#define PC_ROBO_LIMB_WAKE	0x0008				// robot tele explode limb sync
#define PC_NET_WAKE			0x0009				// robot net sync
#define PC_SUSPEND_WAKE		0x000a				// general suspend wake sync
#define PC_TARGET_WAKE		0x000b				// robot cruise missle target sync
#define PC_RHAT_WAKE		0x000c				// kung lao hat wake
#define PC_PSEL_WAIT		0x000d				// waiting for psel wake
#define PC_CURSOR_LOOP		0x000e				// select cursor loop
#define PC_WAITF_WAKE		0x000f				// wait forever wakeup
#define PC_WAIT_SPEAR2		0x0010				// at waiting_for_spear2
#define PC_WAIT_SPEAR		0x0011				// at waiting_for_spear
#define PC_BLOCK_SHAKE_WAKE	0x0012				// wake from block_shake_ani
#define PC_FATAL_WAIT		0x0013				// fataility waiting
#define PC_PIT_STOP			0x0014				// end of pit scroll
#define PC_INIT_DONE		0x0015				// initials done
/* Process strorage */
typedef struct ps_data {
	WORD *p_joyport;				/* points to joystick switch port location */
	struct object *p_otherguy;				/* ptr to other guys object */
	struct process *p_otherproc;		/* other guys process */
	OBJECT *p_slave;				/* slave object */
	ADDRESS *p_anitab;					/* current animation table */
	ADDRESS p_store1;					/* long storage #1 */
	ADDRESS p_store2;					/* long storage #2 */
	ADDRESS p_store3;					/* long storage #3 */
	ADDRESS p_store4;					/* long storage #4 */
	ADDRESS p_store5;					/* long storage #5 */
	ADDRESS p_store6;					/* long storage #6 */
	ADDRESS p_store7;					/* long storage #7 */
	ADDRESS p_store8;					/* long storage #8 */
	LONG p_dronevar1;					/* drone variable 1 */
	WORD p_otheract;				/* drone info: other dudes last action */
	WORD p_anirate;					/* animation speed */
	WORD p_anicount;				/* animation count */
	WORD p_action;					/* current action */
	short p_ganiy;					/* grounded animation point y */
	WORD p_flags;					/* more flags */
	WORD p_downcount;				/* # of ticks i have been ducking */
	WORD p_stk;							/* strike table i am using */
	WORD p_hitby;						/* i was "hit by" this last */
	WORD p_damage;					// (16) - damage (for combo message)
	WORD p_power;					// (8)  - power (for invincibilities)
	WORD p_block;					// (8)  - block count
	WORD p_hit;						// (8)  - hit count
} PDATA;

/* Process Structure */
typedef struct process {
	struct process *plink;			// link THIS MUST BE FIRST FIELD
	CONTEXT	p_context;				// registers for context switching
	int		endmark;				// Check for stack overflow
	ADDRESS Stack[STKSIZE-2];       // Stack ram for process 
#ifndef RT161_GAMEPLAY
	ADDRESS StackTop[2];			// Top of Stack with pad
#endif

	PDATA pdata;					/* process data */
	WORD procid;					/* process ID */
	WORD ptime;						/* sleep timer */
	WORD joyindex;					/* joy jump table index */
	WORD p_comp_flag;				/* used in place of looking if a process is at a code point */

	struct object *pa8;				/* ptr to object */
	void *pa9;						/* ptr to animation table */

	ADDRESS a0;						/* temp storage for parameter passing */
	ADDRESS a1;						/* temp storage for parameter passing */
	ADDRESS a2;						/* temp storage for parameter passing */
	ADDRESS a3;						/* temp storage for parameter passing */
	ADDRESS a4;						/* temp storage for parameter passing */
	ADDRESS a5;						/* temp storage for parameter passing */
	ADDRESS a6;						/* temp storage for parameter passing */
	ADDRESS a7;						/* temp storage for parameter passing */
	ADDRESS a10;					/* temp storage for parameter passing */
	ADDRESS a11;					/* temp storage for parameter passing */
	ADDRESS a14;					/* temp storage for parameter passing */
} PROCESS;


#ifdef RT161_GAMEPLAY
/* The original initial SP was the START of the eight-byte top pad. That pad
   was above the usable descending stack. Place pdata at that same address. */
#define PROCESS_STACK_TOP(pr) (&(pr)->pdata)
#else
#define PROCESS_STACK_TOP(pr) ((pr)->StackTop)
#endif
#define InitProcessStack( pr ) 	    \
	(pr->p_context.c_stackptr = pr->p_context.c_frameptr = (ADDRESS)PROCESS_STACK_TOP(pr), pr->p_context.unused[2] = 0)


/*
 *	RAM
 */
__EXTERN__ PROCESS *active_head;			/* ptr to head of active process list */
__EXTERN__ PROCESS *free_head;				/* ptr to head of available process list */
__EXTERN__ PROCESS *current_proc;			/* ptr to the ptr of the current process */
#if defined(RT161_GAMEPLAY) && !defined(RT185_FULL_BLOOD)
/* v185: blood drops past their setup run as small records the dispatcher
   steps in place (mkblood.c), carved from free process slabs (rt_process161.inc) */
#define RT185_LIGHT 1
#define RT185_STRIDE 248
#define RT185_SLAB_SLOTS 15
extern int rt185_nlent;
int rt185_is_light(PROCESS *);
#define RT185_TAG 0xB10D0185u   /* in a drop record's saved pc: never a code address */
#define RT185_IS_LIGHT(p) ((p)->p_context.c_wakeup==(ADDRESS)RT185_TAG)
PROCESS *rt185_light_alloc(void);
void rt185_swap(PROCESS *light,WORD ticks);
void rt185_light_step(void);
#endif
#ifdef RT161_GAMEPLAY
#define PROCESS161_HOT 20
__EXTERN__ PROCESS *process_ram;	/* v252: rt/rt_proc252.c: in the program, or on the heap where that saves it a page */
PROCESS *process161_slot(unsigned int);
void process161_selftest(void);
#else
__EXTERN__ PROCESS process_ram[NUM_PROCESS];
#endif
/* memory allocation for all processes */
__EXTERN__ CONTEXT main_context;			/* storage for main context switcher */
__EXTERN__ volatile WORD irq_timer;						/* irq timer */
__EXTERN__ volatile WORD tick;							/* game clock tick counter */

#if MK_EJBBUG
__EXTERN__ WORD pcount;
__EXTERN__ WORD pmax;
#endif

/*
 *	PROTOTYPES
 */
void process_initialize(void);
PROCESS *process_create(WORD,void (*func)(void));
void process_kill(PROCESS *);
void process_kill_class(WORD,WORD);
PROCESS *process_exist(WORD,WORD);
void process_suicide(void);
void process_dispatch(void);
void process_sleep(WORD);
void timer_interrupt(void);

// in context.asm  note the "int" return types.  This hopefully wil flag the MSVC compiler that EAX is trashed
// by these functions.

// for debugging
int _swapstacks_(CONTEXT *);
#define swapstacks() { _swapstacks_(&main_context); }

int context_switch(CONTEXT *,CONTEXT *);
int context_kill_switch(CONTEXT *);
int context_init_main(CONTEXT *);
int context_jump(CONTEXT *);

/*
 *	MACROS
 */
#define CREATE(id,func)	process_create(id,func)
#ifdef RT161_GAMEPLAY
PROCESS *process_fx(WORD id,void (*func)(void));		/* v255: a drop of blood or a hat's ring: left out (NULL) when memory is short (rt_process161.inc) */
#define CREATE_FX(id,func)	process_fx(id,func)
#else
#define CREATE_FX(id,func)	process_create(id,func)
#endif

/* stack_jump, this routine resets the stack and jumps to the
	specified routine, essentially starting from scratch
*/
#define stack_jump_joy(_wake,_joy) \
		{ \
		current_proc->joyindex=(_joy); \
		stack_jump(_wake); \
		}

#define stack_jump(_wakeup) \
		{ \
		current_proc->p_context.c_frameptr=current_proc->p_context.c_stackptr=(ADDRESS)PROCESS_STACK_TOP(current_proc); \
		current_proc->p_context.c_wakeup=(ADDRESS)(_wakeup); \
		context_jump(&(current_proc->p_context)); \
		}


#endif	/* __mk_os_h__ */

