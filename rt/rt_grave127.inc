/* Exact 4/6-bit scenery with persistent CEL descriptions and palettes. */
typedef struct {u16 plane,palette,x,y,w,h;u32 offset,bpp,bytes;u8 rep[32];} Grave127Cell;
typedef struct {u_short id;u32 ver;int valid;u16 colors[64];int fastlevel;u32 colorsver;} Grave127Palette;
typedef struct {u16 plane,pad,w,h;u32 offset,bytes;} Grave135RGB;
typedef struct {u_long tag;u8 r0,g0,b0,code;int plane,worldx,worldy;u32 stamp;} Grave135Prim;
#ifdef RT166_PALETTES
/* v166: these two tables live on the heap so the program stays inside 19 pages. */
static Grave127Palette *grave127_palette;
#else
static Grave127Palette grave127_palette[GRAVE127_PALS];
#endif
#if defined(RT176_BELL) || defined(RT182_SUBWAY) || defined(RT182_KNOCK)
static Grave135Prim grave135_prims[2][7];	/* v176: seven planes */
#else
static Grave135Prim grave135_prims[2][6];
#endif
static u32 grave127_frame;
volatile u32 rt127[24]={0x5331354d};
volatile u32 rt135[16]={0x53313552};
volatile u32 rt138_fades[16]={0x53313846};
static u32 grave138_pixc(int level)
{
  u32 half;int k=level/8;
  /* k/16 for k<=8; (source*(k-8)/8 + source)/2 above 1/2.
     Both operands use cel data, so fading never reads the framebuffer. */
  if(k<1)return 0;
  if(k<=8)half=(u32)(k-1)<<10;
  else half=((u32)(k-9)<<10)|0x3c1u;
  return half|(half<<16);
}
static int rt188_x7=0x7fffffff;   /* v188: Graveyard layer 7 world x, from its own list */
#include "rt_bg150_core.inc"
#ifdef RT166_PALETTES
static void grave166_tables(void);
#endif
void rt127_set_palette(int index,int id)
{
#ifdef RT166_PALETTES
  if(!grave127_palette)grave166_tables();
#endif
  if(index<0 || index>=GRAVE127_PALS)rt_fatal("hybrid scenery palette index");
  bg150_invalidate();
  grave127_palette[index].id=(u_short)id;grave127_palette[index].valid=0;stage75_all_revision++;
}
static int rt127_owns(const CCB *c){return 0;}
static int rt135_is_prim(const void *p)
{return (u32)p>=(u32)grave135_prims && (u32)p<(u32)(grave135_prims+2);}
int rt127_layer(u_long *ot,int plane,int worldx,int worldy)
{
  Grave135Prim *p;
#ifdef STAGE168_MERGE_PLANE
  /* v168: the buildings and the baked-in sky stay at the round-start position. */
  if(plane==STAGE168_MERGE_PLANE)worldx=STAGE168_MERGE_X;
#endif
  if(!t8_blob || plane<1 || plane>7)rt_fatal("hybrid scenery not initialized");
  if(plane==STAGE168_SKIP_PLANE){rt188_x7=worldx;return 0;}   /* v188: layer 7's own (unscrolling) x */
  p=&grave135_prims[frame_no&1][plane-1];
  p->r0=p->g0=p->b0=0;p->code=0xf5;p->plane=plane;p->worldx=worldx;p->worldy=worldy;p->stamp=frame_no;
  AddPrim(ot,p);rt127[2]++;return 1;
}
static void grave135_place(CCB *c,int x,int y)
{
  c->ccb_XPos=x*65536;c->ccb_YPos=y*65536;c->ccb_HDX=1<<20;c->ccb_HDY=0;
  c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
}
#include "rt_cull165.inc"
#include "rt_pal166.inc"
#ifdef RT213_CROP
static void k213_begin(int plane);
static void k213_note(int cell);
static void k213_note_far(int i);
#define K213_BEGIN(plane) if(bg150_active)k213_begin(plane)
#define K213_NOTE(i) k213_note(i)
#define K213_NOTE_FAR(i) k213_note_far(i)
#else
#define K213_BEGIN(plane)
#define K213_NOTE(i)
#define K213_NOTE_FAR(i)
#endif
#ifdef GRAVE139_OFFSET
#include "rt_far139.inc"
#endif
/* Persist exact coded palettes; source masks remain the existing 4/6-bit
   groups, including their original palette identities and tight bounds. */
