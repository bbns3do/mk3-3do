/* Original process layout, context switching and full stacks. Allocate the
   less frequently used records in stable four-record slabs, up to all 48. */
#ifdef RT161_GAMEPLAY
#define PROCESS161_BLOCK 4
#define PROCESS161_BLOCKS ((NUM_PROCESS-PROCESS161_HOT+PROCESS161_BLOCK-1)/PROCESS161_BLOCK)
static PROCESS *process161_blocks[PROCESS161_BLOCKS];
static unsigned int process161_count=PROCESS161_HOT;
volatile unsigned long rt161[24]={0x53313631,1,PROCESS161_HOT,0,0,(STKSIZE-2)*sizeof(ADDRESS),PROCESS161_HOT};
extern void *rt156_alloc(unsigned long);
extern void rt_fatal(const char *);
extern void *memcpy(void *,const void *,unsigned int);
extern int memcmp(const void *,const void *,unsigned int);
typedef char process161_clock_alignment[(offsetof(PROCESS,procid)&3)==0?1:-1];
typedef char process161_stack_space[offsetof(PROCESS,pdata)-offsetof(PROCESS,Stack)==(STKSIZE-2)*sizeof(ADDRESS)?1:-1];
typedef char process161_stack_top[offsetof(PROCESS,pdata)==1072?1:-1];
typedef char process161_slab_capacity[(NUM_PROCESS-PROCESS161_HOT)%PROCESS161_BLOCK==0?1:-1];
/* procid:ptime is one aligned big-endian word. Preserve the ID and the
   original unsigned 16-bit timer wrap, including 0 -> 65535. */
#define PROCESS161_TICK(p,t) \
  ((t)=*(unsigned long*)&(p)->procid, \
   (t)=((t)&0xffff0000u)|(((t)-1)&65535u), \
   *(unsigned long*)&(p)->procid=(t), !((t)&65535u))
PROCESS *process161_slot(unsigned int n)
{
  if(n<PROCESS161_HOT)return &process_ram[n];
  if(n>=process161_count)return 0;
  n-=PROCESS161_HOT;return process161_blocks[n/PROCESS161_BLOCK]+n%PROCESS161_BLOCK;
}
/* v255: may a drop of blood or a ring of Kung Lao's hat make the pool grow? Only while enough memory stays for what a fight can't
   go on without (RT255_KEEP): Sindel's fight with Kung Lao ran out of it on the Balcony after the Soul Chamber's
   knock-through (19 KB free there). A drop that may not is left out. [1] left out [2] blocks in the slack */
#ifndef RT255_KEEP
#define RT255_KEEP 9216
#endif
#define RT255_BYTES (PROCESS161_BLOCK*sizeof(PROCESS))
volatile unsigned long rt255[4]={0x46585235};
/* v255: a program's memory comes in 32 KB pages; what is left of its last page after its data (Image$$ZI$$Limit) belongs to it and
   nobody uses it. The pool's first blocks are made there; they are given back last. */
