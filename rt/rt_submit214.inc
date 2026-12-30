/* v214: one queue per ordering table (replaces v163's single queue).
   The game keeps two ordering tables (a pair for the double buffer) and clears
   one each frame. v163 kept every table's entries in one queue, so each clear
   copied and re-marked the other table's entries; a full queue squeezed them
   all. Here each table owns a pool of entries (q[] is split in four):
   a clear zeroes and relinks only its own pool, the tag marks of the other
   pools stay valid (each pool has its own generation), and the pool knows the
   slot range it used, so drawing and floor detection need no queue pass.
   Same entry layout and links as v163: a slot holds global entry index + 1,
   newest first; native CELs in one slot are one linked run (p | 1, tail).
   Pool 3 takes entries whose slot is in no registered table (never seen in
   play); every clear also drops pool 3's entries inside the cleared range.
   rt163[18]: the most entries a pool held; [19] entries in no table. */
volatile u32 rt163[24]={0x53313633};
#define Q214_POOLS 4
#define Q214_ORPHAN 3
/* pools 0 and 1 hold the two tables the game uses; 2 a third table (never seen), 3 the orphans */
/* v215: 32 a table (was 48; the most a table held in any arena, finishers included, is 15) */
static const u8 q214_base[Q214_POOLS]={0,32,64,80},q214_cap[Q214_POOLS]={32,32,16,16};
#define Q214_POOL_OF(gi) ((gi)<64?((gi)>=32):((gi)<80?2:3))
static int q214_n[Q214_POOLS];static u8 q214_gen[Q214_POOLS]={1,1,1,1};
static u_long *q214_lo[Q214_POOLS],*q214_hi[Q214_POOLS];   /* slot range of the pool's entries (lo > hi: none) */
static u_long *q214_clo=(u_long*)0xffffffffu,*q214_chi;static int q214_cpool;   /* the last table looked up */
#define QMARK214(gi) ((u32)q214_gen[Q214_POOL_OF(gi)]<<16|(u32)(gi))
static int q214_find(u_long *ot)
{
  int i;
  for(i=0;i<notabs;i++)if(ot>=otabs[i].base && ot<otabs[i].base+otabs[i].n){
    q214_clo=otabs[i].base;q214_chi=otabs[i].base+otabs[i].n;return q214_cpool=otabs[i].pool;}
  rt163[19]++;return Q214_ORPHAN;
}
#define q214_pool(ot) (((ot)>=q214_clo && (ot)<q214_chi)?q214_cpool:q214_find(ot))
/* a table seen for the first time shares the pool of a table it overlaps (the game clears
   ot+1 for 249 slots every frame and the whole 250 once) */
static void q214_register(OTab *t)
{
  int i,used=0;
  for(i=0;i<notabs;i++)if(&otabs[i]!=t){
    if(t->base<otabs[i].base+otabs[i].n && otabs[i].base<t->base+t->n){t->pool=otabs[i].pool;return;}
    used|=1<<otabs[i].pool;
  }
  for(i=0;i<Q214_ORPHAN && (used>>i&1);i++);
  if(i==Q214_ORPHAN)rt_fatal("v214 ordering tables");
  t->pool=i;
}
/* drop the pool's entries in [lo, lo+bytes) (all retired ones too) and relink the rest in order */
static void q214_squeeze(int k,u32 lo,u32 bytes)
{
  int i,j,n=q214_n[k],b=q214_base[k];QEnt *e;
  for(i=0,e=q+b;i<n;i++,e++)*e->ot=0;
  if(++q214_gen[k]==0)q214_gen[k]=1;
  q214_lo[k]=(u_long*)0xffffffffu;q214_hi[k]=0;
  for(i=j=0,e=q+b;i<n;i++,e++)if(e->p && (u32)e->ot-lo>=bytes){
    QEnt *d=q+b+j;u32 count=e->link&0xffff0000u;
    if(d!=e)*d=*e;
    d->link=count|*d->ot;*d->ot=(u32)(b+j)+1;
    if(d->ot<q214_lo[k])q214_lo[k]=d->ot;if(d->ot>q214_hi[k])q214_hi[k]=d->ot;
    if(!d->tail){u32 *tag=(u32*)d->p;if((*tag&0xfffff000u)!=DRMODE_MAGIC)*tag=(*tag&0xff000000u)|QMARK214(b+j);}
    j++;
  }
  q214_n[k]=j;
}
static void submit163_clear(u_long *ot,int n)
{
  u32 lo=(u32)ot,bytes=(u32)n*sizeof(*ot);
  if(q214_n[Q214_ORPHAN])q214_squeeze(Q214_ORPHAN,lo,bytes);
  q214_squeeze(q214_pool(ot),lo,bytes);
  /* every slot an entry used was zeroed above; only a table's first clear zeroes the whole range */
  {static u_long *seen[8];int k;
   for(k=0;k<8 && seen[k] && seen[k]!=ot;k++);
   if(k==8 || !seen[k]){memset(ot,0,bytes);if(k<8)seen[k]=ot;}}
  nn=0;rt163[5]++;
}
#ifdef RT216_QASM
/* v216: the common cases are in rt/rt_asm216.s; it falls back to these C versions */
void *const rt216_qtab[13]={q,&nn,q214_n,(void*)q214_base,(void*)q214_cap,q214_gen,q214_lo,q214_hi,&q214_clo,&q214_chi,&q214_cpool,(void*)rt43_stats,(void*)rt163};
typedef char rt216_qchk[(sizeof(QEnt)==16 && offsetof(QEnt,p)==4 && offsetof(QEnt,tail)==8 && offsetof(QEnt,link)==12 &&
  offsetof(CCB,ccb_NextPtr)==4 && CCB_LAST==0x40000000 && NQ==96 && DRMODE_MAGIC==0x3D0DE000u && sizeof(q214_n[0])==4 &&
  Q214_POOLS==4)?1:-1];
