/* The floor is an immutable source image with a per-row camera offset. */
static int floor56_t(const FloorPrim *f,int row)
{
  int t=f->base+row*flr_rowt-(int)((f->oc+row*f->dx)>>16);
  if(t<0){S255(rt56_floor[11]++);return 0;}
  if(t+320>flr_texels){S255(rt56_floor[11]++);return flr_texels-320;}
  return t;
}
/* v164 --floor-4bit: rows of 4-bit texels, 8 per word (high nibble first);
   otherwise rows of 6-bit texels, 16 per 3 words. The source address is the
   word holding the first texel and PRE0's skip field drops the texels before it. */
#ifdef RT164_FLOOR4
#define FLOOR56_STRIDE (flr_rowt/2)
#define FLOOR56_GROUP 8
#define FLOOR56_GROUP_SHIFT 3
#define FLOOR56_GROUP_BYTES 4
#define FLOOR56_BPP PRE0_BPP_4
#else
#define FLOOR56_STRIDE (flr_rowt*6/8)
#define FLOOR56_GROUP 16
#define FLOOR56_GROUP_SHIFT 4
#define FLOOR56_GROUP_BYTES 12
#define FLOOR56_BPP PRE0_BPP_6
#endif
static CCB *floor56_cel(const u8 *pixels,u16 *palette,int row,int col,int w,int h,int y)
{
  int stride=FLOOR56_STRIDE,skip=col&(FLOOR56_GROUP-1);
  CCB *c=cel_new(CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|
    CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|RT215_FLOOR_ALSC,
    (void*)(pixels+row*stride+(col/FLOOR56_GROUP)*FLOOR56_GROUP_BYTES),palette,
    ((u32)skip<<24)|((u32)(h-1)<<6)|FLOOR56_BPP,
    ((u32)(stride/4-2)<<PRE1_WOFFSET8_SHIFT)|(u32)(skip+w-1)|PRE1_TLLSB_PDC0,PIXC_OPAQUE);
  c->ccb_XPos=0;c->ccb_YPos=y*65536;c->ccb_HDX=1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
  rt56_floor[3]++;if((u32)w>rt56_floor[25])rt56_floor[25]=(u32)w;
  if((u32)h>rt56_floor[29])rt56_floor[29]=(u32)h;
  px_t16+=w*h;return c;
}
#ifdef RT56_CHECK
static void floor56_assert(int good)
{
  S255(rt56_floor[8]++);if(!good){rt56_floor[7]++;rt_fatal("floor56 pending snapshot lifetime failure");}
}
static void floor56_selftest(void)
{
  static int done;
  static FloorPrim saved[2];static u_long *owners[2],fake[4];
  FloorPrim *a,*b,*c;int base=flr_base,n=flr_n;long oc=flr_oc0,dx=flr_dx;
  u32 releases=rt56_floor[30],failures=rt56_floor[7];
  if(done)return;done=1;
  memcpy(saved,floor56_prim,sizeof(saved));memcpy(owners,floor56_owner,sizeof(owners));
  floor56_owner[0]=floor56_owner[1]=0;
  flr_base=320;flr_n=76;flr_oc0=-1;flr_dx=32768;
  a=(FloorPrim*)rt_floor_prim(1,166,75,fake);
  flr_oc0=65536;flr_dx=-32768;b=(FloorPrim*)rt_floor_prim(2,166,75,fake+1);
  floor56_assert(a && b && a!=b);floor56_assert(a->oc==-1 && a->dx==32768 && b->oc==65536 && b->dx==-32768);
  floor56_assert(!rt_floor_prim(3,166,75,fake+2));floor56_assert(rt56_floor[7]==failures+1);rt56_floor[7]=failures;
  floor56_clear(fake,1);floor56_assert(!floor56_owner[0] && floor56_owner[1]==fake+1);
  flr_oc0=2*65536;c=(FloorPrim*)rt_floor_prim(3,166,75,fake+2);
  floor56_assert(c==a && b->oc==65536 && c->oc==2*65536);
  floor56_clear(fake+1,1);floor56_assert(!floor56_owner[1] && floor56_owner[0]==fake+2);
  floor56_clear(fake+2,1);floor56_assert(!floor56_owner[0] && !floor56_owner[1]);
  memcpy(floor56_prim,saved,sizeof(saved));memcpy(floor56_owner,owners,sizeof(owners));
  flr_base=base;flr_n=n;flr_oc0=oc;flr_dx=dx;rt56_floor[30]=releases;
}
static int floor56_texel(const u8 *pixels,int pixel)
{
#ifdef RT164_FLOOR4
  return (pixels[pixel>>1]>>(pixel&1?0:4))&15;
#else
  int bit=pixel*6,i,v=0;for(i=0;i<6;i++,bit++)v=(v<<1)|((pixels[bit>>3]>>(7-(bit&7)))&1);return v;
#endif
}
static void floor56_check(const FloorPrim *f,const u8 *pixels,const CCB *c,int start,int n)
{
  int stride=(int)(((c->ccb_PRE1>>PRE1_WOFFSET8_SHIFT)&255)+2)*4;
  int skip=(c->ccb_PRE0>>24)&15,width=(c->ccb_PRE1&2047)+1-skip;
  int row,x,good=stride==FLOOR56_STRIDE && width>=320 && (c->ccb_PRE0&7)==FLOOR56_BPP &&
    c->ccb_YPos==(f->y0+start)*65536 && c->ccb_HDX==(1<<20) && !c->ccb_HDY && c->ccb_VDY==(1<<16) && !c->ccb_HDDX && !c->ccb_HDDY;
  for(row=0;row<n;row++) {
    int xpos=(int)((c->ccb_XPos+row*c->ccb_VDX)>>16);
    int expected=f->base+(start+row)*flr_rowt-(int)((f->oc+(start+row)*f->dx)>>16);
    int t=(int)(((const u8*)c->ccb_SourcePtr-pixels+row*stride)*FLOOR56_GROUP/FLOOR56_GROUP_BYTES)+skip-xpos;
    if(expected<0)expected=0;if(expected+320>flr_texels)expected=flr_texels-320;
    if(t<0 || t+320>flr_texels){rt56_floor[7]++;rt_fatal("floor56 source bounds failure");}
    if(t!=expected)good=0;
    for(x=0;x<320;x+=159)if(floor56_texel(pixels,t+x)!=floor56_texel(pixels,expected+x))good=0;
  }
  S255(rt56_floor[6]++);
  if(!good){rt56_floor[7]++;rt_fatal("floor56 source window or preamble mismatch");}
}
#endif
#if defined(RT166_FLOOR_CACHE) && defined(RT164_FAST_ROWS) && (!defined(RT56_SHEAR) || defined(RT237_FLOOR))
#if defined(RT182_SUBWAY) || defined(RT182_KNOCK)
#define FLOOR166_MAX 128   /* v182: the Subway floor (84 rows) needs more than 80 CELs */
#else
#define FLOOR166_MAX 80
#endif
volatile u32 rt166_floor[8]={0x46313636};   /* magic, reuses, rebuilds, overflow rebuilds, max cels */
static struct {
  CCB *cel;int count,valid,building,overflow,ready;u32 queued,ncel,nmulti,nclamp,nmulti_tmp,nclamp_tmp;u16 *plut;
  FloorPrim key;int start,n;const u8 *pixels,*bank;u16 *palette;
} floor166;
static int floor166_reuse(FloorPrim *f,const u8 *pixels,u16 *palette,int start,int n)
{
  if(!floor166.cel){
    floor166.cel=(CCB*)AllocMem(sizeof(CCB)*FLOOR166_MAX,MEMTYPE_ANY);
    if(!floor166.cel)rt_fatal("floor CEL cache");
    memset(floor166.cel,0,sizeof(CCB)*FLOOR166_MAX);
  }
  /* A list still queued this frame must be drawn before its CCBs change. */
  if(floor166.queued==frame_no+1){cel_flush();rt166_floor[5]++;}
  if(floor166.valid && floor166.count && floor166.pixels==pixels && floor166.palette==palette && floor166.bank==t8_blob &&
     floor166.start==start && floor166.n==n && floor166.key.oc==f->oc && floor166.key.dx==f->dx &&
     floor166.key.base==f->base && floor166.key.y0==f->y0 && floor166.key.h==f->h && floor166.key.n==f->n) {
    CCB *head=&floor166.cel[0],*tail=&floor166.cel[floor166.count-1];
    tail->ccb_Flags&=~CCB_LAST;tail->ccb_NextPtr=0;
    if(blast)blast->ccb_NextPtr=head;else bfirst=head;
    blast=tail;floor166.queued=frame_no+1;
    rt56_floor[3]+=floor166.ncel;S255(rt56_floor[27]+=floor166.nmulti);S255(rt56_floor[28]+=floor166.ncel-floor166.nmulti);S255(rt56_floor[11]+=floor166.nclamp);
    rt56_floor[4]+=0;px_t16+=320*(n-start);rt56_floor[21]=floor166.ncel;
#ifdef RT_FPS
    m_cels+=floor166.count;
#endif
    rt166_floor[1]++;
    return 1;
  }
  if(floor166.count && floor166.count<FLOOR166_MAX){
    CCB *old=&floor166.cel[floor166.count-1];   /* the old tail becomes an inner CEL again */
    old->ccb_NextPtr=&floor166.cel[floor166.count];old->ccb_Flags&=~CCB_LAST;
  }
  floor166.valid=0;floor166.count=0;floor166.building=1;floor166.overflow=0;
  floor166.key=*f;floor166.start=start;floor166.n=n;floor166.pixels=pixels;floor166.palette=palette;floor166.bank=t8_blob;
  return 0;
}
/* Only the source, the preamble words and y differ between row CELs: the
   rest of each heap CCB is written once (and the PLUT when it moves). The
   CELs are consecutive, so the list is linked once at the end. */