typedef struct {u16 colors[32];u32 ver,used;} Grave143Pal;
typedef struct {CCB cel;u32 queued;
#ifdef RT208_VCLIP
  const u8 *csrc,*cbase;u16 ctop,cvh;   /* v208: rows skipped above the screen, rows drawn, first drawn row */
#endif
} Grave143Cel;
#ifndef GRAVE127_GROUPS_CAP
#define GRAVE127_GROUPS_CAP GRAVE127_GROUPS
#endif
/* v206: the bands a cell is cut into (tools/make_stage168.py) have the same colours, so the
   colour tables are kept per colour set, not per cell: grave206_ps maps a cell to its set. */
#ifndef GRAVE206_PSCAP
#define GRAVE206_PSCAP GRAVE127_GROUPS_CAP
#endif
static u16 *grave206_ps;
static const void *grave206_ps_for;
static void grave206_share(void)
{
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  int i,j,n=GRAVE127_GROUPS,k=0;
  if(grave206_ps && grave206_ps_for==(const void*)cells)return;
  if(!grave206_ps){grave206_ps=(u16*)AllocMem(2*GRAVE127_GROUPS_CAP,MEMTYPE_ANY);if(!grave206_ps)rt_fatal("v206 colour sets");}
  for(i=0;i<n;i++){
    for(j=0;j<i;j++)if(!(cells[i].palette&0x8000) && cells[j].palette==cells[i].palette && !memcmp(cells[j].rep,cells[i].rep,32))break;
    grave206_ps[i]=(u16)(j<i?grave206_ps[j]:k++);
  }
  if(k>GRAVE206_PSCAP)rt_fatal("v206 colour set cap");
  grave206_ps_for=(const void*)cells;
}
#define G206(i) (grave206_ps[i])
#ifdef RT166_PALETTES
static Grave143Pal *grave143_pal;
/* v171: the scenery CCBs live on the heap too, sized to the stage's cell count,
   so a stage with many strip cells does not push the program past 19 pages. */
