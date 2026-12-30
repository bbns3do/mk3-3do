/* Test builds only: invoke the original victim reaction, not a replacement
   fatality animation. Retail pad/move detection is not altered by this file. */
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#include "mkgame.h"
#include "mkutil.h"
#include "mkreact.h"
#include "mkfatal.h"
#include "mkmain.h"
#include "rt_pit65.h"
#include "rt.h"
#if defined(RT65_DEFER_PIT) && defined(RT41_COMPARE)
#include "pit65_bank.h"
void rt_pit65_geometry_check(void)
{
    OBJECT *o;OBJECT *lists[4];int i,n;
    extern unsigned long pit65_stage_module[];
    rt65_pit[10]=pit65_stage_module[1];
    if(rt65_fatal || !p1_obj || gstate!=GS_FIGHTING || load_bkgd!=BKGD_PIT_MOD)return;
    lists[0]=baklst1;lists[1]=baklst2;lists[2]=baklst3;lists[3]=baklst4;
    for(i=0;i<4;i++)for(o=lists[i],n=0;o && n<NUM_OBJECTS;o=o->olink,n++) {
        int end=o->oypos.u.intpos+o->header.t_height;
        rt65_pit[17]++;
        if(end>PIT65_PLATFORM_BOTTOM) {
            rt65_pit[19]++;rt_fatal("Pit geometry below platform");
        }
    }
    rt65_pit[16]++;
}
#endif
#if defined(RT65_FORCE_FATAL) || defined(RT65_LIFECYCLE)
/* v200 test: --define RT200_FATAL_SWAP sends player 1 into the pit instead of player 2 */
#ifdef RT200_FATAL_SWAP
#define RT200_VICTIM p1_proc
#define RT200_WINNER p2_proc
#else
#define RT200_VICTIM p2_proc
#define RT200_WINNER p1_proc
#endif
volatile unsigned long rt65_fixture[10]={0x56363546,0,0,0,0,0,0,0,0,0};
void rt_pit65_fixture(unsigned long tick)
{
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc)return;
    rt65_fixture[6]=gstate;rt65_fixture[7]=(unsigned long)p2_obj->oypos.pos;
#ifndef RT65_FATAL_TICK
#define RT65_FATAL_TICK 300
#endif
#ifdef RT65_FORCE_FATAL
#ifdef RT65_FATAL_AFTER_BLAST
    if(tick>=RT65_FATAL_TICK && !rt65_fixture[1] && gstate==GS_FIGHTING) {   /* v182 test: also on the room above */
#else
    if(tick>=RT65_FATAL_TICK && !rt65_fixture[1] && gstate==GS_FIGHTING && !f_blast) {
#endif
        rt65_fixture[1]=tick;
        f_death=FAT_PIT;f_no_bonus=1;
        RT200_VICTIM->a10=0xedb00;
        fastxfer(RT200_WINNER,wait_forever);
        fastxfer(RT200_VICTIM,r_uppercut);
    }
    if(rt65_fixture[2]==4 && !rt65_fixture[3])rt65_fixture[3]=tick;
    /* Exercise cleanup after real rendered saws/gore, then enter again. */
    if(rt65_fixture[3] && tick>=rt65_fixture[3]+100 && !rt65_fixture[8]) {
        PROCESS *master=process_exist(PID_MASTER,0xffff);
        if(!master)rt_fatal("Pit fixture master missing");
        rt65_fixture[8]=1;rt65_fixture[2]=0;
        fastxfer(master,round_loop);
    }
    if(rt65_fixture[8] && !rt65_fixture[9] && tick>=rt65_fixture[3]+400 && gstate==GS_FIGHTING) {
        rt65_fixture[9]=tick;f_death=FAT_PIT;f_no_bonus=1;
        RT200_VICTIM->a10=0xedb00;fastxfer(RT200_WINNER,wait_forever);fastxfer(RT200_VICTIM,r_uppercut);
    }
#endif
#ifdef RT65_LIFECYCLE
    if(tick>=300 && !rt65_fixture[1] && gstate==GS_FIGHTING) {
        unsigned long **slot,*original[145];int i,j;
        extern void rt_pit65_memory_snapshot(void);
        extern unsigned long *pit65_fixups[],*pit65_fixups_end[];
        extern unsigned char pit_anims[];
        rt65_fixture[1]=tick;
        rt_pit65_memory_snapshot();
        for(i=0,slot=pit65_fixups;slot<pit65_fixups_end;slot++,i++)original[i]=(unsigned long*)**slot;
        for(j=0;j<3;j++) {
            if(!rt_pit65_load() || !rt65_fatal || rt_pit65_load())rt_fatal("Pit lifecycle load count");
            rt_pit65_memory_snapshot();
            for(i=0,slot=pit65_fixups;slot<pit65_fixups_end;slot++,i++)
                if(**slot!=(unsigned long)original[i]+(unsigned long)rt65_fatal-(unsigned long)pit_anims)rt_fatal("Pit lifecycle rebound pointer");
            rt_pit65_release();rt_pit65_release();
            rt_pit65_memory_snapshot();
            for(i=0,slot=pit65_fixups;slot<pit65_fixups_end;slot++,i++)
                if(**slot!=(unsigned long)original[i])rt_fatal("Pit lifecycle stale pointer");
            rt65_fixture[4]++;
        }
        rt65_fixture[3]=tick;
    }
#endif
}
#endif