static void floor166_begin(u32 flags,u16 *plut)
{
  int k;
  if(!floor166.ready){
    for(k=0;k<FLOOR166_MAX;k++){
      CCB *d=&floor166.cel[k];
      d->ccb_Flags=flags;d->ccb_PIXC=PIXC_OPAQUE;d->ccb_XPos=0;
      d->ccb_HDX=1<<20;d->ccb_HDY=0;d->ccb_VDX=0;d->ccb_VDY=1<<16;d->ccb_HDDX=d->ccb_HDDY=0;
      d->ccb_NextPtr=k+1<FLOOR166_MAX?&floor166.cel[k+1]:0;d->ccb_PLUTPtr=0;
    }
    floor166.ready=1;floor166.plut=0;
  }
  if(floor166.plut!=plut){for(k=0;k<FLOOR166_MAX;k++)floor166.cel[k].ccb_PLUTPtr=plut;floor166.plut=plut;}
}
static void floor166_link(void)
{
  int k=floor166.count;CCB *head=&floor166.cel[0],*tail;
  if(!k)return;
  tail=&floor166.cel[k-1];
  /* restore the internal links a shorter list cut, then end the list here */
  tail->ccb_Flags&=~CCB_LAST;tail->ccb_NextPtr=0;
  if(blast)blast->ccb_NextPtr=head;else bfirst=head;
  blast=tail;
#ifdef RT_FPS
  m_cels+=k;
#endif
}
static void floor166_done(u32 ncel,u32 nmulti,u32 nclamp)
{
  floor166.ncel=ncel;floor166.nmulti=nmulti;floor166.nclamp=nclamp;floor166.building=0;
  floor166.valid=!floor166.overflow;floor166.queued=frame_no+1;
  if(floor166.overflow)rt166_floor[3]++;else rt166_floor[2]++;
  if((u32)floor166.count>rt166_floor[4])rt166_floor[4]=floor166.count;
}
#endif
#if defined(RT166_FLOOR_CACHE) && defined(RT164_FAST_ROWS) && (!defined(RT56_SHEAR) || defined(RT237_FLOOR))   /* v208: only the row-run path uses it */
/* The row walk with few live values: the ARM60 fetches every instruction
   from DRAM, so spills dominate. Same CELs as the generic loop below. */