static Grave143Cel *grave143_cels;
static void grave166_tables(void)
{
  grave127_palette=(Grave127Palette*)AllocMem(sizeof(Grave127Palette)*GRAVE127_PALS,MEMTYPE_ANY);
  grave143_pal=(Grave143Pal*)AllocMem(sizeof(Grave143Pal)*GRAVE206_PSCAP,MEMTYPE_ANY);
  grave143_cels=(Grave143Cel*)AllocMem(sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP,MEMTYPE_ANY);
  if(!grave127_palette || !grave143_pal || !grave143_cels)rt_fatal("scenery palette tables");
  memset(grave127_palette,0,sizeof(Grave127Palette)*GRAVE127_PALS);memset(grave143_pal,0,sizeof(Grave143Pal)*GRAVE206_PSCAP);
  memset(grave143_cels,0,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);
}
#else
static Grave143Pal grave143_pal[GRAVE127_GROUPS];
static Grave143Cel grave143_cels[GRAVE127_GROUPS];
#endif
/* Rebuild a scenery palette from its CLUT (also used by the v166 chain refresh). */
static void grave127_pal_update(Grave127Palette *pal,int index,Clut *cl)
{
  int j;
    const u32 *head=(const u32*)(t8_blob+GRAVE135_OFFSET);
    const u16 *expected=(const u16*)(t8_blob+head[5]+128*index);
    pal->fastlevel=-1;
#ifdef RT138_FAST_FADES
    if(cl->fsrc && cl->flevel>0 && cl->flevel<=128 && !(cl->flevel&7)){
      int good=1;
#ifdef RT166_PALETTES
      /* The source palette and the bank colours are constant, so whether a
         fade source matches the bank is computed once per source. */
      static struct {const u16 *src;const u8 *bank;u16 n;u8 good;} seen[GRAVE127_PALS];
      if(seen[index].src==cl->fsrc && seen[index].bank==t8_blob && seen[index].n==cl->n)good=seen[index].good;
      else {
#endif
      for(j=1;j<64;j++)if(expected[j]){
        u16 pc=j<cl->n?cl->fsrc[j]:0,c=psx2rgb(pc)&0x7fff;if((pc?(c?c:1):0)!=expected[j])good=0;
      }
#ifdef RT166_PALETTES
        seen[index].src=cl->fsrc;seen[index].bank=t8_blob;seen[index].n=cl->n;seen[index].good=(u8)good;
      }
#endif
      if(good)pal->fastlevel=cl->flevel;
    }
#endif
    if(pal->fastlevel>0){
      /* An immutable palette tag keeps per-cell PLUTs reusable as only
         the hardware multiplier changes. Both P-modes use this math. */
      if(pal->colorsver!=0xffffffffu)memcpy(pal->colors,expected,128);
      pal->colorsver=0xffffffffu;
    }else{
#ifdef RT166_PALETTES
      grave166_colors(pal,index,cl);
#else
      for(j=0;j<64;j++){u16 pc=j<cl->n?CLUT_C(cl,j):0,c=psx2rgb(pc)&0x7fff;pal->colors[j]=pc?(c?c:1):0;}
#endif
      pal->colorsver=cl->ver;
    }
    pal->valid=1;pal->ver=cl->ver;rt127[7]++;
}
#ifdef STAGE168_CROP_OFFSET
static u32 s168_gen;
#endif

#ifdef RT193_MIXED
/* v193: a cell whose colours come from several palettes (the Temple's
   palettes are interleaved across each picture, so one cell per palette
   spanned the whole plane). Its 32 codes (palette << 6 | index, 0xffff unused)
   sit just before its pixels; code 0 holds the mask of palettes it uses. The
   colours are rebuilt when any of those palettes changes. */
volatile u32 rt193_mixed[4]={0x4d313933};   /* [1] rebuilds [2] fast-fade levels differ in a cell */
static Grave127Palette *grave193_mixed(int i,const Grave127Cell *r)
{
  const u16 *codes=(const u16*)(t8_blob+r->offset-64);
  u32 mask=codes[0],h=0x811c9dc5u;int pi,j,fl=-2;Grave127Palette *first=0;
  for(pi=0;pi<GRAVE127_PALS;pi++)if(mask&(1u<<pi)){
    Grave127Palette *pal=&grave127_palette[pi];Clut *cl=find_clut(pal->id);
    if(!cl || !cl->used)rt_fatal("coded scenery palette");
    if(!pal->valid || pal->ver!=cl->ver)grave127_pal_update(pal,pi,cl);
    if(bg150_active)bg150_watch(pi,cl);
    h=(h^pal->colorsver)*16777619u;
    if(!first){first=pal;fl=pal->fastlevel>0?pal->fastlevel:0;}
    else if((pal->fastlevel>0?pal->fastlevel:0)!=fl)rt193_mixed[2]++;
  }
  if(!first)rt_fatal("mixed scenery cell");
  if(grave143_pal[G206(i)].ver!=h){
    if(grave143_pal[G206(i)].used==frame_no)cel_flush();
    grave143_pal[G206(i)].colors[0]=0;
    for(j=1;j<32;j++){u16 k=codes[j];grave143_pal[G206(i)].colors[j]=k==0xffff?0:grave127_palette[k>>6].colors[k&63];}
    grave143_pal[G206(i)].ver=h;S255(rt143[2]++);rt193_mixed[1]++;
  }else S255(rt143[3]++);
  return first;
}
#endif
#ifdef RT208_VCLIP
/* v208: a packed cell whose rows start above the screen is drawn from its first
   visible row: the CEL engine reads every
   source pixel it is given, on screen or not. Packed 4/6-bit rows start with a byte
   holding the row's length in words minus 2, so the first visible row is found by
   walking the row heads (cached per cell; the camera rarely moves vertically).
   Planes with occlusion strips crop their own rows and are left alone. */
