/* Cache prepared native chains, not rendered pixels. Draw-time ownership means
   a repeated same-frame use must complete before any node is relinked. */
#ifdef RT188_NOCHAIN
volatile u32 rt150[32]={0x42313530,0};   /* test: draw every plane from scratch */
#else
volatile u32 rt150[32]={0x42313530,1};
#endif
typedef struct {
  CCB *head,*tail;
  const u8 *bank;
  int x,y,count,valid,n4,n6,fast,slow,far_mode;
  int far_fixed,far_fixed_all,x7;   /* v188 split far mode: leading CELs of layer 7 and the layer-7 x they were placed for */
#ifdef RT163_NATIVE_SUBMIT
  int minx,maxx,miny,maxy;
#endif
  u32 epoch,queued,dep_mask;
  int dep_count;
#ifdef RT165_CULL
  int cull165;
#endif
#ifdef RT166_PALETTES
  u32 seen_clut,seen_rev;
#endif
  u8 dep_indices[GRAVE127_PALS];
  Clut *dep[GRAVE127_PALS];
  u32 versions[GRAVE127_PALS];
  u_short ids[GRAVE127_PALS];
} Bg150Chain;
#if defined(RT176_BELL) || defined(RT182_SUBWAY) || defined(RT182_KNOCK)   /* v182: the Subway draws plane 7 */
#define STAGE176_PLANES 7	/* v176: the Bell Tower draws seven planes */
#else
#define STAGE176_PLANES 6
#endif
static Bg150Chain bg150_chains[STAGE176_PLANES],*bg150_active;
#ifndef GRAVE139_CELLS
#define GRAVE139_CELLS 3
#endif
static CCB bg150_far_cels[GRAVE139_CELLS];
static u32 bg150_epoch=1;
static void bg150_invalidate(void)
{
  int i;
  if(bfirst)cel_flush();
  bg150_epoch++;for(i=0;i<STAGE176_PLANES;i++)bg150_chains[i].valid=0;
  rt150[7]++;
}
static void bg150_watch(int index,Clut *cl)
{
  Bg150Chain *g=bg150_active;
  u32 bit=1u<<index;
  if(!g || (g->dep_mask&bit))return;
  if(!cl || !cl->used){rt150[10]++;rt_fatal("background chain palette dependency");return;}
  if(g->dep_count>=GRAVE127_PALS){rt150[10]++;rt_fatal("background dependency capacity");return;}
  g->dep_indices[g->dep_count++]=(u8)index;
  g->dep_mask|=bit;g->dep[index]=cl;g->versions[index]=cl->ver;g->ids[index]=grave127_palette[index].id;
}
#ifdef RT163_NATIVE_SUBMIT
/* A conservative camera rectangle preserves exactly the current visible set.
   An invisible cell constrains one axis that already excludes it. Crossing a
   boundary rebuilds the chain and discovers its new palette dependencies. */
/* v188: a cell that does not scroll limits only the vertical range */
static void bg188_bounds_y(int cx,int cy,int w,int h)
{
  Bg150Chain *g=bg150_active;int lo,hi;
  if(!g || cx>=320 || cx+w<=0)return;
  if(cy>=240){hi=g->y+cy-240;if(hi<g->maxy)g->maxy=hi;}
  else if(cy+h<=0){lo=g->y+cy+h;if(lo>g->miny)g->miny=lo;}
  else {lo=g->y+cy-239;hi=g->y+cy+h-1;if(lo>g->miny)g->miny=lo;if(hi<g->maxy)g->maxy=hi;}
}
static void bg163_bounds(int cx,int cy,int w,int h)
{
  Bg150Chain *g=bg150_active;int lo,hi;
  if(!g)return;
  if(cx>=320){hi=g->x+cx-320;if(hi<g->maxx)g->maxx=hi;}
  else if(cx+w<=0){lo=g->x+cx+w;if(lo>g->minx)g->minx=lo;}
  else if(cy>=240){hi=g->y+cy-240;if(hi<g->maxy)g->maxy=hi;}
  else if(cy+h<=0){lo=g->y+cy+h;if(lo>g->miny)g->miny=lo;}
  else {
    lo=g->x+cx-319;hi=g->x+cx+w-1;
    if(lo>g->minx)g->minx=lo;if(hi<g->maxx)g->maxx=hi;
    lo=g->y+cy-239;hi=g->y+cy+h-1;
    if(lo>g->miny)g->miny=lo;if(hi<g->maxy)g->maxy=hi;
  }
}
static void bg163_translate(Bg150Chain *g,int x,int y,int fixed)
{
  CCB *c=g->head;int left=g->count;int dx=(g->x-x)*65536,dy=(g->y-y)*65536;
  if(fixed==2){   /* v188 split: layer 7 keeps its x (it does not scroll), layer 6 moves */
    int k=g->far_fixed,dx7=(g->x7-rt188_x7)*65536;left-=k;
    while(k--){c->ccb_XPos+=dx7;c->ccb_YPos+=dy;c=c->ccb_NextPtr;}
    g->x7=rt188_x7;fixed=0;
  }
  if(!fixed)while(left--){c->ccb_XPos+=dx;c->ccb_YPos+=dy;c=c->ccb_NextPtr;}
  g->x=x;g->y=y;rt163[10]++;rt163[11]+=g->count;
}
#endif
static void bg150_emit(CCB *c)
{
  Bg150Chain *g=bg150_active;
  if(g){
    c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
    if(g->tail)g->tail->ccb_NextPtr=c;else g->head=c;
    g->tail=c;g->count++;
    if((c->ccb_PRE0&7)==PRE0_BPP_4)g->n4++;else g->n6++;
    return;
  }
  if(blast)blast->ccb_NextPtr=c;else bfirst=c;blast=c;
}
static CCB *bg150_far_new(int index,u32 flags,void *src,void *plut,u32 pre0,u32 pre1,u32 pixc)
{
  CCB *c;
  if(!bg150_active)return cel_new(flags,src,plut,pre0,pre1,pixc);
  if(index<0 || index>=GRAVE139_CELLS){rt150[10]++;rt_fatal("background far chain capacity");return 0;}
  c=&bg150_far_cels[index];
  if(c->ccb_SourcePtr!=(CelData*)src || c->ccb_PRE0!=pre0 || c->ccb_PRE1!=pre1){
    memset(c,0,sizeof(*c));c->ccb_SourcePtr=(CelData*)src;
    c->ccb_PRE0=pre0;c->ccb_PRE1=pre1;rt150[17]++;
  }
  c->ccb_Flags=flags;c->ccb_PLUTPtr=plut;c->ccb_PIXC=pixc;c->ccb_NextPtr=0;
#ifdef RT_FPS
  m_cels++;
#endif
  return c;
}
