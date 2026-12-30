/* v213: hidden-row crops for scenery cells (tools/make_k213.py).
   A cell drawn behind nearer planes is drawn from its first row that some
   nearer plane does not cover to its last, and split in two around a covered
   band in between. The CEL engine reads every source row it is given, so the
   rows nobody sees cost as much as the ones they do.

   The bank's K213 section (its offset in the R135 header's last word) holds, per (cell, nearer plane), the cell's covered
   rows (a run from its top, a run to its bottom, the largest run in between)
   as segments over dx, the nearer plane's screen x minus the cell's plane's.
   A pixel counts as covered only where the nearer plane draws an opaque pixel
   at every offset of the segment; the planes share worldy, so their relative y
   is fixed. Each frame, a plane whose relative offsets or worldy changed (or
   whose chain was rebuilt) looks its cells up again: a cursor per pair walks
   the segments, the runs of the cell's pairs are merged, and the cell's CCB
   gets its first row, row count and y; a covered band of K213_MINBAND rows or
   more gets a second CCB, linked into the plane's chain after the cell (and
   after its v165 patch CEL, which must follow it).
   The cover holds only while the nearer planes are drawn this frame at the same
   worldy and no CLUT entry their cells use is 0 (that would be transparent):
   otherwise the pair counts as covering nothing. */
#define K213_MINBAND 6
/* magic, prepares, plane passes, passes with nothing moved, cells looked up, cells
   changed, cells skipped whole, splits linked now, split links, palette refusals,
   nearer planes not current, offsets outside a table, rows cut (last pass), segment steps */
volatile u32 rt213[16]={0x4b323133};
struct K213Cell_;
/* cursor of a (cell, nearer plane) pair: its current segment [lo, hi) of dx and that segment's runs
   (top | bot << 8 | b0 << 16 | b1 << 24); rec is the pair's record, range its table's dx0 << 16 | dxend */
typedef struct {const u8 *seg,*rec;int lo,hi;u32 st,range;struct K213Cell_ *cell;} K213Pair;
typedef struct K213Cell_ {const u8 *base;const u16 *rows8;CCB *ccb,*split,*after;int pair0,cy,y0;u32 st;
  u8 cell,np,h,dirty,queued,on,linked,pad;} K213Cell;