extern void submit216_prim(u_long *,void *,u32),submit216_cel(u_long *,CCB *);
void submit216_prim_slow(u_long *ot,void *p,u32 tag);
void submit216_cel_slow(u_long *ot,CCB *c);
#define submit163_prim submit216_prim
#define submit163_cel submit216_cel
void submit216_prim_slow(u_long *ot,void *p,u32 tag)
#else
static void submit163_prim(u_long *ot,void *p,u32 tag)
#endif
{
  int gi=(int)(tag&0xffff),k;QEnt *e;
  rt43_stats[1]++;
  if(gi<NQ){k=Q214_POOL_OF(gi);if(((tag>>16)&0xff)==q214_gen[k] && gi-q214_base[k]<q214_n[k] && q[gi].p==p)q[gi].p=0;}   /* re-added: retire the old entry */
  k=q214_pool(ot);
  if(q214_n[k]==q214_cap[k]){rt43_stats[9]++;q214_squeeze(k,0,0);if(q214_n[k]==q214_cap[k]){rt43_stats[10]++;rt163[6]++;return;}}
  gi=q214_base[k]+q214_n[k]++;e=q+gi;
  if((u32)q214_n[k]>rt163[18])rt163[18]=q214_n[k];
  e->ot=ot;e->p=p;e->tail=0;e->link=*ot;*ot=(u32)gi+1;
  if(ot<q214_lo[k])q214_lo[k]=ot;if(ot>q214_hi[k])q214_hi[k]=ot;
  if((*(u32*)p&0xfffff000u)!=DRMODE_MAGIC)*(u32*)p=(*(u32*)p&0xff000000u)|QMARK214(gi);
  rt163[2]++;
}
#ifdef RT216_QASM
void submit216_cel_slow(u_long *ot,CCB *c)
#else
static void submit163_cel(u_long *ot,CCB *c)
#endif
{
  int at=(int)*ot-1,k,gi;QEnt *e;
  c->ccb_Flags&=~CCB_LAST;
  if(at>=0 && at<NQ && (e=q+at)->p && e->tail){
    c->ccb_NextPtr=(CCB*)((u32)e->p&~1u);
    e->p=(void*)((u32)c|1u);e->link+=1u<<16;rt163[3]++;
  }else{
    k=q214_pool(ot);
    if(q214_n[k]==q214_cap[k]){rt43_stats[9]++;q214_squeeze(k,0,0);if(q214_n[k]==q214_cap[k]){rt43_stats[10]++;rt163[6]++;return;}}
    gi=q214_base[k]+q214_n[k]++;e=q+gi;
    if((u32)q214_n[k]>rt163[18])rt163[18]=q214_n[k];
    c->ccb_NextPtr=0;e->ot=ot;e->p=(void*)((u32)c|1u);e->tail=c;e->link=(1u<<16)|*ot;*ot=(u32)gi+1;
    if(ot<q214_lo[k])q214_lo[k]=ot;if(ot>q214_hi[k])q214_hi[k]=ot;
    rt163[4]++;
  }
  nn++;rt163[1]++;
}
#if defined(RT67_CACHE) || defined(RT_BGCOPY) || defined(RT43_QUEUE_CHECK)
/* Flatten only for diagnostic or SPORT-cache references (as v163). */
static int submit163_order(u_long *ot,u_long *lim,void **order)
{
  u_long *slot;int count=0,at;
  for(slot=ot;slot<lim;slot++)for(at=(int)*slot-1;at>=0;at=(int)(q[at].link&65535u)-1)if(q[at].p) {
    if(q[at].tail){int left=(int)(q[at].link>>16);CCB *c=(CCB*)((u32)q[at].p&~1u);
      while(left--){order[count++]=(void*)((u32)c|1u);c=c->ccb_NextPtr;}}
    else order[count++]=q[at].p;
  }
  return count;
}
#endif
/* entries still queued in every pool (statistics, RT156 pool checks) */
#define Q214_EACH(i) for(q214_k=0;q214_k<Q214_POOLS;q214_k++)for(i=q214_base[q214_k];i<q214_base[q214_k]+q214_n[q214_k];i++)
static int q214_k;