volatile u32 rt208_vclip[8]={0x56433038};   /* magic, cells clipped, rows skipped, rows cut at the bottom, walks */
static u32 grave208_strip_planes;static const void *grave208_strip_for;
static int grave208_noclip(int plane)
{
#ifdef STAGE168_CROP_OFFSET
  if(grave208_strip_for!=t8_blob){
    const u8 *k=t8_blob+STAGE168_CROP_OFFSET;const u16 *t;u32 n,nt;
    grave208_strip_planes=0;grave208_strip_for=t8_blob;
    if(((const u32*)k)[0]==0x4b313638u){nt=((const u32*)k)[1];t=(const u16*)(k+8);
      for(n=0;n<nt && n<8;n++,t+=4+4*t[3])grave208_strip_planes|=1u<<(t[0]&31);}
  }
  return (grave208_strip_planes>>(plane&31))&1;
#else
  (void)plane;return 0;
#endif
}
static int grave208_ctop(int cell){return grave143_cels?(int)grave143_cels[cell].ctop:0;}
static const u8 *grave208_rows(Grave143Cel *g,const u8 *src,int top)
{
  int k;
  if(g->csrc && g->ctop==(u16)top && g->cbase==src)return g->csrc;
  g->cbase=src;
  for(k=0;k<top;k++)src+=((u32)src[0]+2u)*4u;
  g->csrc=src;g->ctop=(u16)top;rt208_vclip[4]++;
  return src;
}
#endif
#if defined(RT216_ASM) && !defined(RT170_SOUL)   /* not on the Soul: 0.02 ms there for 268 bytes it lacks */
#define RT216_RANGE
/* v216: each plane's cells lie in [g216_lo, g216_hi) (found once per bank), so a
   rebuild visits its own plane's cells, in the same order, not all of them */