#ifdef RT172_FORCE_THRU
#include "knock179.h"
/* v172 test builds only: start the original uppercut reaction on player 2 in
   the Soul Chamber, which knocks them through into the Balcony. Ticks of each
   knock-through: [1] trigger, [2] curback after, [3] round when triggered. */
volatile unsigned long rt172_hist[9];
volatile unsigned long rt172_fixture[8]={0x4b313746,0,0,0,0,0,0,0};
void rt172_force_thru(unsigned long tick)
{
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc)return;
    rt172_fixture[2]=curback;rt172_fixture[4]=gstate;rt172_fixture[5]=round_num;
    if(tick>=RT172_FORCE_THRU && !rt172_fixture[1] && gstate==GS_FIGHTING && curback==KNOCK_MOD_A && !f_blast) {
        rt172_fixture[1]=tick;rt172_fixture[3]=round_num;
        p2_proc->a10=0;
        fastxfer(p2_proc,r_uppercut);
    }
}
#endif

#ifdef RT216_FATALTEST
/* v216 test builds only: player 2 loses rounds 1 and 2 (bar to 0 RT216_FATALTICK ticks into
   each), and at "Finish him" player 1 starts fatality RT216_FATALTEST (1 or 2) after 60 ticks.
   [1] round 1 won [2] round 2 won [3] tick finish him seen [4] tick fatality started
   [5] winner_status seen [6] gstate */
#ifndef RT216_FATALTICK
#define RT216_FATALTICK 300
#endif
extern void do_fatality_1(void),do_fatality_2(void),do_pit_fatality(void),do_mercy(void);
volatile unsigned long rt216ft[8]={0x46543136};
volatile unsigned long rt216snap;
void rt216_finish_step(unsigned long tick)
{
    static unsigned long last_round=~0ul,rstart;
    rt216ft[5]=winner_status;rt216ft[6]=gstate;
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc)return;
    if(gstate==GS_FIGHTING && winner_status==0){
        if(round_num!=last_round){last_round=round_num;rstart=tick;}
#if RT216_FATALTEST==4 || RT216_FATALTEST==5 || RT216_FATALTEST==8
        /* mercy: player 1 wins round 1, player 2 round 2; in round 3 player 1 wins, shows mercy,
           and after the fight resumes wins again and does fatality 1 */
        if(tick>rstart+RT216_FATALTICK){
            if(round_num==1)p2_bar=0;
            else if(round_num==2)p1_bar=0;
            else if(round_num==3 && (!f_mercy || tick>rt216ft[2]+RT216_FATALTICK))p2_bar=0;
        }
    }
    {static int done;
#if RT216_FATALTEST==5
     /* v217 test: Finish him in round 3 (each fighter has won a round), and nothing more: the
        one-button finishers (mkmain.c rt217_onebutton) take the injected presses */
     if(winner_status==3 && round_num==3 && !rt216ft[1])rt216ft[1]=tick;
     if(winner_status==3 && round_num==3 && f_mercy && !rt216ft[3])rt216ft[3]=tick;
     if(0)
#endif
     if(winner_status==3 && round_num==3 && !f_mercy && !done){
        if(!rt216ft[1])rt216ft[1]=tick;
        if(tick>=rt216ft[1]+60 && p1_proc->pdata.p_action==ACT_STANCE){done=1;rt216ft[7]|=16;fastxfer(p1_proc,do_mercy);}
     }
     if(done==1 && f_mercy && winner_status==0 && gstate==GS_FIGHTING){done=2;rt216ft[2]=tick;}   /* the fight resumed */
     if(done==2 && winner_status==3 && !rt216ft[3])rt216ft[3]=tick;   /* the second "Finish him" */
    }
#else
        if(round_num<=2 && tick>rstart+RT216_FATALTICK){p2_bar=0;rt216ft[round_num]=tick;}
    }
    if(winner_status==3 && !rt216ft[3])rt216ft[3]=tick;
#endif
    {extern volatile unsigned long rt216miss[36];if(gstate==GS_PITFALL && !rt216miss[14])rt216miss[14]=tick;
     if(rt216ft[4] && !rt216miss[13] && tick>=rt216ft[4]+9)rt216miss[13]=0x80000000ul|(p2_proc->a10&0xfffff)|((unsigned long)p2_proc->pdata.p_action<<20);}
    /* the single-program bench goes on to a next match with the fight frames freed: stop the missing-frame log there
       (the disc's fight program exits after the match) */
    if(rt216ft[4] && round_num==1 && tick>rt216ft[4]+60){extern volatile unsigned long rt216miss[36];if(!rt216miss[17])rt216miss[17]=tick;}
