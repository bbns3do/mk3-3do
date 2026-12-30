/* MK3 3DO port: gameplay recorder (RT_REC builds).
   Every game tick, a hash of the gameplay state is logged: game state, round,
   clock, win status, random-number state, both players' state, bars and wins,
   and every object in the foreground lists (position, velocity, gravity,
   depth, flags, size, palette, part offsets).  Only values that do not depend
   on where things sit in memory, so two engines can be compared tick by tick.
   For comparable runs the seed is fixed and player 1's pad comes from a
   script keyed by game tick (not by screen frame).  Build with -DRT_REC. */
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#include "mkgame.h"
#include "stdio.h"
#include "rt_pit65.h"

#ifdef RT_REC
extern short or1, or2, addend;          /* mkutil.c random-number state */
static unsigned long rec_tick, rec_buf[16];
static int rec_n;
#ifdef RT41_COMPARE
#ifndef RT_REC_CAPACITY
#define RT_REC_CAPACITY 4096
#endif
volatile unsigned long rt41_capacity=RT_REC_CAPACITY;
volatile unsigned long rt41_compare[RT_REC_CAPACITY+2] = { 0x56343148, 0 };
#endif

static unsigned long mix(unsigned long h, unsigned long w) { return (h ^ w) * 16777619u + (h >> 27); }

static unsigned long hash_list(unsigned long h, OBJECT *o)
{
  int n = 0;
#ifdef RT53_SHOWCASE
  int skipped53=0;extern int rt53_fixture_id;
#endif
  for(; o && n < 200; o = o->olink, n++)
    {
#ifdef RT53_SHOWCASE
      if(rt53_fixture_id && o->stringid==rt53_fixture_id){skipped53++;continue;}
#endif
      h = mix(h, (unsigned long)o->oxpos.pos); h = mix(h, (unsigned long)o->oypos.pos);
      h = mix(h, (unsigned long)o->oxvel.pos); h = mix(h, (unsigned long)o->oyvel.pos);
      h = mix(h, (unsigned long)o->ograv.pos); h = mix(h, (unsigned long)(unsigned short)o->ozval);
      h = mix(h, (unsigned long)o->oflags2); h = mix(h, (unsigned long)o->oflags);
      h = mix(h, (unsigned long)o->oid); h = mix(h, (unsigned long)o->ochar);
      h = mix(h, ((unsigned long)(unsigned short)o->header.t_width << 16) | (unsigned short)o->header.t_height);
      h = mix(h, ((unsigned long)(unsigned short)o->osize.u.xpos << 16) | (unsigned short)o->osize.u.ypos);
      h = mix(h, ((unsigned long)(unsigned short)o->opinfo.prpos.u.xpos << 16) | (unsigned short)o->opinfo.prpos.u.ypos);
    }
#ifdef RT53_SHOWCASE
  return mix(h,(unsigned long)(n-skipped53));
#else
  return mix(h, (unsigned long)n);
#endif
}