static const u8 *g216_bank;static u8 g216_lo[STAGE176_PLANES+1],g216_hi[STAGE176_PLANES+1];
static void g216_range(const Grave127Cell *cells,int plane,int *lo,int *hi)
{
  int i;
  if(g216_bank!=t8_blob){
    memset(g216_lo,GRAVE127_GROUPS,sizeof(g216_lo));memset(g216_hi,0,sizeof(g216_hi));
    for(i=GRAVE127_GROUPS;i--;){int p=cells[i].plane;if(p<=STAGE176_PLANES){g216_lo[p]=(u8)i;if(!g216_hi[p])g216_hi[p]=(u8)(i+1);}}
    g216_bank=t8_blob;
  }
  if((unsigned)plane>STAGE176_PLANES || GRAVE127_GROUPS>255){*lo=0;*hi=GRAVE127_GROUPS;}else{*lo=g216_lo[plane];*hi=g216_hi[plane];}
}
#endif
static void rt135_draw_base(const void *vp)
{
  const Grave135Prim *p=(const Grave135Prim*)vp;
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  int i,j,plane=p->plane,x=grave127_x[plane-1]-p->worldx,y=grave127_y[plane-1]-p->worldy;
#ifdef RT165_CULL
  int cull_ok;
#endif
#ifdef RT166_PALETTES
  if(!grave127_palette)grave166_tables();
#endif
#ifdef GRAVE139_OFFSET
  if(plane==STAGE168_FAR_PLANE){grave139_draw(p);return;}
#endif
#ifdef RT165_CULL
  cull_ok=grave165_ok(p);
#endif
  grave206_share();
  K213_BEGIN(plane);
  if(grave127_frame!=frame_no){grave127_frame=frame_no;rt127[4]=0;}
#ifdef RT216_RANGE
  {int lo216,hi216;g216_range(cells,plane,&lo216,&hi216);
  for(i=lo216;i<hi216;i++)if(cells[i].plane==plane){
#else
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==plane){
#endif
    const Grave127Cell *r=&cells[i];Grave127Palette *pal;Clut *cl;CCB *c;
    int cx=x+r->x,cy=y+r->y;
#ifdef RT163_NATIVE_SUBMIT
    bg163_bounds(cx,cy,r->w,r->h);
#endif
    if(cx>=320 || cy>=240 || cx+r->w<=0 || cy+r->h<=0){rt127[6]++;continue;}
#ifdef RT198_PIT
    if(r->offset&0x80000000u){
      if(((r->offset>>24)&0x7f)==0x7f){if(!rt198_band)continue;}   /* v220: the fall band, once the fall has read it */
      else if(rt198_tail_lent)continue;   /* v198: left behind in the fall */
    }
#endif
#ifdef RT193_MIXED
    if(r->palette&0x8000)pal=grave193_mixed(i,r);
    else
#endif
    {
    pal=&grave127_palette[r->palette];
    cl=find_clut(pal->id);if(!cl || !cl->used)rt_fatal("coded scenery palette");
    if(!pal->valid || pal->ver!=cl->ver)grave127_pal_update(pal,r->palette,cl);
    if(bg150_active)bg150_watch(r->palette,cl);
    if(grave143_pal[G206(i)].ver!=pal->colorsver){
      if(grave143_pal[G206(i)].used==frame_no)cel_flush();
      for(j=0;j<32;j++)grave143_pal[G206(i)].colors[j]=r->rep[j]?pal->colors[r->rep[j]]:0;
      grave143_pal[G206(i)].ver=pal->colorsver;S255(rt143[2]++);
    }else S255(rt143[3]++);
    }
    grave143_pal[G206(i)].used=frame_no;
    if(grave143_cels[i].queued==frame_no+1)cel_flush();
    c=&grave143_cels[i].cel;
#ifdef RT198_PIT
#define G198_PIX(r) ((r)->offset&0x80000000u?((((r)->offset>>24)&0x7f)==0x7f?rt198_band:rt198_tail[((r)->offset>>24)&0x7f])+((r)->offset&0xffffffu):t8_blob+(r)->offset)
#else
#define G198_PIX(r) (t8_blob+(r)->offset)
#endif
#ifdef RT208_VCLIP
    {
    int top=0,vh=r->h;const u8 *src=G198_PIX(r);
    if(!grave208_noclip(r->plane)){
      if(cy<0)top=-cy;   /* rows below the screen are not cut: no gain measured, and the Pit drew differently */
#ifdef RT163_NATIVE_SUBMIT
      /* v249: a chain with rows left out above the screen holds only until the camera rises: it used to be moved down with them
         missing (black at the top in jumps; at the Balcony's left end a step, its two walls being different planes) */
      if(top && bg150_active && bg150_active->y>bg150_active->miny)bg150_active->miny=bg150_active->y;
#endif
      vh-=top;
      if(top){src=grave208_rows(&grave143_cels[i],src,top);rt208_vclip[2]+=(u32)top;}
      else{grave143_cels[i].ctop=0;grave143_cels[i].csrc=0;}
      if(top || vh!=r->h)rt208_vclip[1]++;
    }
    if(c->ccb_SourcePtr!=(CelData*)src || grave143_cels[i].cvh!=(u16)vh){
      memset(c,0,sizeof(*c));c->ccb_Flags=RT215_SCENE(CEL_FLAGS);c->ccb_SourcePtr=(CelData*)src;c->ccb_PLUTPtr=grave143_pal[G206(i)].colors;
      c->ccb_PRE0=((u32)(vh-1)<<6)|((r->bpp&0xff)==4?PRE0_BPP_4:PRE0_BPP_6);c->ccb_PRE1=(r->w-1)|PRE1_TLLSB_PDC0;c->ccb_PIXC=0x1f001f00u;
      grave143_cels[i].cvh=(u16)vh;
      grave135_place(c,cx,cy+top);S255(rt143[14]++);
      if(r->bpp&0x100){c->ccb_XPos=(cx+r->w)*65536;c->ccb_HDX=-(1<<20);}
#ifdef STAGE168_CROP_OFFSET
      s168_gen++;
#endif
    }else{c->ccb_XPos=(r->bpp&0x100?cx+r->w:cx)*65536;c->ccb_YPos=(cy+top)*65536;S255(rt143[15]++);}
    }
    if(0){
#endif
    if(c->ccb_SourcePtr!=(CelData*)G198_PIX(r)){
      memset(c,0,sizeof(*c));c->ccb_Flags=RT215_SCENE(CEL_FLAGS);c->ccb_SourcePtr=(CelData*)G198_PIX(r);c->ccb_PLUTPtr=grave143_pal[G206(i)].colors;
      c->ccb_PRE0=((u32)(r->h-1)<<6)|((r->bpp&0xff)==4?PRE0_BPP_4:PRE0_BPP_6);c->ccb_PRE1=(r->w-1)|PRE1_TLLSB_PDC0;c->ccb_PIXC=0x1f001f00u;
      grave135_place(c,cx,cy);S255(rt143[14]++);
      if(r->bpp&0x100){c->ccb_XPos=(cx+r->w)*65536;c->ccb_HDX=-(1<<20);}   /* v198: a mirrored block */
#ifdef STAGE168_CROP_OFFSET
      s168_gen++;
#endif
    }else{c->ccb_XPos=(r->bpp&0x100?cx+r->w:cx)*65536;c->ccb_YPos=cy*65536;S255(rt143[15]++);}
#ifdef RT208_VCLIP
    }
#endif
    c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
    c->ccb_PIXC=pal->fastlevel>0?grave138_pixc(pal->fastlevel):0x1f001f00u;
    if(pal->fastlevel>0)rt138_fades[1]++;else rt138_fades[2]++;
    if(bg150_active)bg150_emit(c);
    else {if(blast)blast->ccb_NextPtr=c;else bfirst=c;blast=c;}
    K213_NOTE(i);
    grave143_cels[i].queued=frame_no+1;
#ifdef RT165_CULL
    grave165_after(0,i,c,grave143_pal[G206(i)].colors,cull_ok);
#endif
#ifdef RT_FPS
    m_cels++;
#endif
    rt127[3]++;rt127[4]++;rt135[2]++;S255(rt143[1]++);rt143[(r->bpp&0xff)==4?4:5]++;
  }
#ifdef RT216_RANGE
  }
#endif
  if(rt127[4]>rt127[5])rt127[5]=rt127[4];
}