#ifdef RT215_FRAMEUSE
    /* the frames the fatality and the end of the match drew, kept when the next match starts */
    if(rt216ft[4] && round_num==1 && !(rt216ft[7]&8) && tick>rt216ft[4]+60){   /* the next match's first round */
        extern volatile unsigned short rt215fu[2][512];static volatile unsigned short snap[2][512];int i;
        for(i=0;i<1024;i++)(&snap[0][0])[i]=(&rt215fu[0][0])[i];
        snap[0][0]|=0;rt216ft[7]|=8;rt216ft[0]=0x46543136;
        { extern volatile unsigned long rt216snap;rt216snap=(unsigned long)&snap[0][0]; }
    }
#endif
#if RT216_FATALTEST==5
    if(!rt216ft[4] && f_death && f_death!=-1)rt216ft[4]=tick;   /* a finisher started (by a button) */
    if(0)
#endif
#if RT216_FATALTEST==3 && defined(RT221_RIGHT)
    /* v221 test: both fighters at the arena's right end, then the camera's time to follow */
    {static unsigned long mv;extern short right_edge;
     if(rt216ft[3] && !mv && tick>=rt216ft[3]+20){short x=(short)(right_edge+SCRRGT-SCX(0x40));p2_obj->oxpos.u.intpos=x;p1_obj->oxpos.u.intpos=(short)(x-SCX(0x38));mv=tick;}
     if(!mv || tick<mv+150)return;}
#endif
    if(rt216ft[3] && !rt216ft[4] && tick>=rt216ft[3]+60 && winner_status==3 && p1_proc->pdata.p_action==ACT_STANCE){
        rt216ft[4]=tick;
#if RT216_FATALTEST==6
        {extern void stat_do_babality(void);fastxfer(p1_proc,stat_do_babality);}   /* v224: the babality */
#elif RT216_FATALTEST==7
        {extern void do_friendship(void);fastxfer(p1_proc,do_friendship);}   /* v224: the friendship */
#elif RT216_FATALTEST==8
        {extern void do_animality(void);p1_obj->oxpos.u.intpos=p2_obj->oxpos.u.intpos+(p1_obj->oxpos.u.intpos<p2_obj->oxpos.u.intpos?-SCX(0x38):SCX(0x38));
         fastxfer(p1_proc,do_animality);}   /* v224: the animality, after the mercy */
#elif RT216_FATALTEST==3
        /* the stage fatality: player 1 a close step from player 2, as q_pit_fatal requires */
        p1_obj->oxpos.u.intpos=p2_obj->oxpos.u.intpos+(p1_obj->oxpos.u.intpos<p2_obj->oxpos.u.intpos?-SCX(0x38):SCX(0x38));
        fastxfer(p1_proc,do_pit_fatality);
#else
        fastxfer(p1_proc,RT216_FATALTEST==2?do_fatality_2:do_fatality_1);   /* (4: after the mercy) */
#endif
    }
}
#endif

#ifdef RT183_ROUNDS
/* v184 test builds only: a 1-1 split so a match reaches round 3.  Round 1
   (after any forced knock-through): player 2's bar drops to 1; round 2:
   player 1's.  If the next hit has not landed 600 ticks later, the bar goes
   to 0.  [1..3] tick of each round's fight start, [4] rounds seen, [5] max round. */
volatile unsigned long rt183_rounds[8]={0x52313833,0,0,0,0,0,0,0};
void rt183_rounds_step(unsigned long tick)
{
    static unsigned long last_round,set_tick;
    if(!p1_obj || !p2_obj || gstate!=GS_FIGHTING)return;
    if(round_num!=last_round){last_round=round_num;set_tick=0;rt183_rounds[4]++;if(round_num<4)rt183_rounds[round_num]=tick;}
    if(round_num>rt183_rounds[5])rt183_rounds[5]=round_num;
    if(round_num>2)return;
#ifdef RT172_FORCE_THRU
    if(round_num==1 && !f_blast && curback==KNOCK_MOD_A)return;   /* let the knock-through happen first */
#endif
    if(tick<rt183_rounds[round_num]+RT183_ROUNDS)return;
    if(!set_tick){set_tick=tick;if(round_num==1){if(p2_bar>1)p2_bar=1;}else{if(p1_bar>1)p1_bar=1;}}
    else if(tick>set_tick+600){if(round_num==1)p2_bar=0;else p1_bar=0;}
}
#endif

#ifdef RT184_MOVES
/* v184 test builds only: specials on both sides, often in the same frame
   (Sub-Zero: ice clone, ice ball, sky ice; Kung Lao: hat, spin, teleport),
   started from stance every RT184_MOVES ticks. [1+p] moves started per player. */