static void floor166_build(const FloorPrim *f,const u8 *pixels,int start,int n)
{
  CCB *c=floor166.cel;
  long acc=f->oc+(long)start*f->dx;
  const long dx=f->dx;
  int shift=(int)(acc>>16),line=f->base+start*flr_rowt,left=n-start,y=f->y0+start;
  const int limit=flr_texels-320,rowt=flr_rowt;
  u32 nmulti=0,nclamp=0,pre1=((u32)(FLOOR56_STRIDE/4-2)<<PRE1_WOFFSET8_SHIFT)|PRE1_TLLSB_PDC0|319u;
#ifdef RT182_OBJPLANES
  /* v182: floor rows under the Subway's rails are never seen: no CEL for them */
  extern int rt182_floor_skip(int,int *);
  int sb[4],ns=rt182_floor_skip(f->y0,sb)?2:0,row=start,stop;
#endif
  while(left>0){
    int t,tc,run=1,next;
#ifdef RT182_OBJPLANES
    {int q;for(q=0;q<ns;q++)if(row>=sb[2*q] && row<sb[2*q+1]){int k=sb[2*q+1]-row;if(k>left)k=left;
       acc+=dx*k;line+=rowt*k;left-=k;y+=k;row+=k;shift=(int)(acc>>16);}
     if(left<=0)break;
     stop=left;for(q=0;q<ns;q++)if(sb[2*q]>row && sb[2*q]-row<stop)stop=sb[2*q]-row;}
#endif
    t=line-shift;tc=t;
    if(tc<0)tc=0;else if(tc>limit)tc=limit;
    acc+=dx;line+=rowt;next=(int)(acc>>16);
    if(t==tc){
#ifdef RT182_OBJPLANES
      while(run<stop && next==shift && line-shift<=limit){acc+=dx;line+=rowt;run++;next=(int)(acc>>16);}
#else
      while(run<left && next==shift && line-shift<=limit){acc+=dx;line+=rowt;run++;next=(int)(acc>>16);}
#endif
      if(run>1)nmulti++;
    }else nclamp++;
    c->ccb_SourcePtr=(CelData*)(pixels+(tc>>FLOOR56_GROUP_SHIFT)*FLOOR56_GROUP_BYTES);
    c->ccb_PRE0=((u32)(tc&(FLOOR56_GROUP-1))<<24)|((u32)(run-1)<<6)|FLOOR56_BPP;
    c->ccb_PRE1=pre1+(u32)(tc&(FLOOR56_GROUP-1));
    c->ccb_YPos=y<<16;
    c++;left-=run;y+=run;shift=next;
#ifdef RT182_OBJPLANES
    row+=run;
#endif
  }
  floor166.count=c-floor166.cel;
  floor166.nmulti_tmp=nmulti;floor166.nclamp_tmp=nclamp;
}
#endif
#ifdef RT237_FLOOR
/* v237: two ways to draw the same floor. One sheared cel for up to 75 rows is best on the FZ-1, which pays about 24 us
   a cel (v208); Opera draws each texel of a sheared cel as a quad over two pixels, nearly twice the work, and is best with
   v164's straight runs of rows. The first floor of the session is drawn both ways as often as fits in two fields
   (as bench/celbench.c does), and the faster way is kept: rt217_cfg bit 25 known, bit 26 rows; the launcher hands
   the word on. [1] sheared lists drawn, [2] row lists drawn, [3] rows in use */