/* a (plane, nearer plane) group: its sorted change events (u16: (dx - base) << pb | place in its pair list) */
typedef struct {const u8 *ev,*pairs;int n,q,idx,dx,base,pb;u32 mask;} K213Group;
#define K213_GROUPS 6
typedef struct {
  const u8 *sec;int ncell,npair,npal,first[8],count[8],links[8],force[8],lasty[8],lastok[8],ng[8],xorg[8],far[3];
  u32 stamp,synced[8];int o[8],ok;   /* this frame's plane screen x (K213_NODX: not drawn at the frame's worldy) */
  K213Group grp[8][K213_GROUPS];
  K213Cell *c,**dl;K213Pair *p;int *of;const u32 *pal;void *mem;s32 memsize;
  Clut *slot[GRAVE127_PALS];u32 ver[GRAVE127_PALS],seen_ver,seen_rev;int seen,seen_ok;u8 good[GRAVE127_PALS];
} K213State;
/* the state lives in the bank's reserve too: the Soul's fight program has little room left */
static const u8 *k213_bank;static K213State *k213p;
#define k213 (*k213p)
#define K213_NODX 0x7fffffff
#ifdef GRAVE139_OFFSET
#define K213_CELLH(n) (((n)&0x8000)?((const Grave139Cell*)(t8_blob+((const u32*)(t8_blob+GRAVE139_OFFSET))[7]))[(n)&0x7fff].h:cells[n].h)
#else
#define K213_CELLH(n) (cells[n].h)
#endif
static void k213_prepare(void)
{
  const u32 *r135=(const u32*)(t8_blob+GRAVE135_OFFSET);const u8 *sec,*r;
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  int i,j,n,nc,rows,cur,npair,npal;u32 size;u8 *m;const u32 *pal;
  k213_bank=t8_blob;k213p=0;rt213[1]++;
  /* the section's offset sits in the R135 palette header's last word (0: no section) */
  if(r135[0]!=0x52313335u || !r135[7])return;
#ifdef RT213_NOHEAP
  return;   /* test: the bank carries the tables, the run time ignores them */
#endif
  sec=t8_blob+r135[7];
  if(((const u32*)sec)[0]!=0x4b323133u)rt_fatal("v213 crop section");
  npair=((const u32*)sec)[2];
  {const u32 *b=(const u32*)(sec+((const u32*)sec)[3]);npal=b[0];pal=b+1;
    if(npal>GRAVE127_PALS)rt_fatal("v213 crop palettes");}
  /* cells: the records are grouped by cell, the cells by plane */
  nc=0;rows=0;cur=-1;
  for(i=0;i<npair;i++){r=sec+20+12*i;n=(r[0]<<8)|r[1];if(n!=cur){cur=n;nc++;rows+=(K213_CELLH(n)+7)>>3;}}
  size=sizeof(K213Cell)*nc+sizeof(K213Cell*)*nc+sizeof(K213Pair)*npair+sizeof(int)*GRAVE127_GROUPS+2*rows+4;
  /* one split CCB per cell that has a band somewhere */
  {int bands=0,last=-1,has=0;
   for(i=0;i<=npair;i++){
     n=i<npair?(sec[20+12*i]<<8)|sec[21+12*i]:-2;
     if(n!=last){if(has)bands++;has=0;last=n;}
     if(i<npair){const u8 *e=sec+20+12*i;const u8 *s=sec+((e[8]<<24)|(e[9]<<16)|(e[10]<<8)|e[11]);int ns=(e[6]<<8)|e[7];
       for(j=0;j<ns;j++,s+=5)if(s[4]>s[3])has=1;}
   }
   size+=sizeof(CCB)*bands;}
  /* the state lives in the section's zeroed reserve (no AllocMem: see tools/make_k213.py) */
  {const u32 *res=(const u32*)(sec+((const u32*)sec)[1]);
   size+=(sizeof(K213State)+3)&~3u;
   if(size>res[0])rt_fatal("v213 crop reserve");
   m=(u8*)(res+1);memset(m,0,size);rt213[14]=size;rt213[15]=res[0];
   k213p=(K213State*)m;m+=(sizeof(K213State)+3)&~3u;
   k213.sec=sec;k213.npair=npair;k213.npal=npal;k213.pal=pal;k213.mem=(void*)(res+1);k213.memsize=size;}
  k213.c=(K213Cell*)m;m+=sizeof(K213Cell)*nc;
  k213.dl=(K213Cell**)m;m+=sizeof(K213Cell*)*nc;
  k213.p=(K213Pair*)m;m+=sizeof(K213Pair)*k213.npair;
  k213.of=(int*)m;m+=sizeof(int)*GRAVE127_GROUPS;
  for(i=0;i<GRAVE127_GROUPS;i++)k213.of[i]=-1;
  for(i=1;i<8;i++)k213.xorg[i]=i<=STAGE176_PLANES?grave127_x[i-1]:0;
  {CCB *splits;u16 *r8;K213Cell *c=0;
   r8=(u16*)m;m+=2*rows;m=(u8*)(((u32)m+3)&~3u);splits=(CCB*)m;cur=-1;
   for(i=0;i<k213.npair;i++){
     const u8 *e=sec+20+12*i;K213Pair *a=&k213.p[i];
     n=(e[0]<<8)|e[1];
     if(n!=cur){
       const u8 *s;int plane,h;
       cur=n;c=&k213.c[k213.ncell];
       if(n&0x8000){
#ifdef GRAVE139_OFFSET
         /* a cell of the Graveyard's merged far layer (shared mode: it scrolls with its plane) */
         const u32 *fh=(const u32*)(t8_blob+GRAVE139_OFFSET);const Grave139Cell *fc=(const Grave139Cell*)(t8_blob+fh[7])+(n&0x7fff);
         if(fh[1]!=0 || (n&0x7fff)>=3 || (n&0x7fff)>=(int)fh[2])rt_fatal("v213 crop far cell");
         plane=STAGE168_FAR_PLANE;h=fc->h;c->y0=(int)fh[6]+fc->y;c->base=t8_blob+fc->offset;c->ccb=&bg150_far_cels[n&0x7fff];
         k213.far[n&0x7fff]=k213.ncell+1;k213.xorg[plane]=(int)fh[5];
#else
         rt_fatal("v213 crop far cell");
#endif
       }else{
         const Grave127Cell *rc=&cells[n];
         if(n>255)rt_fatal("v213 crop cell");
         plane=rc->plane;h=rc->h;c->y0=grave127_y[plane-1]+rc->y;c->base=t8_blob+rc->offset;c->ccb=&grave143_cels[n].cel;
         k213.of[n]=k213.ncell;c->cell=(u8)n;
       }
       k213.ncell++;
       if(h>255)rt_fatal("v213 crop cell");
       c->pair0=i;c->h=(u8)h;c->rows8=r8;c->dirty=1;
       for(s=c->base,j=0;j<h;j++){if(!(j&7))*r8++=(u16)((s-c->base)>>2);s+=((u32)s[0]+2u)*4u;}
       if(plane<1 || plane>7)rt_fatal("v213 crop plane");
       if(!k213.count[plane])k213.first[plane]=k213.ncell-1;
       else if(k213.first[plane]+k213.count[plane]!=k213.ncell-1)rt_fatal("v213 crop cell order");
       k213.count[plane]++;
     }
     c->np++;a->cell=c;a->rec=e;
     {const u8 *s,*first=sec+((e[8]<<24)|(e[9]<<16)|(e[10]<<8)|e[11]);int ns=(e[6]<<8)|e[7],x0=(int)(short)((e[4]<<8)|e[5]),x=x0;
      for(s=first,j=0;j<ns;j++,s+=5){x+=s[0];if(s[4]>s[3] && !c->split)c->split=splits++;}
      a->range=((u32)x0<<16)|((u32)x&0xffffu);
      a->seg=first;a->lo=x0;a->hi=x0+first[0];a->st=first[1]|(first[2]<<8)|(first[3]<<16)|((u32)first[4]<<24);}
   }
  }
  for(i=0;i<8;i++){k213.force[i]=1;k213.lastok[i]=-1;}
  k213.stamp=0xffffffffu;
  {const u32 *eb=(const u32*)(sec+((const u32*)sec)[4]);int ng=eb[0];const u8 *gr=(const u8*)(eb+1);
   for(i=0;i<ng;i++,gr+=12){
     int T=gr[0],Q=gr[1];K213Group *G;
     if(T<1 || T>7 || k213.ng[T]==K213_GROUPS)rt_fatal("v213 crop groups");
     G=&k213.grp[T][k213.ng[T]++];G->q=Q;G->base=(int)(short)((gr[2]<<8)|gr[3]);G->n=(gr[4]<<8)|gr[5];
     G->pairs=sec+((gr[8]<<24)|(gr[9]<<16)|(gr[10]<<8)|gr[11]);G->ev=G->pairs+2*((gr[6]<<8)|gr[7]);
     {int np=(gr[6]<<8)|gr[7];G->pb=1;while((1<<G->pb)<np)G->pb++;G->mask=(1u<<G->pb)-1;}
     G->dx=K213_NODX;G->idx=0;
   }}
}
/* a chain is being rebuilt: its cells are re-emitted (k213_note) and its old links dropped */
static void k213_begin(int plane)
{
  int n;K213Cell *c;
  if(k213_bank!=t8_blob)k213_prepare();
  if(!k213p || plane<1 || plane>7 || !k213.count[plane])return;
  for(n=k213.count[plane],c=k213.c+k213.first[plane];n--;c++){c->on=0;c->linked=0;c->dirty=1;}
  k213.links[plane]=0;k213.force[plane]=1;
}
static void k213_note(int cell)
{
  int k;
  if(k213_bank!=t8_blob || !k213p)return;
  k=k213.of[cell];if(k>=0){k213.c[k].on=1;k213.c[k].dirty=1;}
}
static void k213_note_far(int i)
{
  int k;
  if(k213_bank!=t8_blob || !k213p || i<0 || i>=3)return;
  k=k213.far[i]-1;if(k>=0){k213.c[k].on=1;k213.c[k].dirty=1;}
}
#define K213_NONE(h) ((u32)(h)<<8)
static u32 k213_state(K213Pair *a,int dx,int h)
{
  if(dx>=a->lo && dx<a->hi)return a->st;
  if(dx<((int)a->range>>16) || dx>=((int)(a->range<<16)>>16))return K213_NONE(h);
  while(dx>=a->hi){a->seg+=5;a->lo=a->hi;a->hi+=a->seg[0];}
  while(dx<a->lo){a->seg-=5;a->hi=a->lo;a->lo-=a->seg[0];}
  a->st=a->seg[1]|(a->seg[2]<<8)|(a->seg[3]<<16)|((u32)a->seg[4]<<24);
  return a->st;
}
/* the union of the pairs' runs: the run from the top, the run to the bottom, the largest band between */
static u32 k213_merge(K213Cell *c,const int *o)
{
  int t[8],b[8],m0[8],m1[8];int n=c->np,i,j,h=c->h,top=0,bot,b0=0,b1=0,more;K213Pair *a=k213.p+c->pair0;
  if(n>8)n=8;
  for(i=0;i<n;i++){
    int dx=o[a[i].rec[2]];u32 s;
    s=k213_state(a+i,dx==K213_NODX?K213_NODX:dx-o[0],h);
    if(n==1)return s;
    t[i]=s&0xff;b[i]=(s>>8)&0xff;m0[i]=(s>>16)&0xff;m1[i]=s>>24;
    if(t[i]>top)top=t[i];
  }
  do{more=0;
    for(i=0;i<n;i++){
      if(b[i]<=top)return (u32)h|((u32)h<<8);
      if(m0[i]<=top && m1[i]>top){top=m1[i];more=1;}
    }
  }while(more);
  bot=h;for(i=0;i<n;i++)if(b[i]<bot)bot=b[i];
  do{more=0;
    for(i=0;i<n;i++)if(m0[i]<bot && m1[i]>=bot){bot=m0[i];more=1;}
  }while(more);
  for(i=0;i<n;i++)if(m1[i]>m0[i]){
    int x0=m0[i]>top?m0[i]:top,x1=m1[i]<bot?m1[i]:bot;
    for(j=0;j<n;j++){
      if(m0[j]<=x1 && m1[j]>x1)x1=m1[j]<bot?m1[j]:bot;
      if(m0[j]<x0 && m1[j]>=x0)x0=m0[j]>top?m0[j]:top;
    }
    if(x1-x0>b1-b0){b0=x0;b1=x1;}
  }
  return (u32)top|((u32)bot<<8)|((u32)b0<<16)|((u32)b1<<24);
}
static const u8 *k213_row(const K213Cell *c,int row)
{
  const u8 *s=c->base+((u32)c->rows8[row>>3]<<2);int n=row&7;
  while(n--)s+=((u32)s[0]+2u)*4u;
  return s;
}
static void k213_unlink(K213Cell *c,Bg150Chain *g,int plane)
{
  if(!c->linked)return;
  c->after->ccb_NextPtr=c->split->ccb_NextPtr;
  if(g->tail==c->split)g->tail=c->after;
  g->count--;c->linked=0;k213.links[plane]--;rt213[7]--;
}
static void k213_apply(K213Cell *c,Bg150Chain *g,int plane,u32 st,int cy)
{
  CCB *e=c->ccb;
  int h=c->h,t=st&0xff,b=(st>>8)&0xff,m0=(st>>16)&0xff,m1=st>>24,stop=cy<0?-cy:0;
  c->st=st;c->cy=cy;c->dirty=0;
  if(stop>t)t=stop;
  if(b>h)b=h;
  if(m1>m0){
    if(m0<=t){if(m1>t)t=m1;m0=m1=0;}
    else if(m1>=b){b=m0;m0=m1=0;}
    else if(m1-m0<K213_MINBAND)m0=m1=0;
  }
  if(t>=b){e->ccb_Flags|=CCB_SKIP;k213_unlink(c,g,plane);rt213[6]++;return;}
  e->ccb_Flags&=~CCB_SKIP;
  e->ccb_SourcePtr=(CelData*)k213_row(c,t);
  e->ccb_PRE0=(e->ccb_PRE0&~(0x3ffu<<6))|((u32)((m1>m0?m0:b)-t-1)<<6);
  e->ccb_YPos=(cy+t)<<16;
  if(m1>m0){
    CCB *d=c->split,*nx;
    if(!d){rt_fatal("v213 split CCB");return;}
    nx=d->ccb_NextPtr;memcpy(d,e,sizeof(CCB));d->ccb_NextPtr=nx;
    d->ccb_SourcePtr=(CelData*)k213_row(c,m1);
    d->ccb_PRE0=(e->ccb_PRE0&~(0x3ffu<<6))|((u32)(b-m1-1)<<6);
    d->ccb_YPos=(cy+m1)<<16;
    if(!c->linked){
      CCB *a=e;
#ifdef RT165_CULL
      if(a!=g->tail && a->ccb_NextPtr>=grave165_cels && a->ccb_NextPtr<grave165_cels+GRAVE165_COUNT)a=a->ccb_NextPtr;
#endif
      d->ccb_NextPtr=a->ccb_NextPtr;a->ccb_NextPtr=d;
      if(g->tail==a)g->tail=d;
      g->count++;c->linked=1;c->after=a;k213.links[plane]++;rt213[7]++;rt213[8]++;
    }
  }else k213_unlink(c,g,plane);
}
/* A zero CLUT entry that a covering cell draws would be transparent. Each palette is checked
   again only when its CLUT changes (palette cycling changes clut_ver every frame in some arenas). */