extern void do_axe_up(void),do_back_breaker(void),do_bike(void),do_bomb_full(void),do_bomb_mid(void),do_fast_axe_up(void),do_floor_blade(void),do_ind_charge(void),do_ind_zap(void),do_inviso(void),do_jax_zap1(void),do_jax_zap2(void),do_kano_roll(void),do_kano_swipe(void),do_kano_zap(void),do_lao_spin(void),do_lao_tele(void),do_lao_zap(void),do_leg_throw(void),do_lia_anglez(void),do_lia_fly(void),do_lia_forward(void),do_lia_scream(void),do_noogy(void),do_quake(void),do_reflect(void),do_robo_air_grab(void),do_robo_net(void),do_robo_tele(void),do_robo_zap(void),do_robo_zap2(void),do_sg_pounce(void),do_sg_quake(void),do_sg_zap(void),do_shake(void),do_sky_ice_front(void),do_smoke_spear(void),do_sonya_zap(void),do_square_wave(void),do_st_zap1(void),do_st_zap2(void),do_st_zap3(void),do_stick_sweep(void),do_summon(void),do_super_kang(void),do_sw_zap(void),do_swat_bomb_hi(void),do_swat_bomb_lo(void),do_swat_zoom(void),do_sz_decoy(void),do_sz_forward_zap(void),do_tele_explode(void),do_tusk_blur(void),do_tusk_zap(void),jax_dash_punch(void),lk_bike_kick(void),lk_zap_hi(void),lk_zap_lo(void),shang_morph(WORD);
static void rt228_morph(void){WORD o=(current_proc->pdata.p_otherguy)->ochar;if(o==FT_ST || current_proc->pa8->ochar!=FT_ST)o=FT_ST;if(o==FT_ST)do_st_zap1();else shang_morph(o);}
#ifndef RT230_JITTER
#if defined(RT230_EVENTS) || defined(RT230_WHO)
#define RT230_JITTER(t) (((t)*7+(t)/13)%97)
#else
#define RT230_JITTER(t) 0
#endif
#endif
#ifndef RT230_DIST
#define RT230_DIST 150
#endif
volatile unsigned long rt184_moves[4]={0x4d313834};
#ifdef RT230_TRACE
volatile unsigned long rt230[2+3*700]={0x54323330};   /* test: tick, both fighters' actions, distance and player 1's height */
#ifdef RT230_WHO   /* v234 test: player 1 attacks out of every hold, and who is hit first. Records: hold start, attack start, attack, distance at it, release tick, victim's next action, first hit tick on him, on her, his first attack's tick, his action when she is hit */
#define W_HIT(a) ((a)==0x503 || (a)==0x504)   /* (0x6xx is the attacker's own follow-through) */
static void rt230_step(unsigned long tick)
{
    static unsigned long e[10],on,was1;unsigned long a=p2_proc->pdata.p_action,b=p1_proc->pdata.p_action,n=rt230[1],k;short x=p2_obj->oxpos.u.intpos-p1_obj->oxpos.u.intpos;if(x<0)x=-x;
    if(a==0x615 && !on){on=1;for(k=0;k<10;k++)e[k]=0;e[0]=tick;}
    if(on){
        if(!e[1] && b>=0x101 && b<=0x116 && b!=0x10f){e[1]=tick;e[2]=b;e[3]=x;}
        if(!e[4] && a!=0x615){e[4]=tick;e[5]=a;}
        if(!e[6] && W_HIT(a))e[6]=tick;
        if(!e[7] && W_HIT(b)){e[7]=tick;e[9]=a;}
        if(!e[8] && a>=0x101 && a<=0x119)e[8]=tick;
        if(e[4] && tick>e[4]+60){on=0;if(n<200){for(k=0;k<10;k++)rt230[2+10*n+k]=e[k];rt230[1]=n+1;}}
    }
    {static short f1,f2;if(!f1 || p1_bar>f1){f1=p1_bar;f2=p2_bar;}p1_bar=f1;p2_bar=f2;}
}
#elif defined(RT230_EVENTS)   /* one line per hold: start tick, ticks, ticks player 1 was free, distance at the start and end, victim's height at the start, his actions before and after, player 1's at the end, ticks on the ground, ticks near */
static void rt230_step(unsigned long tick)
{
    static unsigned long e[10],on,prev;unsigned long a=p2_proc->pdata.p_action,n=rt230[1],k;short x=p2_obj->oxpos.u.intpos-p1_obj->oxpos.u.intpos;if(x<0)x=-x;
    if(a==RT230_EVENTS && !on){on=1;for(k=0;k<10;k++)e[k]=0;e[0]=tick;e[3]=x;e[5]=(unsigned long)(p2_obj->oypos.u.intpos-p2_proc->pdata.p_ganiy);e[6]=prev;}
    if(a==RT230_EVENTS){e[1]++;if(p1_proc->pdata.p_action==ACT_STANCE)e[2]++;if(p2_obj->oypos.u.intpos==p2_proc->pdata.p_ganiy){e[8]++;if((x<=SCX(0x50) && p1_proc->pdata.p_action!=ACT_LIA_SCREAM) || e[9])e[9]++;}e[4]=x;}
    else if(on){on=0;e[6]=(e[6]<<16)|a;e[7]=p1_proc->pdata.p_action;if(n<200){for(k=0;k<10;k++)rt230[2+10*n+k]=e[k];rt230[1]=n+1;}}
    prev=a;
    {static short f1,f2;if(!f1 || p1_bar>f1){f1=p1_bar;f2=p2_bar;}p1_bar=f1;p2_bar=f2;}   /* nobody loses */
}
#else
static void rt230_step(unsigned long tick){unsigned long n=rt230[1];if(n<700 && p2_proc->pdata.p_action!=ACT_STANCE){rt230[2+3*n]=tick;rt230[3+3*n]=((unsigned long)p1_proc->pdata.p_action<<16)|(p2_proc->pdata.p_action&0xffff);rt230[4+3*n]=((unsigned long)(unsigned short)(p2_obj->oxpos.u.intpos-p1_obj->oxpos.u.intpos)<<16)|((p1_obj->oyvel.pos!=0)<<15)|((p1_obj->oypos.u.intpos-p1_proc->pdata.p_ganiy)&0x7fff);rt230[1]=n+1;}}
#endif
#endif
void rt184_moves_step(unsigned long tick)
{
    static unsigned long next[2];static unsigned int k[2];
#ifdef RT228_HAS_KANO
    static void (*const mv0[])(void)={do_kano_zap,do_kano_swipe,do_kano_roll,do_shake};
#endif
#ifdef RT228_HAS_SONYA
    static void (*const mv1[])(void)={do_sonya_zap,do_bike,do_leg_throw,do_square_wave};
#endif
#ifdef RT228_HAS_JAX
    static void (*const mv2[])(void)={do_jax_zap1,do_jax_zap2,jax_dash_punch,do_quake,do_noogy,do_back_breaker};
#endif
#ifdef RT228_HAS_INDIAN
    static void (*const mv3[])(void)={do_ind_zap,do_axe_up,do_reflect,do_ind_charge,do_fast_axe_up};
#endif
#ifdef RT228_HAS_SUBZERO
    
#ifdef RT230_TRACE
    static void (*const mv4[])(void)={do_sz_forward_zap};
#else
    static void (*const mv4[])(void)={do_sz_decoy,do_sz_forward_zap,do_sz_decoy,do_sky_ice_front};
#endif

#endif
#ifdef RT228_HAS_SWAT
    static void (*const mv5[])(void)={do_swat_bomb_hi,do_swat_bomb_lo,do_swat_zoom,do_stick_sweep,do_sw_zap};
#endif
#ifdef RT228_HAS_LIA
    static void (*const mv6[])(void)=
#ifdef RT230_TRACE
{do_lia_scream}
#else
{do_lia_anglez,do_lia_forward,do_lia_scream,do_lia_fly}
#endif
;
#endif
#ifdef RT228_HAS_ROBO1
    static void (*const mv7[])(void)={do_robo_zap,do_robo_zap2,do_robo_tele};
#endif
#ifdef RT228_HAS_ROBO2
    
#ifdef RT230_TRACE
    static void (*const mv8[])(void)={do_robo_net};
#else
    static void (*const mv8[])(void)={do_robo_net,do_bomb_full,do_bomb_mid,do_tele_explode,do_robo_air_grab};
#endif

#endif
#ifdef RT228_HAS_LAO
    static void (*const mv9[])(void)={do_lao_zap,do_lao_spin,do_lao_zap,do_lao_tele};
#endif
#ifdef RT228_HAS_TUSK
    
#ifdef RT230_TRACE
    static void (*const mv10[])(void)={do_tusk_blur};
#else
    static void (*const mv10[])(void)={do_tusk_zap,do_tusk_blur,do_floor_blade};
#endif

#endif
#ifdef RT228_HAS_SHEEVA
    static void (*const mv11[])(void)={do_sg_zap,do_sg_quake,do_sg_zap,do_sg_pounce};
#endif
#ifdef RT228_HAS_SHANG
    static void (*const mv12[])(void)={do_st_zap1,do_st_zap2,do_st_zap3,do_summon,rt228_morph};
#endif
#ifdef RT228_HAS_LIUKANG
    static void (*const mv13[])(void)={lk_zap_hi,lk_zap_lo,lk_bike_kick,do_super_kang};
#endif
#ifdef RT228_HAS_SMOKE
    
#ifdef RT230_TRACE
static void (*const mv14[])(void)={do_smoke_spear};
#else
static void (*const mv14[])(void)={do_smoke_spear,do_inviso,do_robo_tele,do_robo_air_grab};
#endif

#endif
    int p;
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc || gstate!=GS_FIGHTING || f_death)return;
#ifdef RT230_TRACE
    rt230_step(tick);