extern u32 rt217_cfg;
volatile u32 rt237_floor[4]={0x46323337};
static void floor56_draw(FloorPrim *f);
static int floor237_force;
static int floor237_room(void)   /* the row cels' memory; without it: sheared */
{
  if(!floor166.cel){
    floor166.cel=(CCB*)AllocMem(sizeof(CCB)*FLOOR166_MAX,MEMTYPE_ANY);
    if(!floor166.cel)return 0;
    memset(floor166.cel,0,sizeof(CCB)*FLOOR166_MAX);floor166.ready=0;floor166.valid=0;floor166.count=0;
  }
  return 1;
}
static void floor237_pick(const FloorPrim *f)
{
  FloorPrim g=*f;int k;u32 t;
  rt217_cfg|=1ul<<25;rt217_cfg&=~(1ul<<26);
  if(!floor237_room())return;
  cel_flush();before_draw();
  g.dx=32768;   /* half a pixel a row, a usual slope; the real floor covers it afterwards */
  for(k=1;k<3;k++){
    CCB *head;u32 n=0;
    floor237_force=k;floor56_draw(&g);floor237_force=0;
    if(!bfirst)return;
    blast->ccb_Flags|=CCB_LAST;head=bfirst;bfirst=blast=0;
    t=GrafBase->gf_VBLNumber;while(GrafBase->gf_VBLNumber==t);
    t=GrafBase->gf_VBLNumber;
    do{DrawCels(cur_bitmap,head);n++;}while(GrafBase->gf_VBLNumber-t<2);
    rt237_floor[k]=n;
  }
  floor166.valid=0;
  if(rt237_floor[2]>rt237_floor[1])rt217_cfg|=1ul<<26;
  else{FreeMem(floor166.cel,sizeof(CCB)*FLOOR166_MAX);floor166.cel=0;}
}
#define FLOOR237_AND && rows237
#else
#define FLOOR237_AND
#endif
static void floor56_draw(FloorPrim *f)
{
#ifdef RT237_FLOOR
  int rows237;
#endif
  const T8Floor *asset=floor8();const u8 *pixels=0;u16 *palette=0;
#ifdef RT56_SHEAR
  int basecol,baserow;
#endif
#ifdef RT56_SWEEP
  static FloorPrim view;
  static const long oc[8]={-300*65536,300*65536,-319*65536,319*65536,32768,-32768,0,0};
  static const long dx[8]={81920,-81920,0,0,16384,-16384,163840,-163840};
  int phase=(int)((f->oc>>16)&7);
#endif
  int n=f->h<f->n?f->h:f->n,start=f->y0<0?-f->y0:0,end=240-f->y0,i,cels=(int)rt56_floor[3];
#if defined(RT182_OBJPLANES) && defined(RT237_FLOOR)
  int sb237[4],ns237;
#endif
#ifdef RT56_CHECK
  floor56_selftest();
#endif
#ifdef RT56_SWEEP
  view=*f;f=&view;f->oc=oc[phase];f->dx=dx[phase];
  if(phase==2)f->y0=-12;if(phase==3)f->y0=225;
  n=f->h<f->n?f->h:f->n;start=f->y0<0?-f->y0:0;end=240-f->y0;
  rt56_floor[31]|=1u<<phase;
#endif
#ifdef RT56_SHEAR
  basecol=f->base%flr_rowt;baserow=f->base/flr_rowt;
#endif
  if(n>end)n=end;if(n<=start)return;
  rt56_floor[4]+=(u32)(n-start);rt56_floor[16]=(u32)f->oc;rt56_floor[17]=(u32)f->dx;rt56_floor[18]=(u32)f->base;
  rt56_floor[19]=(u32)f->y0;rt56_floor[20]=(u32)f->h;
  if((long)(f->oc>>16)<(long)rt56_floor[12])rt56_floor[12]=(u32)(f->oc>>16);
  if((long)(f->oc>>16)>(long)rt56_floor[13])rt56_floor[13]=(u32)(f->oc>>16);
  if(f->dx<(long)rt56_floor[14])rt56_floor[14]=(u32)f->dx;
  if(f->dx>(long)rt56_floor[15])rt56_floor[15]=(u32)f->dx;
  if(asset){pixels=t8_blob+(((u32)asset->o_hi<<16)|asset->o_lo);palette=t8_plut(T8MAX,asset->rep,f->clut);}
  else if(!floor6())return;
#ifdef RT237_FLOOR
  if(pixels && !floor237_force && !(rt217_cfg>>25&1) && n-start>=40)floor237_pick(f);
  rows237=floor237_force?floor237_force==2:(int)(rt217_cfg>>26&1);
  if(rows237 && !floor237_room())rows237=0;
  rt237_floor[3]=(u32)rows237;
#endif
#if defined(RT164_FAST_ROWS) && (!defined(RT56_SHEAR) || defined(RT237_FLOOR))
  /* v164 --floor-rows: one unsheared CEL per run of rows. Rows are stored back
     to back and flr_rowt is a multiple of the texel group, so the first texel
     t of a row is addressed linearly: no division, no per-row recomputation. */
#ifdef RT166_FLOOR_CACHE
  /* v166: the row CELs depend only on the floor prim, the source and the PLUT
     pointer, and the camera is still in most frames: keep the last list in
     heap CCBs and link it again when nothing changed. */
  if(pixels FLOOR237_AND && floor166_reuse(f,pixels,palette,start,n))return;
#endif
  if(pixels FLOOR237_AND) {
    /* Row i starts at linear texel base+i*rowt-(scroll>>16). Consecutive rows
       share one CEL while the integer scroll stays the same. Counters are
       kept in locals and published once. */
    long acc=f->oc+(long)start*f->dx,dx=f->dx;
    int line=f->base+start*flr_rowt,limit=flr_texels-320,rowt=flr_rowt,shift=(int)(acc>>16),i0;
    u32 flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|RT215_FLOOR_ALSC;
    u32 pre1=((u32)(FLOOR56_STRIDE/4-2)<<PRE1_WOFFSET8_SHIFT)|PRE1_TLLSB_PDC0;
    u32 ncel=0,nmulti=0,nclamp=0;
    int y=f->y0+start;
#ifdef RT166_FLOOR_CACHE
    floor166_begin(flags,palette);
    if(n-start<=FLOOR166_MAX){
      u32 ncel_;
      floor166_build(f,pixels,start,n);ncel_=(u32)floor166.count;
#ifdef RT56_CHECK
      {int k,row=start;for(k=0;k<(int)ncel_;k++){int run_=(int)((floor166.cel[k].ccb_PRE0>>6)&1023)+1;floor56_check(f,pixels,&floor166.cel[k],row,run_);row+=run_;}}
#endif
      floor166_link();floor166_done(ncel_,floor166.nmulti_tmp,floor166.nclamp_tmp);
      rt56_floor[3]+=ncel_;S255(rt56_floor[27]+=floor166.nmulti_tmp);S255(rt56_floor[28]+=ncel_-floor166.nmulti_tmp);S255(rt56_floor[11]+=floor166.nclamp_tmp);
      px_t16+=320*(n-start);rt56_floor[21]=rt56_floor[3]-(u32)cels;
      if(rt56_floor[21]>rt56_floor[5])rt56_floor[5]=rt56_floor[21];
      return;
    }
#endif
    for(i=start;i<n;) {
      int t=line-shift,tc=t<0?0:t>limit?limit:t,skip=tc&(FLOOR56_GROUP-1),run=1,next;
      CCB *c;
      acc+=dx;line+=rowt;next=(int)(acc>>16);
      if(t==tc)
        while(i+run<n && next==shift && line-shift<=limit) {acc+=dx;line+=rowt;run++;next=(int)(acc>>16);}
      else nclamp++;
#ifdef RT166_FLOOR_CACHE
      if(floor166.count<FLOOR166_MAX){
        c=&floor166.cel[floor166.count++];
        c->ccb_SourcePtr=(CelData*)(pixels+(tc>>FLOOR56_GROUP_SHIFT)*FLOOR56_GROUP_BYTES);
        c->ccb_PRE0=((u32)skip<<24)|((u32)(run-1)<<6)|FLOOR56_BPP;c->ccb_PRE1=pre1|(u32)(skip+319);
        c->ccb_YPos=y<<16;
#ifdef RT56_CHECK
        floor56_check(f,pixels,c,i,run);
#endif
        i0=i;i+=run;y+=run;shift=next;ncel++;if(run>1)nmulti++;(void)i0;
        continue;
      }
      if(!floor166.overflow){floor166_link();floor166.overflow=1;}
      c=cel_new(flags,(void*)(pixels+(tc>>FLOOR56_GROUP_SHIFT)*FLOOR56_GROUP_BYTES),palette,
        ((u32)skip<<24)|((u32)(run-1)<<6)|FLOOR56_BPP,pre1|(u32)(skip+319),PIXC_OPAQUE);
#else
      c=cel_new(flags,(void*)(pixels+(tc>>FLOOR56_GROUP_SHIFT)*FLOOR56_GROUP_BYTES),palette,
        ((u32)skip<<24)|((u32)(run-1)<<6)|FLOOR56_BPP,pre1|(u32)(skip+319),PIXC_OPAQUE);
#endif
      c->ccb_XPos=0;c->ccb_YPos=y<<16;c->ccb_HDX=1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
#ifdef RT56_CHECK
      floor56_check(f,pixels,c,i,run);
#endif
      i0=i;i+=run;y+=run;shift=next;ncel++;if(run>1)nmulti++;(void)i0;
    }
#ifdef RT166_FLOOR_CACHE
    if(!floor166.overflow)floor166_link();
    floor166_done(ncel,nmulti,nclamp);
#endif
    rt56_floor[3]+=ncel;S255(rt56_floor[27]+=nmulti);S255(rt56_floor[28]+=ncel-nmulti);S255(rt56_floor[11]+=nclamp);
    px_t16+=320*(n-start);
    rt56_floor[21]=rt56_floor[3]-(u32)cels;
    if(rt56_floor[21]>rt56_floor[5])rt56_floor[5]=rt56_floor[21];
    return;
  }
#endif
#if defined(RT182_OBJPLANES) && defined(RT237_FLOOR)
  /* v237: the rows under the Subway's rails (v182) are left out of the sheared bands too */
  {extern int rt182_floor_skip(int,int *);ns237=rt182_floor_skip(f->y0,sb237)?2:0;}
#endif
  for(i=start;i<n;) {
    int run=1,t,y;
#if defined(RT182_OBJPLANES) && defined(RT237_FLOOR)
    int q,stop237=n;
    for(q=0;q<ns237;q++)if(i>=sb237[2*q] && i<sb237[2*q+1])i=sb237[2*q+1];
    if(i>=n)break;
    for(q=0;q<ns237;q++)if(sb237[2*q]>i && sb237[2*q]<stop237)stop237=sb237[2*q];
#endif
    t=floor56_t(f,i);y=f->y0+i;
#ifdef RT56_SHEAR
#ifndef RT56_BAND
#define RT56_BAND 75
#endif
    if(pixels) {
#if defined(RT182_OBJPLANES) && defined(RT237_FLOOR)
      int band=stop237-i;
#else
      int band=n-i;
#endif
      if(band>RT56_BAND)band=RT56_BAND;
      while(band>0) {
        int first=basecol-(int)((f->oc+i*f->dx)>>16),last=basecol-(int)((f->oc+(i+band-1)*f->dx)>>16);
        int left=first<last?first:last,right=(first>last?first:last)+320;
        /* Source rows are contiguous. A band may span a logical row boundary;
           normalize its initial address and retain the original row stride. */
        int linear=(baserow+i)*flr_rowt+left;
        int last_linear=(baserow+i+band-1)*flr_rowt+right;
        if(linear>=0 && last_linear<=flr_texels && right-left<=2032) {
          int source_row=linear/flr_rowt,source_col=linear-source_row*flr_rowt;
          CCB *c=floor56_cel(pixels,palette,source_row,source_col,right-left,band,y);
          c->ccb_XPos=(left-basecol)*65536+f->oc+i*f->dx;c->ccb_VDX=f->dx;
          S255(rt56_floor[26]++);rt56_floor[24]=RT56_BAND;
#ifdef RT56_CHECK
          floor56_check(f,pixels,c,i,band);
#endif
          i+=band;goto next_band;
        }
        band>>=1;
      }
    }
#endif
#ifndef RT56_REFERENCE
    while(i+run<n && floor56_t(f,i+run)==t+run*flr_rowt)run++;
#endif
    if(pixels) {
      int row=t/flr_rowt,col=t-row*flr_rowt;
      CCB *c=floor56_cel(pixels,palette,row,col,320,run,y);
#ifdef RT56_CHECK
      floor56_check(f,pixels,c,i,run);
#endif
    } else {
      VEnt e;memset(&e,0,sizeof(e));e.rowb=flr_rowt*6/8;e.src=flr6+(t>>4)*12;
      draw_p6(&e,f->clut,t&15,0,320,run,0,y,320,y,0,y+run,0);rt56_floor[3]+=2;
    }
    if(run>1)S255(rt56_floor[27]++);else S255(rt56_floor[28]++);
    i+=run;
#ifdef RT56_SHEAR
next_band:;
#endif
  }
  rt56_floor[21]=rt56_floor[3]-(u32)cels;
  if(rt56_floor[21]>rt56_floor[5])rt56_floor[5]=rt56_floor[21];
}