int rt_proc_max;
int rt184_nproc(void){extern struct process *active_head;struct process *pp=active_head;int n=0;while(pp && n<200){n++;pp=*(struct process **)pp;}return n;}
#ifdef RT184_PROCS
volatile unsigned long rt184_pids[72];
#endif
void rt_rec_tick(void)
{
  unsigned long h = 2166136261u;
  { extern struct process *active_head; int n_ = 0; struct process *pp_ = active_head; while(pp_ && n_ < 200) { n_++; pp_ = *(struct process **)pp_; } if(n_ > rt_proc_max) rt_proc_max = n_; }
#if (defined(RT_FPS) || defined(RT63_BENCH)) && !defined(RT41_COMPARE)
#ifdef RT63_BENCH
  {extern volatile unsigned long rt63_bench[];rec_tick++;rt63_bench[2]=rec_tick;}
#ifdef RT60_FORCE_TOASTY
  {extern void rt60_force_toasty(unsigned long);rt60_force_toasty(rec_tick);}
#endif
#ifdef RT168_FATAL_PROBE
  {extern void rt_pit65_fixture(unsigned long);rt_pit65_fixture(rec_tick);}  /* v168: finisher in a release memory layout */
#endif
#endif
#ifdef RT172_FORCE_THRU
  {extern void rt172_force_thru(unsigned long);rt172_force_thru(rec_tick);}
#endif
#if defined(RT235_COMBO) || defined(RT235_KILL)
  {extern void rt235_step(unsigned long);rt235_step(rec_tick);}
#endif
#ifdef RT236_ACT
  {extern void rt236_step(unsigned long);rt236_step(rec_tick);}
#endif
#ifdef RT238_TRACE
  {extern void rt238_step(unsigned long);rt238_step(rec_tick);}
#endif
#ifdef RT216_FATALTEST
  {extern void rt216_finish_step(unsigned long);rt216_finish_step(rec_tick);}
#endif
#ifdef RT183_ROUNDS
  {extern void rt183_rounds_step(unsigned long);rt183_rounds_step(rec_tick);}
#endif
#ifdef RT184_MOVES
  {extern void rt184_moves_step(unsigned long);rt184_moves_step(rec_tick);}
#endif
#ifdef RT184_HEAVY
  {extern void rt184_heavy_step(unsigned long);rt184_heavy_step(rec_tick);}
#endif
#ifdef RT185_DUMMY
  {volatile int i;for(i=0;i<RT185_DUMMY;i++);}   /* test builds only: CPU time, no logic */
#endif
#ifdef RT184_SURVEY
  {extern void rt184_survey_step(unsigned long);rt184_survey_step(rec_tick);}
#endif
#ifdef RT184_PROCS
  {extern volatile unsigned long rt184_pids[72];extern struct process *active_head;struct process *pp=active_head;int n=0;
   while(pp && n<200){n++;pp=*(struct process **)pp;}
   if((unsigned long)n>rt184_pids[1]){rt184_pids[0]=0x50313834;rt184_pids[1]=n;rt184_pids[2]=rec_tick;rt184_pids[3]=curback;rt184_pids[4]=gstate;
     for(pp=active_head,n=0;pp && n<64;n++,pp=*(struct process **)pp)rt184_pids[8+n]=((PROCESS*)pp)->procid;}}
#endif
#ifdef RT184_STACK
  {extern volatile unsigned long rt184_stk[4];extern int rt_stack_used(void);if(!(rec_tick&31)){int w=rt_stack_used();if((unsigned long)w>rt184_stk[1]){rt184_stk[1]=w;rt184_stk[2]=rec_tick;}}}
#endif
  return;   /* meter + scripted pad (timing runs): no hashing or printing */
#endif
#ifdef RT60_FORCE_TOASTY
  {extern void rt60_force_toasty(unsigned long);rt60_force_toasty(rec_tick);}
#endif
#if defined(RT65_FORCE_FATAL) || defined(RT65_LIFECYCLE)
  rt_pit65_fixture(rec_tick);
#endif
#ifdef RT172_FORCE_THRU
  {extern void rt172_force_thru(unsigned long);rt172_force_thru(rec_tick);}
#endif
#if defined(RT65_DEFER_PIT) && defined(RT41_COMPARE)
  rt_pit65_geometry_check();
#endif
#ifdef RT131_ORACLE
#ifdef RT138_MIXED_ONLY
  {extern void rt138_mixed_step(unsigned long);rt138_mixed_step(rec_tick);}
#elif defined(RT143_UI_ONLY)
  {extern volatile unsigned long rt138_oracle[];extern void rt140_ui_step(unsigned long);rt138_oracle[1]=100;rt140_ui_step(rec_tick);{extern void rt151_bar_step(void);rt151_bar_step();
#if defined(RT156_CHECK) && defined(RT156_POOLS)
{extern void rt156_hud_selftest(void);rt156_hud_selftest();}
#endif
}}
#else
  {extern void rt131_step(unsigned long);extern void rt133_step(unsigned long);rt131_step(rec_tick);rt133_step(rec_tick);{extern void rt138_shadow_step(unsigned long);rt138_shadow_step(rec_tick);}{extern void rt140_ui_step(unsigned long);rt140_ui_step(rec_tick);{extern void rt151_bar_step(void);rt151_bar_step();
#if defined(RT156_CHECK) && defined(RT156_POOLS)
{extern void rt156_hud_selftest(void);rt156_hud_selftest();}
#endif
}}}
#endif
#endif
  h = mix(h, gstate); h = mix(h, round_num); h = mix(h, winner_status); h = mix(h, (unsigned short)f_death);
  h = mix(h, ((unsigned long)(unsigned short)clk_tens << 16) | (unsigned short)clk_ones);
  h = mix(h, ((unsigned long)(unsigned short)or1 << 16) | (unsigned short)or2); h = mix(h, (unsigned short)addend);
  h = mix(h, p1_state); h = mix(h, p2_state); h = mix(h, p1_bar); h = mix(h, p2_bar);
  h = mix(h, p1_turbo); h = mix(h, p2_turbo); h = mix(h, p1_matchw); h = mix(h, p2_matchw);
  h = hash_list(h, objlst); h = hash_list(h, objlst2); h = hash_list(h, objlst3);
#ifdef RT41_COMPARE
  if(rt41_compare[1] < RT_REC_CAPACITY)
    {
      unsigned long count = rt41_compare[1];
      rt41_compare[count + 2] = h;
      rt41_compare[1] = count + 1;
    }
  rec_tick++;
#ifdef RT63_BENCH
  {extern volatile unsigned long rt63_bench[];rt63_bench[2]=rec_tick;}
#endif
#else
  rec_buf[rec_n++] = h;
  rec_tick++;
  if(rec_n == 16)
    {
      int i;
      printf("rec %06lu", rec_tick - 16);
      for(i = 0; i < 16; i++) printf(" %08lx", rec_buf[i]);
      printf("\n");
      rec_n = 0;
    }
#endif
}