extern unsigned long rt255_lim[2];   /* rt/rt_slack255.s: where the program starts and ends */
static unsigned int rt255_n;         /* blocks that fit there (process161_initialize) */
static int rt255_grow(void)
{
  extern long rt255_free(void);
  return process161_count<NUM_PROCESS && (rt255[2]<rt255_n || rt255_free()>=(long)(RT255_BYTES+RT255_KEEP));
}
/* a new block of four records, wherever there is room; 0 if there is none (vital: the game stops with the message) */
static PROCESS *rt255_new(int vital)
{
  extern void *rt184_try_alloc(unsigned long);extern void *memset(void *,int,unsigned int);
  PROCESS *b=0;
#ifdef RT182_KNOCK
  extern void *rt184_tail_slab(unsigned long);b=(PROCESS*)rt184_tail_slab(RT255_BYTES);   /* the knock slot's reserve first: it holds nothing else */
#endif
  if(!b && rt255[2]<rt255_n)b=(PROCESS*)memset((unsigned char*)((rt255_lim[1]+15)&~15ul)+rt255[2]++*RT255_BYTES,0,RT255_BYTES);
  if(!b)b=(PROCESS*)(vital?rt156_alloc:rt184_try_alloc)(RT255_BYTES);
  if(b){
    process161_blocks[(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK]=b;
    process161_count+=PROCESS161_BLOCK;rt161[2]=process161_count;rt161[3]++;rt161[4]+=RT255_BYTES;
  }
  return b;
}
static void rt255_link(PROCESS *b)   /* onto the free list, in order */
{
  int n;for(n=PROCESS161_BLOCK;n--;){b[n].endmark=0xffffffff;b[n].plink=free_head;free_head=&b[n];}
}
#ifdef RT185_LIGHT
/* v185: a free four-record slab is lent to blood drops, which run as small
   records once past their setup.  A record is used only at its head (links
   and context, bytes 0-55) and its tail (pdata on, 1072-1215) when it does
   not run on its own stack, so records 248 bytes apart interleave without
   touching each other's used bytes: 15 drops in a slab that holds 4
   processes.  A drop slot is free when it is not on the active list.  The
   pool takes empty slabs back before it grows (rt185_reclaim). */
typedef char rt185_layout[(offsetof(PROCESS,Stack)==56 && offsetof(PROCESS,pdata)==1072 && sizeof(PROCESS)==1216)?1:-1];
typedef char rt185_stride[(RT185_STRIDE>=1216-1072 && 4*RT185_STRIDE<=1072-56 && 5*RT185_STRIDE>=1216 && (RT185_SLAB_SLOTS-1)*RT185_STRIDE+1216<=PROCESS161_BLOCK*1216)?1:-1];
typedef char rt185_hot[(PROCESS161_HOT%PROCESS161_BLOCK)==0?1:-1];
#define RT185_LEND_MAX 8
static PROCESS *rt185_lent[RT185_LEND_MAX];
int rt185_nlent;
volatile unsigned long rt185[8]={0x4c313835};   /* [1] drops made small [2] none available [3] most small at once [4] small steps [5] slabs lent [6] slabs taken back [7] most slabs lent */
int rt185_is_light(PROCESS *p)
{
  int i;
  for(i=0;i<rt185_nlent;i++)if((unsigned char*)p>=(unsigned char*)rt185_lent[i] && (unsigned char*)p<(unsigned char*)(rt185_lent[i]+PROCESS161_BLOCK))return 1;
  return 0;
}
static int rt185_slab_lent(PROCESS *b){int i;for(i=0;i<rt185_nlent;i++)if(rt185_lent[i]==b)return 1;return 0;}
static unsigned long rt185_mask;   /* bit k: slab k (rt185_slab order) is lent; the guards' test */
static PROCESS *rt185_slab(unsigned int k);
static void rt185_remask(void)
{
  unsigned int k;PROCESS *b;rt185_mask=0;
  if(rt185_nlent)for(k=0;k<32 && (b=rt185_slab(k))!=0;k++)if(rt185_slab_lent(b))rt185_mask|=1ul<<k;
}
static int rt185_slab_free(PROCESS *b)
{
  unsigned int i;PROCESS *p;
  for(i=0;i<PROCESS161_BLOCK;i++){for(p=free_head;p;p=p->plink)if(p==&b[i])break;if(!p)return 0;}
  return 1;
}
static PROCESS *rt185_slab(unsigned int k)   /* slab k: the hot records in fours, then the grown blocks */
{
  if(k<PROCESS161_HOT/PROCESS161_BLOCK)return process_ram+k*PROCESS161_BLOCK;
  k-=PROCESS161_HOT/PROCESS161_BLOCK;
  return k<(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK?process161_blocks[k]:0;
}
static void rt185_lend(PROCESS *b)
{
  PROCESS **pp;
  for(pp=&free_head;*pp;)if(*pp>=b && *pp<b+PROCESS161_BLOCK)*pp=(*pp)->plink;else pp=&(*pp)->plink;
  rt185_lent[rt185_nlent++]=b;rt185[5]++;if((unsigned long)rt185_nlent>rt185[7])rt185[7]=rt185_nlent;
  rt185_remask();
}
/* empty lent slabs go back to the pool's free list, as whole processes */
void rt185_reclaim(void)
{
  int i,used;PROCESS *p,*b;
  for(i=0;i<rt185_nlent;){
    b=rt185_lent[i];used=0;
    for(p=active_head;p;p=p->plink)if((unsigned char*)p>=(unsigned char*)b && (unsigned char*)p<(unsigned char*)(b+PROCESS161_BLOCK)){used=1;break;}
    if(used){i++;continue;}
    rt255_link(b);
    rt185_lent[i]=rt185_lent[--rt185_nlent];rt185[6]++;
  }
  rt185_remask();
}
PROCESS *rt185_light_alloc(void)
{
  unsigned long used[RT185_LEND_MAX];int i,k,c=0;PROCESS *p,*b;
  for(i=0;i<rt185_nlent;i++)used[i]=0;
  for(p=active_head;p;p=p->plink)for(i=0;i<rt185_nlent;i++)
    if((unsigned char*)p>=(unsigned char*)rt185_lent[i] && (unsigned char*)p<(unsigned char*)(rt185_lent[i]+PROCESS161_BLOCK)){used[i]|=1ul<<(((unsigned char*)p-(unsigned char*)rt185_lent[i])/RT185_STRIDE);c++;break;}
  if((unsigned long)c+1>rt185[3])rt185[3]=c+1;
  for(i=0;i<rt185_nlent;i++)for(k=0;k<RT185_SLAB_SLOTS;k++)
    if(!(used[i]&(1ul<<k)))return (PROCESS *)((unsigned char*)rt185_lent[i]+k*RT185_STRIDE);
  if(rt185_nlent<RT185_LEND_MAX){
    for(k=0;(b=rt185_slab(k))!=0;k++)
      if(!rt185_slab_lent(b) && rt185_slab_free(b)){rt185_lend(b);return b;}
    /* no free slab: grow the pool by one and lend it (15 drops, where the
       drops as processes would each take a record) */
    if(rt255_grow() && (b=rt255_new(0))!=0){
      rt185_lent[rt185_nlent++]=b;rt185[5]++;if((unsigned long)rt185_nlent>rt185[7])rt185[7]=rt185_nlent;
      rt185_remask();
      return b;
    }
  }
  rt185[2]++;
  return NULL;   /* the drop goes on as a process */
}
#endif
/* a drop or a ring (CREATE_FX): two records stay free for the rest of the game (a button press takes one) */
static int rt255_spare(void){return free_head && free_head->plink && free_head->plink->plink;}
PROCESS *process_fx(WORD id,void (*func)(void))
{
#ifdef RT185_LIGHT
  if(!rt255_spare())rt185_reclaim();
#endif
  if(rt255_spare() || rt255_grow())return process_create(id,func);
  rt255[1]++;return 0;
}
static void process161_extend(void)
{
#ifdef RT185_LIGHT
  rt185_reclaim();if(free_head)return;
#endif
  if(process161_count!=NUM_PROCESS)rt255_link(rt255_new(1));
}
/* v185: a free record for the main loop's switch processes when the pool can
   still grow (the original waited a tick only when all 94 were in use) */
volatile unsigned long rt185w[4]={0x57313835};   /* [1] switch checks with no free record [2] grown there [3] still waiting */
int process185_ensure_free(void)
{
  if(free_head)return 1;
#ifdef RT185_LIGHT
  rt185_reclaim();if(free_head)return 1;
#endif
  rt185w[1]++;
#ifndef RT185_SWITCH_WAIT
  {PROCESS *b;if(rt255_grow() && (b=rt255_new(0))!=0){rt255_link(b);rt185w[2]++;}}   /* v255: with memory to spare; else it waits a tick, as in the original */
#endif
  if(!free_head)rt185w[3]++;
  return free_head!=0;
}
#ifdef RT182_KNOCK
/* v182: give back trailing slabs whose four records are all free (before the
   knock-through slot grows back for a new match: the slabs made during the
   Street rounds sit in the slot's lent tail). */
/* v184: take the knock slot reserve's slabs out of the pool before the slot
   is read over; 0 if a process still runs in one */
int process184_tail_release(void)
{
  extern int rt184_in_tail(const void *);extern void rt184_tail_free(const void *,unsigned long);
  unsigned int k=0,i,nb;PROCESS *b,*p,**pp;
#ifdef RT185_LIGHT
  rt185_reclaim();
#endif
  for(;;){
    nb=(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK;
    for(;k<nb;k++)if(rt184_in_tail(process161_blocks[k]))break;
    if(k==nb)return 1;
    b=process161_blocks[k];
    for(i=0;i<PROCESS161_BLOCK;i++){for(p=free_head;p;p=p->plink)if(p==&b[i])break;if(!p)return 0;}
    for(pp=&free_head;*pp;)if(*pp>=b && *pp<b+PROCESS161_BLOCK)*pp=(*pp)->plink;else pp=&(*pp)->plink;
    for(i=k;i+1<nb;i++)process161_blocks[i]=process161_blocks[i+1];
    process161_blocks[nb-1]=0;process161_count-=PROCESS161_BLOCK;rt161[2]=process161_count;
    rt184_tail_free(b,PROCESS161_BLOCK*sizeof(PROCESS));
#ifdef RT185_LIGHT
    rt185_remask();   /* the blocks after k moved down */
#endif
  }
}
#endif
/* v182, v198, v201: give back trailing slabs whose four records are all free. v255: in every program, at the start of a round
   and at "Finish him" (the pool never shrank before) */
void process161_trim(void)
{
  extern void rt_free(void *,long);
#ifdef RT185_LIGHT
  rt185_reclaim();
#endif
  while(process161_count>PROCESS161_HOT){
    unsigned int k=(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK-1,i;PROCESS *b=process161_blocks[k],*p,**pp;
#ifdef RT182_KNOCK
    {extern int rt184_in_tail(const void *);if(rt184_in_tail(b))return;}
#endif
    for(i=0;i<PROCESS161_BLOCK;i++){for(p=free_head;p;p=p->plink)if(p==&b[i])break;if(!p)return;}
    for(pp=&free_head;*pp;)if(*pp>=b && *pp<b+PROCESS161_BLOCK)*pp=(*pp)->plink;else pp=&(*pp)->plink;
    if((unsigned long)b-rt255_lim[1]<32768ul)rt255[2]--;else rt_free(b,PROCESS161_BLOCK*sizeof(PROCESS));process161_blocks[k]=0;process161_count-=PROCESS161_BLOCK;rt161[20]++;
    rt161[2]=process161_count;
  }
}
static void process161_initialize(void)
{
  unsigned int i,n;PROCESS *p;
  free_head=0;
#ifdef RT185_LIGHT
  rt185_nlent=0;rt185_mask=0;
#endif
  for(i=(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK+1;i;){
    --i;
    p=i?process161_blocks[i-1]:process_ram;n=i?PROCESS161_BLOCK:PROCESS161_HOT;
    p+=n;
    while(n--){--p;p->plink=free_head;p->endmark=0xffffffff;free_head=p;}
  }
  rt161[15]=sizeof(PROCESS);
  {extern int rt255_page(void);unsigned long e=(rt255_lim[1]+15)&~15ul,g=(rt255_lim[1]+32767)&~32767ul;
   if(rt255_page()==32768 && !(rt255_lim[0]&0x7f00) && e<g)rt255_n=(unsigned int)((g-e)/RT255_BYTES);}   /* as every program so far was loaded */
}
static void process161_guards(void)
{
  unsigned int i;PROCESS *p,*end;
  p=process_ram;end=p+PROCESS161_HOT;
#ifdef RT185_LIGHT
  {unsigned long bit=1;   /* slab by slab: a lent slab holds drops, not markers */
   for(;p<end;bit<<=1){
     if(rt185_mask & bit){p+=PROCESS161_BLOCK;continue;}
     {PROCESS *e=p+PROCESS161_BLOCK;for(;p<e;p++)if(p->endmark!=0xffffffff){rt161[8]++;rt_fatal("gameplay process stack overflow");}}
   }}
#else
  while(p<end){
    if(p->endmark!=0xffffffff){rt161[8]++;rt_fatal("gameplay process stack overflow");}p++;
  }
#endif
  for(i=0;i<(process161_count-PROCESS161_HOT)/PROCESS161_BLOCK;i++){
    p=process161_blocks[i];end=p+PROCESS161_BLOCK;
#ifdef RT185_LIGHT
    if(rt185_mask & (1ul<<(i+PROCESS161_HOT/PROCESS161_BLOCK)))continue;
#endif
    while(p<end){
      if(p->endmark!=0xffffffff){rt161[8]++;rt_fatal("gameplay process stack overflow");}p++;
    }
  }
}
#if defined(RT156_CHECK) || defined(RT161_CHECK)
static CONTEXT process161_check_main;
extern int InMainProc;
static void process161_dispatch_child(void)
{
  volatile unsigned long words[32];unsigned long tag=current_proc->a0;int i;
  for(i=0;i<32;i++)words[i]=tag^(i*0x1610161u);
  rt161[16]++;process_sleep(2);
  for(i=0;i<32;i++)if(words[i]!=(tag^(i*0x1610161u)))rt_fatal("dispatched process stack changed");
  if(current_proc->ptime || current_proc->a0!=tag)rt_fatal("dispatched process timer/register changed");
  rt161[17]++;process_suicide();rt_fatal("suicide returned");
}
static void process161_dispatch_test(void)
{
  PROCESS *backup,*p,*cp=current_proc,*head=active_head,*free=free_head;
  CONTEXT main=main_context;unsigned long saved_time=timecnt;WORD pause=f_pause,irq=irq_timer;
  int inmain=InMainProc;unsigned int i;
  backup=(PROCESS*)rt156_alloc(NUM_PROCESS*sizeof(PROCESS));
  for(i=0;i<NUM_PROCESS;i++)memcpy(&backup[i],process161_slot(i),sizeof(PROCESS));
  process_initialize();
  for(i=0;i<NUM_PROCESS;i++){
    p=process_create((i&1)?(PID_PAUSE|i):(0x7e00|i),process161_dispatch_child);
    if(!p || p!=process161_slot(i))rt_fatal("process creation order/capacity changed");
    p->a0=0x161a0000u+i;
  }
  if(free_head)rt_fatal("process capacity exceeds original limit");
  f_pause=PAUSE_OFF;process_dispatch();
  if(rt161[16]!=24 || rt161[17])rt_fatal("pause dispatch changed");
  for(i=0;i<NUM_PROCESS;i++)if(process161_slot(i)->ptime!=((i&1)?2:1))rt_fatal("pause changed sleeping timer");
  rt161[18]=rt161[16];f_pause=0;process_dispatch();
  if(rt161[16]!=48 || rt161[17])rt_fatal("unpause dispatch changed");
  process_dispatch();if(rt161[17]!=24)rt_fatal("sleep interval changed");
  process_dispatch();if(rt161[17]!=48 || active_head)rt_fatal("suicide traversal changed");
  for(i=0,p=free_head;p;p=p->plink)if(++i>48)rt_fatal("process free list cycle after suicide");
  if(i!=48)rt_fatal("processes lost after suicide");
  process161_guards();
  for(i=0;i<NUM_PROCESS;i++)memcpy(process161_slot(i),&backup[i],sizeof(PROCESS));
  {extern void rt_free(void *,long);rt_free(backup,NUM_PROCESS*sizeof(PROCESS));}
  current_proc=cp;active_head=head;free_head=free;main_context=main;
  f_pause=pause;irq_timer=irq;timecnt=saved_time;InMainProc=inmain;rt161[19]=1;
}
static void process161_check_child(void)
{
  volatile unsigned long words[32];unsigned long tag=current_proc->a0;int i;
  for(i=0;i<32;i++)words[i]=tag^(i*0x1610161u);
  rt161[12]++;
  context_switch(&process161_check_main,&current_proc->p_context);
  for(i=0;i<32;i++)if(words[i]!=(tag^(i*0x1610161u))){rt161[8]++;rt_fatal("gameplay context stack changed");}
  rt161[12]++;
  context_switch(&process161_check_main,&current_proc->p_context);
  rt_fatal("gameplay context unexpectedly resumed");
}
void process161_selftest(void)
{
  PROCESS *saved,*p,*cp=current_proc,*head=active_head,*node;unsigned int i,j,live=0,free=0;
  unsigned long bits,clock161;int k;
  if(rt161[10])return;
  while(process161_count<NUM_PROCESS)process161_extend();
  saved=(PROCESS*)rt156_alloc(sizeof(PROCESS));
  for(i=0;i<NUM_PROCESS;i++){
    p=process161_slot(i);
    for(j=0;j<i;j++)if(p==process161_slot(j))rt_fatal("gameplay process slots alias");
    memcpy(saved,p,sizeof(PROCESS));current_proc=p;InitProcessStack(p);
    p->p_context.c_wakeup=(ADDRESS)process161_check_child;p->a0=0x16100000u+i;
    context_switch(&p->p_context,&process161_check_main);
    context_switch(&p->p_context,&process161_check_main);
    if(p->endmark!=0xffffffff)rt_fatal("gameplay stack guard changed");
    if(memcmp(&p->pdata,&saved->pdata,sizeof(PDATA)))rt_fatal("gameplay stack touched process data");
    memcpy(p,saved,sizeof(PROCESS));if(memcmp(p,saved,sizeof(PROCESS)))rt_fatal("gameplay process state not restored");
  }
  current_proc=cp;
  if(active_head!=head)rt_fatal("gameplay active list changed");
  for(node=active_head;node;node=node->plink)if(++live>NUM_PROCESS)rt_fatal("gameplay active list cycle");
  for(node=free_head;node;node=node->plink)if(++free>NUM_PROCESS)rt_fatal("gameplay free list cycle");
  if(live+free!=NUM_PROCESS || rt161[12]!=NUM_PROCESS*2)rt_fatal("gameplay process capacity changed");
  process161_guards();rt161[11]=NUM_PROCESS;
  memcpy(saved,process_ram,sizeof(PROCESS));
  for(bits=0;bits<65536;bits++)for(k=0;k<4;k++){
    unsigned long id=k==0?0:k==1?0x1234:k==2?0xff00:0xffff;
    int zero;
    saved->procid=id;saved->ptime=bits;
    zero=PROCESS161_TICK(saved,clock161);
    if(saved->procid!=id || saved->ptime!=(unsigned short)(bits-1) || zero!=(bits==1))rt_fatal("native gameplay timer changed");
    rt161[14]++;
  }
  {extern void rt_free(void *,long);rt_free(saved,sizeof(PROCESS));}
  process161_dispatch_test();
  rt161[10]=1;
}
#endif
#endif