#endif
    for(p=0;p<2;p++){
        PROCESS *pr=p?p2_proc:p1_proc;OBJECT *o=p?p2_obj:p1_obj;
        if(tick<next[p] || pr->pdata.p_action!=ACT_STANCE)continue;
#ifdef RT228_SOLO   /* player 1 only, his first RT228_SOLO moves, always 150 pixels from a standing opponent */
#ifndef RT230_DRONE   /* v230 test: the opponent stays the CPU's */
        {extern void joy_begin(void);static int joy;if(!joy && p2_proc->pdata.p_action==ACT_STANCE){joy=1;p2_proc->pdata.p_flags|=PM_JOY;fastxfer(p2_proc,joy_begin);}}
#endif
#ifdef RT230_DRONE
        if(p)continue;
#else
        if(p || p2_proc->pdata.p_action!=ACT_STANCE)continue;
#endif
        k[0]%=RT228_SOLO;
#if !defined(RT230_EVENTS) && !defined(RT230_WHO)   /* (there the two stand where the fight has put them) */
        if(o->oxpos.u.intpos<p2_obj->oxpos.u.intpos)p2_obj->oxpos.u.intpos=o->oxpos.u.intpos+RT230_DIST;else p2_obj->oxpos.u.intpos=o->oxpos.u.intpos-RT230_DIST;
#endif
#endif
        next[p]=tick+RT184_MOVES+RT230_JITTER(tick);
#define MV228(n) if(o->ochar==n)fastxfer(pr,mv##n[k[p]++%(sizeof(mv##n)/sizeof(mv##n[0]))]);else
#ifdef RT228_HAS_KANO
        MV228(0)
#endif
#ifdef RT228_HAS_SONYA
        MV228(1)
#endif
#ifdef RT228_HAS_JAX
        MV228(2)
#endif
#ifdef RT228_HAS_INDIAN
        MV228(3)
#endif
#ifdef RT228_HAS_SUBZERO
        MV228(4)
#endif
#ifdef RT228_HAS_SWAT
        MV228(5)
#endif
#ifdef RT228_HAS_LIA
        MV228(6)
#endif
#ifdef RT228_HAS_ROBO1
        MV228(7)
#endif
#ifdef RT228_HAS_ROBO2
        MV228(8)
#endif
#ifdef RT228_HAS_LAO
        MV228(9)
#endif
#ifdef RT228_HAS_TUSK
        MV228(10)
#endif
#ifdef RT228_HAS_SHEEVA
        MV228(11)
#endif
#ifdef RT228_HAS_SHANG
        MV228(12)
#endif
#ifdef RT228_HAS_LIUKANG
        MV228(13)
#endif
#ifdef RT228_HAS_SMOKE
        MV228(14)
#endif
        continue;
        rt184_moves[1+p]++;
    }
}
#endif

