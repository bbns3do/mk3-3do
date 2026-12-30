/* One immutable HUD chain per live ordering-table bank. Its links have the
   same reverse submission order as the ordinary AddPrim path. */
#ifdef RT147_FULLHUD
volatile u32 rt147[32]={0x48313437,6};
#else
volatile u32 rt147[32]={0x48313437,7};
#endif
typedef struct {u8 state[8];int bytes,key,valid;} Hud147Row;
typedef struct {
  u_long tag;
  u8 r0,g0,b0,code;
  CCB *head,*tail;
  int count;
  u32 queued;
} Hud147Prim;
typedef struct {
  Hud147Prim prim;
  u8 state[256];
  int bytes,keys[8],nkeys,tp,clut,logical,valid,safe;
  u32 version,used;
  Hud147Row row[22];
} Hud147Cache;
static Hud147Cache hud147_cache[2];
#ifdef RT166_HUD
/* magic, bar-only changes, committed, bars that could not move, bars moved, aborts */
volatile u32 rt166_hud[8]={0x48313636};
static int hud166_bank=-1;
static Clut *hud166_pal;
#endif
static int hud147_active=-1;
static u_long *hud147_ot;
static int hud147_clut;
static Clut *hud147_palette;
static int rt147_owned_cel(CCB *);

static int rt147_capture_cel(u_long *ot,CCB *c)
{
  Hud147Cache *h;
  if(hud147_active<0 || ot!=hud147_ot)return 0;
  h=&hud147_cache[hud147_active];
  if(h->prim.count>=44){S255(rt147[19]++);rt_fatal("HUD chain overflow");return 1;}
  if(!rt147_owned_cel(c)){h->safe=0;S255(rt147[14]++);}
  c->ccb_Flags&=~CCB_LAST;
  c->ccb_NextPtr=h->prim.head;
  if(!h->prim.head)h->prim.tail=c;
  h->prim.head=c;h->prim.count++;
  return 1;
}

static int rt147_is_prim(const void *p)
{
  return p==&hud147_cache[0].prim || p==&hud147_cache[1].prim;
}

static void rt147_draw(const void *p)
{
  Hud147Prim *g=(Hud147Prim*)p;
  if(!g->count)return;
  /* A repeated list must finish before reusing any of its live links. */
  if(g->queued==frame_no+1){cel_flush();S255(rt147[12]++);}
  g->tail->ccb_Flags&=~CCB_LAST;g->tail->ccb_NextPtr=0;
  if(blast)blast->ccb_NextPtr=g->head;else bfirst=g->head;
  blast=g->tail;g->queued=frame_no+1;
  S255(rt147[7]++);S255(rt147[8]+=g->count);
#ifdef RT_FPS
  m_cels+=g->count;
#endif
}

unsigned long rt147_clock(void)
{
#ifdef RT147_TIMING
  /* v206: was the CLIO counter, which a real 3DO forbids */
  return GrafBase->gf_VBLNumber * 263;
#else
  return 0;
#endif
}

void rt147_record(unsigned long start)
{
#ifdef RT147_TIMING
  u32 elapsed=rt147_clock()-start;
  S255(rt147[16]+=elapsed);if(elapsed>rt147[17])rt147[17]=elapsed;
  S255(rt147[18]++);
#else
  (void)start;
#endif
}