#ifdef STAGE168_CROP_OFFSET
/* v168: strips of a plane drawn behind later planes stop where those planes
   cover them solidly to the bottom of the plane. The K168 tables hold, per
   covering plane and strip start column, the first plane row from which every
   column of a strip-wide window is covered down to the plane's bottom. */
volatile u32 rt168_crop[8]={0x4b313638};
#define S168_MAX 128
#define S168_TARGETS 2
typedef struct {CCB *cel;s16 x,y,h;u16 pad;} Stage168Strip;
typedef struct {int T,HT,nq,Q[3],len[3],first,count,last[3],lastok;u32 gen;const u8 *wm[3];} Stage168Target;
static struct {const u8 *bank;int nt,n;Stage168Target t[S168_TARGETS];Stage168Strip s[S168_MAX];} s168;
static void stage168_prepare(void)
{
  const u8 *k=t8_blob+STAGE168_CROP_OFFSET;const u16 *t;int q,i,n;
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  if(((const u32*)k)[0]!=0x4b313638u || ((const u32*)k)[1]>S168_TARGETS)rt_fatal("v168 crop tables");
  s168.nt=((const u32*)k)[1];t=(const u16*)(k+8);s168.n=0;
  for(n=0;n<s168.nt;n++,t+=4+4*t[3]){
    Stage168Target *g=&s168.t[n];
    g->T=t[0];g->HT=t[2];g->nq=t[3];if(g->nq>3)rt_fatal("v168 crop covers");
    for(q=0;q<g->nq;q++){const u16 *e=t+4+4*q;g->Q[q]=e[0];g->len[q]=e[1];g->wm[q]=t8_blob+(((u32)e[2]<<16)|e[3]);}
    g->first=s168.n;g->lastok=-1;
    for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==g->T){
      Stage168Strip *st;if(s168.n==S168_MAX)rt_fatal("v168 crop strips");
      st=&s168.s[s168.n++];st->cel=&grave143_cels[i].cel;st->x=cells[i].x;st->y=cells[i].y;st->h=cells[i].h;
    }
    g->count=s168.n-g->first;
  }
  s168.bank=t8_blob;
}
static void stage168_crop(const Grave135Prim *p)
{
  int q,c0[3],ok=1,n;Stage168Strip *st;Stage168Target *g;
#ifdef RT168_NOCROP
  return;
#endif
  if(s168.bank!=t8_blob)stage168_prepare();
  for(n=0,g=s168.t;n<s168.nt && g->T!=p->plane;n++,g++);
  if(n==s168.nt)return;
  for(q=0;q<g->nq;q++){
    const Grave135Prim *qp=&grave135_prims[p->stamp&1][g->Q[q]-1];
    if(qp->stamp!=p->stamp){ok=0;rt168_crop[5]++;}
    else if(qp->worldy!=p->worldy){ok=0;rt168_crop[6]++;}
    c0[q]=grave127_x[g->T-1]-p->worldx-(grave127_x[g->Q[q]-1]-qp->worldx);
  }
  /* The strips keep their last crop: redo it only when a plane moved
     or a strip CEL was rebuilt. */
  if(g->gen==s168_gen && ok==g->lastok){
    for(q=0;q<g->nq && c0[q]==g->last[q];q++);
    if(q==g->nq){rt168_crop[2]++;return;}
  }
  g->lastok=ok;g->gen=s168_gen;for(q=0;q<g->nq;q++)g->last[q]=c0[q];
  rt168_crop[1]++;
  for(n=g->count,st=s168.s+g->first;n--;st++){
    CCB *c=st->cel;int crop=g->HT,rows,v;
    if(ok)for(q=0;q<g->nq;q++){v=c0[q]+st->x;if((unsigned)v<(unsigned)g->len[q] && g->wm[q][v]<crop)crop=g->wm[q][v];}
    rows=crop-st->y;if(rows>st->h)rows=st->h;
    if(rows<=0)c->ccb_Flags|=CCB_SKIP;
    else{c->ccb_Flags&=~CCB_SKIP;c->ccb_PRE0=(c->ccb_PRE0&~(0x3ffu<<6))|((u32)(rows-1)<<6);}
  }
}
#endif