#ifdef RT184_SURVEY
#include "mem.h"
/* v184 test builds only: each special in turn, in its own 400-tick window
   (window w -> move w%11; move 10 is a baseline with none forced), started
   from stance every 100 ticks by the fighter who owns it.  Per move:
   rt184_sv[4*m+0] most processes, [+1] most live objects, [+2] least free
   memory (DRAM+VRAM), [+3] times started. */
extern void do_sz_decoy(void),do_sz_forward_zap(void),do_sky_ice_on(void),do_sky_ice_behind(void),do_sky_ice_front(void),do_slide(void);
extern void do_lao_zap(void),do_lao_spin(void),do_lao_tele(void),do_lao_angle_kick(void);
volatile unsigned long rt184_sv[48]={0};   /* per move: [0] most extra processes [1] most extra objects [2] objects at most [3] starts */
void rt184_survey_step(unsigned long tick)
{
    static void (*const mv[10])(void)={do_sz_decoy,do_sz_forward_zap,do_sky_ice_on,do_sky_ice_behind,do_sky_ice_front,do_slide,
                                         do_lao_zap,do_lao_spin,do_lao_tele,do_lao_angle_kick};
    static unsigned long next,p0,o0;static int cur=-1;
    int m=(int)((tick/400)%11),n=0;PROCESS *pp;
    extern volatile unsigned long rt156[24];
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc || gstate!=GS_FIGHTING || f_death || winner_status){cur=-1;return;}
    for(pp=active_head;pp && n<200;pp=pp->plink)n++;
    if(cur>=0 && tick<next){
        if((unsigned long)n>p0 && (unsigned long)n-p0>rt184_sv[4*cur])rt184_sv[4*cur]=n-p0;
        if(rt156[6]>o0 && rt156[6]-o0>rt184_sv[4*cur+1])rt184_sv[4*cur+1]=rt156[6]-o0;
        if(rt156[6]>rt184_sv[4*cur+2])rt184_sv[4*cur+2]=rt156[6];
        return;
    }
    cur=-1;
    if(m<10){
        int lao=m>=6;PROCESS *pr;OBJECT *o;
        pr=(p1_obj->ochar==(lao?FT_LAO:FT_SUBZERO))?p1_proc:p2_proc;o=pr==p1_proc?p1_obj:p2_obj;
        if(pr->pdata.p_action==ACT_STANCE || (m==9 && distance_from_ground(o)>=SCY(0xa0))){
            if(m==9 && distance_from_ground(o)<SCY(0xa0))return;   /* the dive kick starts in the air */
            p0=n;o0=rt156[6];cur=m;next=tick+100;fastxfer(pr,mv[m]);rt184_sv[4*m+3]++;
        }
    }
}
#endif