static int k213_palettes(void)
{
  Clut **slot=k213.slot;u32 *ver=k213.ver;u8 *good=k213.good;
  int pi,j,ok=1,fresh;
  if(k213.seen && k213.seen_ver==clut_ver && k213.seen_rev==stage75_all_revision)return k213.seen_ok;
  fresh=!k213.seen || k213.seen_rev!=stage75_all_revision;   /* palette slots change with stage75_all_revision: find them again */
  k213.seen=1;k213.seen_ver=clut_ver;k213.seen_rev=stage75_all_revision;
  for(pi=0;pi<k213.npal;pi++){
    const u32 *m=k213.pal+2*pi;Clut *cl;
    if(!m[0] && !m[1])continue;
    cl=slot[pi];
    if(fresh || !cl){
      cl=grave127_palette?find_clut(grave127_palette[pi].id):0;
      if(cl!=slot[pi]){slot[pi]=cl;good[pi]=2;}   /* another CLUT: check it */
    }
    if(!cl || !cl->used){slot[pi]=0;ok=0;break;}
    if(good[pi]==2 || ver[pi]!=cl->ver){
      int g=1;
      if(!cl->fsrc){for(j=1;j<64;j++)if(((m[j>>5]>>(j&31))&1) && !(j<cl->n?cl->c[j]:0)){g=0;break;}}
      else if(m[0]&1)g=CLUT_C(cl,0)!=0;   /* a fading CLUT sets STP on every entry but the first */
      good[pi]=(u8)g;ver[pi]=cl->ver;
    }
    if(!good[pi]){ok=0;break;}
  }
  if(!ok)rt213[9]++;
  k213.seen_ok=ok;return ok;
}
/* once per frame: every plane's screen x, and whether its prim is this frame's at the same worldy */
static void k213_frame(const Grave135Prim *p)
{
  int q;const Grave135Prim *row=grave135_prims[p->stamp&1];
  k213.stamp=p->stamp;k213.ok=k213_palettes();
  for(q=1;q<=STAGE176_PLANES;q++){
    const Grave135Prim *qp=&row[q-1];
    k213.o[q]=(k213.ok && qp->stamp==p->stamp && qp->worldy==p->worldy)?k213.xorg[q]-qp->worldx:K213_NODX;
  }
  for(;q<8;q++)k213.o[q]=K213_NODX;
}
#define K213_EV(G,i) (((u32)(G)->ev[2*(i)]<<8)|(G)->ev[2*(i)+1])
#define K213_EVDX(G,i) ((G)->base+(int)(K213_EV(G,i)>>(G)->pb))
#define K213_EVPAIR(G,i) (k213.p+((((u32)(G)->pairs[2*(K213_EV(G,i)&(G)->mask)])<<8)|(G)->pairs[2*(K213_EV(G,i)&(G)->mask)+1]))
static void k213_mark(K213Cell *c,int *nd)
{
  if(!c->queued){c->queued=1;k213.dl[(*nd)++]=c;}
}
static void k213_crop(const Grave135Prim *p,Bg150Chain *g)
{
  int T=p->plane,n,j,nd=0,full,wy,*o;K213Cell *c;K213Group *G;
  if(k213_bank!=t8_blob)k213_prepare();
  if(!k213p || T<1 || T>7 || !k213.count[T])return;
  if(k213.stamp!=p->stamp)k213_frame(p);
  o=k213.o;wy=p->worldy;
  /* the plane's own x is the reference (o[0]); a nearer plane not drawn at this worldy covers nothing */
  o[0]=k213.xorg[T]-p->worldx;
  full=k213.force[T] || k213.lastok[T]!=k213.ok;
  for(j=k213.ng[T],G=k213.grp[T];j--;G++){
    int d1=o[G->q];
    if(d1!=K213_NODX)d1-=o[0];
    if(d1==G->dx)continue;
    if(d1==K213_NODX || G->dx==K213_NODX || full){full=1;G->dx=d1;continue;}
    if(d1>G->dx){while(G->idx<G->n && K213_EVDX(G,G->idx)<=d1){k213_mark(K213_EVPAIR(G,G->idx)->cell,&nd);G->idx++;}}
    else{while(G->idx>0 && K213_EVDX(G,G->idx-1)>d1){G->idx--;k213_mark(K213_EVPAIR(G,G->idx)->cell,&nd);}}
    G->dx=d1;
  }
  if(full){
    /* every cell, and each group's position found again (binary search) */
    for(j=k213.ng[T],G=k213.grp[T];j--;G++){
      int lo=0,hi=G->n;
      if(G->dx!=K213_NODX)while(lo<hi){int m=(lo+hi)>>1;if(K213_EVDX(G,m)<=G->dx)lo=m+1;else hi=m;}
      G->idx=lo;
    }
    for(n=k213.count[T],c=k213.c+k213.first[T];n--;c++){c->dirty=1;k213_mark(c,&nd);}
    k213.force[T]=0;k213.lastok[T]=k213.ok;rt213[2]++;
  }else if(wy!=k213.lasty[T]){
    /* the chain moved the cells with the camera; only a cell at the screen top changes its first row */
    for(n=k213.count[T],c=k213.c+k213.first[T];n--;c++)if(c->on && (c->y0-wy<0 || c->cy<0))k213_mark(c,&nd);
  }
  k213.lasty[T]=wy;
  if(!nd)rt213[3]++;
  for(j=0;j<nd;j++){
    u32 st;int cy;
    c=k213.dl[j];c->queued=0;
    if(!c->on)continue;
    rt213[4]++;
    st=k213_merge(c,o);cy=c->y0-wy;
    if(st!=c->st || cy!=c->cy || c->dirty)k213_apply(c,g,T,st,cy);
  }
  /* a fade step (a palette change) may have changed a split cell's blend: the split follows it */
  if(k213.links[T] && k213.synced[T]!=clut_ver){
    k213.synced[T]=clut_ver;
    for(n=k213.count[T],c=k213.c+k213.first[T];n--;c++)
      if(c->linked)c->split->ccb_PIXC=c->ccb->ccb_PIXC;
  }
}