#ifdef RT213_CROP
#include "rt_k213.inc"
#endif
#include "rt_bg150_draw.inc"
#ifdef RT138_FADE_BENCH
/* Synthetic scenery-only fade workload, excluded from playable builds. */
static void grave138_force_fades(void)
{
  static u16 sources[GRAVE127_PALS][64];static int initialized;
  const u32 *head;int pi,j,level;
  if(!t8_blob)return;head=(const u32*)(t8_blob+GRAVE135_OFFSET);
  if(!initialized){
    for(pi=0;pi<GRAVE127_PALS;pi++)for(j=0;j<64;j++){
      u16 rgb=((const u16*)(t8_blob+head[5]+128*pi))[j];
      sources[pi][j]=rgb==1?0x8000:(u16)(((rgb>>10)&31)|(rgb&0x3e0)|((rgb&31)<<10)|(j?0x8000:0));
    }
    initialized=1;
  }
  level=8+8*((rt63_bench[2]/12)%15);
  for(pi=0;pi<GRAVE127_PALS;pi++){
    Clut *cl=find_clut(grave127_palette[pi].id);if(!cl || !cl->used)continue;
    cl->fsrc=sources[pi];cl->flevel=level;cl->ver=++clut_ver;
  }
  rt138_fades[3]++;rt138_fades[4]=level;
}
#endif