#ifdef RT184_HEAVY
/* v184 test builds only: the two heaviest specials (ice clone, hat), thrown in
   the same tick whenever both fighters stand, at most every RT184_HEAVY ticks;
   if only one is free for 60 ticks it goes alone.  [1] together [2] alone */
extern void do_sz_decoy(void),do_lao_zap(void);
volatile unsigned long rt184_heavy[4]={0x48313834};
void rt184_heavy_step(unsigned long tick)
{
    static unsigned long next,wait;
    PROCESS *sz,*lao;int a,b;
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc || gstate!=GS_FIGHTING || f_death || winner_status || tick<next)return;
    sz=p1_obj->ochar==FT_SUBZERO?p1_proc:p2_proc;lao=sz==p1_proc?p2_proc:p1_proc;
    a=sz->pdata.p_action==ACT_STANCE;b=lao->pdata.p_action==ACT_STANCE;
    if(a && b){fastxfer(sz,do_sz_decoy);fastxfer(lao,do_lao_zap);rt184_heavy[1]++;next=tick+RT184_HEAVY;wait=0;return;}
    if(!(a||b)){wait=0;return;}
    if(++wait<60)return;
    if(a)fastxfer(sz,do_sz_decoy);else fastxfer(lao,do_lao_zap);
    rt184_heavy[2]++;next=tick+RT184_HEAVY;wait=0;
}
#endif

#ifdef RT235_COMBO
/* v235 test: every combo of player 1 against a player 2 who stands still. Is the victim out of his hit reaction between two hits
   of one combo? Record per combo: start (0 elbow, 1 knee) | late<<4 | pick<<8, hits, ticks from the first hit to the last, the longest
   time free between two hits, the hit that ended it, ticks from the first hit until she stands again */
int rt235_late,rt235_pick;
extern void do_elbow(void),do_knee(void);
volatile unsigned long rt235[2+6*200]={0x52323335};
static void rt235_wait(void){while(1)process_sleep(0x40);}
void rt235_step(unsigned long tick)
{
    static unsigned long next,first,lasthit,freeat,gap,gaphit,start,st0,k;static int on,hits,was,h0;
    int r,n=(int)rt235[1];
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc || gstate!=GS_FIGHTING || winner_status)return;
    p1_bar=p2_bar=100;
    if(!on){
        if(!next){next=tick+200;return;}
        if(tick<next || p1_proc->pdata.p_action!=ACT_STANCE || n>=200 || k>=160)return;
        st0=(k&1)|((k>>1&1)<<4)|((k>>2)<<8);rt235_late=k>>1&1;rt235_pick=(int)(k>>2);k++;
        p2_obj->oxpos.u.intpos=p1_obj->oxpos.u.intpos+50;p2_obj->oypos.u.intpos=p2_proc->pdata.p_ganiy;
        p2_proc->pdata.p_hit=0;p2_proc->pdata.p_flags&=~PM_REACTING;p2_proc->pdata.p_action=ACT_STANCE;
        fastxfer(p2_proc,rt235_wait);fastxfer(p1_proc,(st0&1)?do_knee:do_elbow);
        on=1;hits=0;first=lasthit=freeat=gap=gaphit=0;was=0;h0=0;start=tick;return;
    }
    r=(p2_proc->pdata.p_flags&PM_REACTING)!=0;
    if(r && (int)p2_proc->pdata.p_hit!=h0){
        if(hits && freeat && tick-freeat>gap){gap=tick-freeat;gaphit=hits;}
        if(hits && !freeat && (int)p2_proc->pdata.p_hit<=h0 && !gap){gap=1;gaphit=hits;}   /* let go and hit in the same tick */
        hits++;lasthit=tick;if(!first)first=tick;freeat=0;
    }
    h0=r?(int)p2_proc->pdata.p_hit:0;
    if(was && !r){freeat=tick;fastxfer(p2_proc,rt235_wait);}
    was=r;
    if((tick>start+12 && p1_proc->pdata.p_action==ACT_STANCE) || tick>start+400){
        unsigned long *e=(unsigned long*)&rt235[2+6*n];
        e[0]=st0;e[1]=hits;e[2]=lasthit-first;e[3]=gap;e[4]=gaphit;e[5]=tick-first;rt235[1]=n+1;on=0;next=tick+90;
    }
}
#endif

#ifdef RT235_KILL
/* v235 test: player 1 wins the match with the first hit of a combo and goes on with it (late presses, RT235_KILL: the branch;
   RT235_START 1: from the knee). RT235_AGAIN: once free she hits him again. Per match: first tick of "Finish him", hits after it, tick she is
   free (PM_FINISH), f_thatsall's tick, its end's tick, f_death's tick, hits when f_thatsall came, tick of the second attack */