/* the fixed seed (mkinit.c randomize) */
long rt_seed(long t) { (void)t; return 0x12345678; }

/* player 1's scripted pad, by game tick: a fixed pseudo-random sequence of
   moves (held 6-30 ticks each, directions and buttons), so a run exercises
   walking, jumping, ducking, blocks, attacks and specials the same way every
   time.  PSX pad bits as rt_read_pad() returns them. */
unsigned long rt_rec_pad(void)
{
#ifndef RT86_PAD_SEED
#define RT86_PAD_SEED 0xACE1u
#endif
  static unsigned long s = RT86_PAD_SEED, hold, cur, last_tick = 0xffffffffu;
  static const unsigned long dirs[] = { 0, 1<<12, 1<<13, 1<<14, 1<<15, (1<<13)|(1<<12), (1<<15)|(1<<12), (1<<14)|(1<<13), 1<<13, 1<<15 };
  static const unsigned long btns[] = { 0, 1<<7, 1<<6, 1<<4, 1<<5, 1<<2, 1<<0, 0, 0 };
#ifdef RT230_LIVE   /* v230 test: the injected presses, from the start of the fight */
  {extern unsigned long rt217_live_pad(void);return rec_tick>90?rt217_live_pad():0;}
#endif
#ifdef RT67_IDLE
  return 0;
#endif
#ifdef RT235_FIN
  {extern unsigned long rt235_pad;return rt235_pad;}
#endif
#if defined(RT235_COMBO) || defined(RT235_KILL)
  return 0;
#endif
#ifdef RT216_FATALTEST
  {extern volatile unsigned long rt216ft[8];if(RT216_FATALTEST==5 && rt216ft[1]){extern unsigned long rt217_live_pad(void);return rt217_live_pad();}   /* v217 test: the injected presses */
   if(rt216ft[3] || ((RT216_FATALTEST==4 || RT216_FATALTEST==8) && rt216ft[1]))return 0;}   /* v216 test: hands off at "Finish him" */
#endif
#ifdef RT67_PAN
  {unsigned long phase=rec_tick%1000,pad=phase<350?(1<<15):phase<800?(1<<13):0;return pad;}
#endif

#ifdef RT58_SWIPE
  {
    unsigned long phase;
    if(rec_tick<180)return rec_tick>=100 && rec_tick<140 ? 1<<13 : 0;
    phase=(rec_tick-180)%120;
    if(phase<4)return 1<<14;
    if(phase<8)return 1<<13;
    if(phase<10)return (1<<13)|(1<<7);
    if(phase>=50 && phase<85)return 1<<13;
    return 0;
  }
#endif
  if(rec_tick != last_tick)
    {
      last_tick = rec_tick;
      if(hold == 0)
        {
          s ^= s << 7; s ^= s >> 9; s ^= s << 8; s &= 0xffffffffu;
          cur = dirs[s % 10] | btns[(s >> 8) % 9];
          hold = 6 + ((s >> 16) % 25);
        }
      hold--;
    }
  return cur;
}
#else
void rt_rec_tick(void) { }
long rt_seed(long t) { return t; }
#endif

/* stack high-water mark of the game's processes (RT_STATS builds): the
   deepest use of any process stack, in words (stacks start zeroed) */
#include "mkos.h"
#ifdef RT184_STACK
volatile unsigned long rt184_stk[4]={0x53313834};
#endif
int rt_stack_used(void)
{
  int i, k, worst = 0;
  for(i = 0; i < NUM_PROCESS; i++)
    {
#ifdef RT161_GAMEPLAY
      PROCESS *pr=process161_slot(i);
      const ADDRESS *s;
      if(!pr)continue;s=pr->Stack;
#else
      const ADDRESS *s = process_ram[i].Stack;
#endif
      for(k = 0; k < STKSIZE - 2 && s[k] == 0; k++) ;
      if(STKSIZE - k > worst) worst = STKSIZE - k;
    }
  return worst;
}