int rt235_late=1,rt235_pick;unsigned long rt235_pad,rt235_fin;
#ifndef RT235_START
#define RT235_START 0
#endif
extern void do_elbow(void),do_knee(void);
volatile unsigned long rt235[2+8*40]={0x52323335};
static void rt235_wait(void){while(1)process_sleep(0x40);}
void rt235_step(unsigned long tick)
{
    static unsigned long last=~0ul,rs;static int st,h0,seen;volatile unsigned long *e;int h;
    if(!p1_obj || !p2_obj || !p1_proc || !p2_proc || rt235[1]>=40)return;
    e=&rt235[2+8*rt235[1]];
    if(gstate==GS_FIGHTING && winner_status==0){
        if(round_num!=last){last=round_num;rs=tick;st=0;}
        if(round_num==1){if(tick>rs+100)p2_bar=0;return;}
        if(round_num!=2)return;
        p1_bar=100;
        if(!st && tick>rs+200 && p1_proc->pdata.p_action==ACT_STANCE){
            st=1;h0=0;seen=0;for(h=0;h<8;h++)e[h]=0;
            p2_bar=1;p2_obj->oxpos.u.intpos=p1_obj->oxpos.u.intpos+50;p2_obj->oypos.u.intpos=p2_proc->pdata.p_ganiy;
            rt235_pick=RT235_KILL;fastxfer(p2_proc,rt235_wait);fastxfer(p1_proc,RT235_START?do_knee:do_elbow);
        }
    }
    if(!st)return;
    h=(p2_proc->pdata.p_flags&PM_REACTING)?(int)p2_proc->pdata.p_hit:0;
    if(h && h!=h0 && winner_status==3)e[1]++;
    h0=h;
    if(winner_status==3){
        if(!e[0])e[0]=tick;
        if(!e[2] && (p1_proc->pdata.p_flags&PM_FINISH))e[2]=tick;
        if(!e[3] && f_thatsall){e[3]=tick;e[6]=e[1];}
        if(!e[5] && f_death)e[5]=tick;
#ifdef RT235_FIN   /* one-button finishers: a high punch in the middle of the combo (nothing), then a low punch once she is free (fatality 2). [6]: the finisher that ran, 1 or 2 */
        {extern unsigned long rt235_pad;extern unsigned long rt235_fin;
         rt235_pad=((RT235_FIN&1) && tick>=e[0]+20 && tick<e[0]+25)?0x80:((RT235_FIN&2) && e[2] && tick>=e[2]+6 && tick<e[2]+11)?0x40:0;
         if(tick==e[0]+21)e[7]=e[0]+p1_proc->pdata.p_action;
         if(rt235_fin)e[6]=rt235_fin;}
#endif
#ifdef RT235_AGAIN
        if(e[2] && !e[7] && tick>e[2]+8 && p1_proc->pdata.p_action==ACT_STANCE){e[7]=tick;rt235_pick=0;p2_obj->oxpos.u.intpos=p1_obj->oxpos.u.intpos+50;fastxfer(p1_proc,do_elbow);}
#endif
    }else if(e[0]){e[4]=tick;st=0;rt235[1]++;}
}
#endif

#ifdef RT236_ACT
/* v236 test: player 1's action every fourth tick, to set beside the frames drawn */
volatile unsigned short rt236_act[4+4096]={0x5232,0x3336};
void rt236_step(unsigned long tick){if(p1_proc && !(tick&3) && tick<16384)rt236_act[4+(tick>>2)]=(unsigned short)p1_proc->pdata.p_action;}
#endif

#ifdef RT238_TRACE
/* v238 test: player 1 through a finisher: tick, x y (screen), flags, image size, frame */
extern int gCyrax;
volatile unsigned long rt238[2+6*400]={0x52323338};
void rt238_step(unsigned long tick)
{
    unsigned long n=rt238[1];volatile unsigned long *e=&rt238[2+6*n];P_RAM *p;
    if(n>=400 || !p1_obj || !gCyrax)return;
    p=(P_RAM *)p1_obj->oimg;
    e[0]=tick;e[1]=((unsigned long)(unsigned short)(p1_obj->oxpos.u.intpos-worldtlx.u.intpos)<<16)|(unsigned short)(p1_obj->oypos.u.intpos-worldtly.u.intpos);
    e[2]=((unsigned long)(unsigned short)p1_obj->oflags<<16)|(unsigned short)p1_obj->oflags2;
    e[3]=((unsigned long)(unsigned short)p1_obj->header.t_width<<16)|(unsigned short)p1_obj->header.t_height;
    e[4]=((unsigned long)(unsigned short)p->prpos.u.xpos<<16)|(unsigned short)p->prpos.u.ypos;e[5]=*(unsigned long *)(p->prsagptr+4);rt238[1]=n+1;
}
#endif
