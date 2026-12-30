/* Packed blood. Shared palettes stay immutable while referenced. */
#ifdef RT55_TWO_BIT
#define B54_COLORS 4
#define B54_BITS BLOOD55_BITS
#if BLOOD55_BITS == 2
/* Hardware loads at least eight PLUT entries, even for a two-bit CEL. */
#define B54_PLUT 8
#define B54_PRE PRE0_BPP_2
#else
#define B54_PLUT 16
#define B54_PRE PRE0_BPP_4
#endif
#else
#define B54_COLORS 16
#define B54_PLUT 16
#define B54_BITS 4
#define B54_PRE PRE0_BPP_4
#endif
#define B54_PALETTES 8
static CCB blood54_nodes[BLOOD39_POOL];
static u16 blood54_private[BLOOD39_POOL][B54_PLUT];
static u8 blood54_nodepal[BLOOD39_POOL]; /* zero=private, otherwise cache index+1 */
static struct { u32 version; u16 clut,refs; int valid; u16 colors[B54_PLUT]; } blood54_cache[B54_PALETTES];
static int blood54_last;

static void blood54_release(int slot)
{
  int p=blood54_nodepal[slot]-1;
  if(p>=0) { blood54_cache[p].refs--;blood54_nodepal[slot]=0;rt54_blood[8]++; }
}
/* v164: count owned slots so the common no-blood case skips the 64-entry scan */
static int blood54_owned;
#ifdef RT166_BLOOD
/* v166: a bit per owned slot, so the clear visits only live drops */
static u32 blood166_live[BLOOD39_POOL/32];
#endif
static void blood54_clear(u_long *ot,int n)
{
  int i;
#ifndef RT54_CHECK
  if(!blood54_owned)return;
#endif
#if defined(RT166_BLOOD) && !defined(RT54_CHECK)
  {
    int w;
    for(w=0;w<BLOOD39_POOL/32;w++){
      u32 bits=blood166_live[w];
      for(i=w*32;bits;bits>>=1,i++)if(bits&1)
        if((u32)blood39_owner[i]-(u32)ot<(u32)n*sizeof(*ot))
          {blood54_release(i);blood39_owner[i]=0;blood166_live[w]&=~(1u<<(i&31));if(blood54_owned)blood54_owned--;}
    }
  }
#else
  for(i=0;i<BLOOD39_POOL;i++)
    if(blood39_owner[i] && (u32)blood39_owner[i]-(u32)ot<(u32)n*sizeof(*ot))
      {blood54_release(i);blood39_owner[i]=0;if(blood54_owned)blood54_owned--;}
#endif
}
static void blood54_colors(u16 *colors,Clut *pal)
{
  int i;colors[0]=0;
  for(i=1;i<B54_COLORS;i++) {
#ifdef RT55_TWO_BIT
    u16 pc=CLUT_C(pal,blood55_reps[i]),c=0;
#else
    u16 pc=CLUT_C(pal,i),c=0;
#endif
    if(pc){c=psx2rgb(pc)&0x7fff;if(!c)c=1;}
    colors[i]=c;
  }
  for(i=B54_COLORS;i<B54_PLUT;i++)colors[i]=0;
}
static u16 *blood54_palette(int slot,u_short clut,Clut *pal)
{
  int p=blood54_last,i,free=-1;
#ifndef RT54_PRIVATE_PALETTES
  if(pal->ver && !pal->fsrc) {
    if(blood54_cache[p].valid && blood54_cache[p].clut==clut && blood54_cache[p].version==pal->ver)goto hit;
    for(i=0;i<B54_PALETTES;i++) {
      if(blood54_cache[i].valid && blood54_cache[i].clut==clut && blood54_cache[i].version==pal->ver){p=i;goto hit;}
      if(free<0 && !blood54_cache[i].refs)free=i;
    }
    if(free>=0) {
      p=free;blood54_colors(blood54_cache[p].colors,pal);
      blood54_cache[p].clut=clut;blood54_cache[p].version=pal->ver;blood54_cache[p].valid=1;
      rt54_blood[5]++;rt41_stats[5]++;
      goto retain;
    }
  }
#endif
  blood54_colors(blood54_private[slot],pal);rt54_blood[6]++;rt41_stats[5]++;
  return blood54_private[slot];
#ifndef RT54_PRIVATE_PALETTES
hit:
  rt54_blood[4]++;rt41_stats[6]++;
retain:
  blood54_last=p;blood54_cache[p].refs++;blood54_nodepal[slot]=(u8)(p+1);rt54_blood[7]++;
  if(blood54_cache[p].refs>rt54_blood[14])rt54_blood[14]=blood54_cache[p].refs;
  return blood54_cache[p].colors;
#endif
}
static int blood54_lookup(u32 key)
{
  int index;
  if(key<BLOOD54_FIRST || key>BLOOD54_LAST || (key&3))return -1;
  index=blood54_index[(key-BLOOD54_FIRST)>>2];return index==255?-1:index;
}

#ifdef RT54_CHECK
#define blood39_frames blood54_reference_frames
#define blood39_words blood54_reference_words
#define blood41_sources blood54_reference_sources
#include "native_blood39.h"
#undef blood39_frames
#undef blood39_words
#undef blood41_sources
static void blood54_assert(int good)
{
  if(!good){rt54_blood[11]++;rt_fatal("blood54 reference or lifetime failure");}
  rt54_blood[12]++;
}
static u32 blood54_bits(const u8 *data,int *bit,int n)
{
  u32 v=0;while(n--){v=(v<<1)|((data[*bit>>3]>>(7-(*bit&7)))&1);(*bit)++;}return v;
}
static int blood54_decode(const u8 *data,int off,int w,int bpp,u8 *row)
{
  int x=0,bit=(off+1)*8;
  memset(row,0,128);
  while(x<w) {
    int kind=(int)blood54_bits(data,&bit,2),n,v=0;
    if(!kind)break;
    n=(int)blood54_bits(data,&bit,6)+1;blood54_assert(x+n<=w);
    if(kind==3)v=(int)blood54_bits(data,&bit,bpp);
    while(n--){row[x++]=(u8)(kind==1?blood54_bits(data,&bit,bpp):kind==2?0:v);}
  }
  blood54_assert(bit<=8*(off+(data[off]+2)*4));
  return off+(data[off]+2)*4;
}
static void blood54_selftest(void)
{
  static int done;
  static u8 row4[128],row6[128];
  static u16 colors[32];
  static Clut pal;
  static u_long fake[4];
  static u16 saved[B54_PLUT];
  int i,j,k,off4,off6;u16 *old,*changed;
  if(done)return;done=1;
  for(i=0;i<55;i++) {
    blood54_assert(blood39_frames[i].key==blood54_reference_frames[i].key && blood39_frames[i].w==blood54_reference_frames[i].w && blood39_frames[i].h==blood54_reference_frames[i].h);
    blood54_assert(blood54_lookup(blood39_frames[i].key)==i);
    off4=blood39_frames[i].offset;off6=blood54_reference_frames[i].offset;
    for(j=0;j<blood39_frames[i].h;j++) {
      off4=blood54_decode((const u8*)blood39_words,off4,blood39_frames[i].w,B54_BITS,row4);
      off6=blood54_decode((const u8*)blood54_reference_words,off6,blood39_frames[i].w,6,row6);
#ifdef RT55_TWO_BIT
      for(k=0;k<blood39_frames[i].w;k++) {
        blood54_assert((row4[k]==0)==(row6[k]==0));
        blood54_assert(row6[k]<15);row6[k]=blood55_map[row6[k]];
      }
#endif
      blood54_assert(!memcmp(row4,row6,blood39_frames[i].w));
    }
    blood54_assert(off4==(i==54?sizeof(blood39_words):blood39_frames[i+1].offset));rt54_blood[9]++;
  }
  for(i=0;i<=1024;i++) {
    int found=-1;
    for(j=0;j<55;j++)if(blood39_frames[j].key==(u32)i)found=j;
    blood54_assert(blood54_lookup((u32)i)==found);
  }
  memset(&pal,0,sizeof(pal));pal.c=colors;pal.n=32;pal.ver=1;
  for(i=0;i<32;i++)colors[i]=(u16)(i*231+1);
  old=blood54_palette(0,17,&pal);memcpy(saved,old,sizeof(saved));blood39_owner[0]=fake;
  blood54_assert(blood54_palette(1,17,&pal)==old);blood39_owner[1]=fake+1;
#ifdef RT55_TWO_BIT
  colors[blood55_reps[1]]^=0x7fff;
#else
  colors[1]^=0x7fff;
#endif
  pal.ver++;changed=blood54_palette(2,17,&pal);blood39_owner[2]=fake+2;
  blood54_assert(changed!=old && !memcmp(saved,old,sizeof(saved)) && changed[1]!=old[1]);
  blood54_clear(fake,1);blood54_assert(!blood39_owner[0] && blood39_owner[1] && blood54_cache[blood54_nodepal[1]-1].refs==1);
  blood54_clear(fake+1,2);blood54_assert(!blood39_owner[1] && !blood39_owner[2]);
  for(i=0;i<B54_PALETTES;i++){pal.ver++;blood54_palette(i,(u_short)(100+i),&pal);blood39_owner[i]=fake;}
  pal.ver++;changed=blood54_palette(8,333,&pal);blood39_owner[8]=fake;
  blood54_assert(changed==blood54_private[8] && !blood54_nodepal[8]);
  pal.fsrc=colors;pal.flevel=128;changed=blood54_palette(9,333,&pal);blood39_owner[9]=fake;
  blood54_assert(changed==blood54_private[9] && !blood54_nodepal[9]);
  blood54_clear(fake,4);
  for(i=0;i<B54_PALETTES;i++)blood54_assert(!blood54_cache[i].refs);
  pal.fsrc=0;pal.ver=0;blood54_assert(blood54_palette(0,333,&pal)==blood54_private[0]);
  memset(blood54_cache,0,sizeof(blood54_cache));memset(blood54_nodepal,0,sizeof(blood54_nodepal));blood54_last=0;
  for(i=4;i<=8;i++)rt54_blood[i]=0;rt54_blood[14]=0;rt41_stats[5]=rt41_stats[6]=0;
}
static void blood54_check_live(CCB *c,int x,int y,int sx,int sy,int flip,int w,int h,Clut *pal)
{
  static CCB reference;
  static u16 colors[B54_PLUT];
  int x0=(flip&1)?x+sx:x,x1=(flip&1)?x:x+sx,y0=(flip&2)?y+sy:y,y2=(flip&2)?y:y+sy;
  place_ccb(&reference,x0,y0,x1,y0,x0,y2,w,h);blood54_colors(colors,pal);
  blood54_assert(c->ccb_PRE0==(((u32)(h-1)<<6)|B54_PRE) && (c->ccb_Flags&CCB_PACKED) && !(c->ccb_Flags&CCB_PLUTA_MASK));
  blood54_assert(c->ccb_XPos==reference.ccb_XPos && c->ccb_YPos==reference.ccb_YPos &&
    c->ccb_HDX==reference.ccb_HDX && c->ccb_HDY==reference.ccb_HDY && c->ccb_VDX==reference.ccb_VDX && c->ccb_VDY==reference.ccb_VDY &&
    c->ccb_HDDX==reference.ccb_HDDX && c->ccb_HDDY==reference.ccb_HDDY && !memcmp(c->ccb_PLUTPtr,colors,sizeof(colors)));
  rt54_blood[10]++;
}
#endif

static int blood54_draw(u_long *ot,u32 key,int x,int y,int sx,int sy,int flip,int w,int h,int clut)
{
  CCB *c;Clut *pal;int frame,slot,i,x0,x1,y0,y2;
#ifdef RT54_CHECK
  blood54_selftest();
#endif
  rt54_blood[3]++;frame=blood54_lookup(key);
  if(frame<0 || blood39_frames[frame].w!=w || blood39_frames[frame].h!=h){rt54_blood[13]++;return 0;}
#ifdef RT90_BLOOD
  if(sx>0 && sy>0 && rt66_outside(x,y,sx,sy))return 1;
#endif
#ifdef RT166_BLOOD
  /* CLUT slots never move once used, so the drop's palette is remembered */
  {
    static u_short last_clut=0xffff;static Clut *last_pal;
    if(clut!=last_clut || !last_pal || !last_pal->used){last_pal=find_clut((u_short)clut);last_clut=(u_short)clut;}
    pal=last_pal;
  }
  if(!pal)return 0;
#else
  pal=find_clut((u_short)clut);if(!pal)return 0;
#endif
  slot=blood39_cursor;for(i=0;i<BLOOD39_POOL && blood39_owner[slot];i++)slot=(slot+1)&(BLOOD39_POOL-1);
  if(i==BLOOD39_POOL)return 0;
  blood39_owner[slot]=ot;blood39_cursor=(slot+1)&(BLOOD39_POOL-1);blood54_owned++;
#ifdef RT166_BLOOD
  blood166_live[slot>>5]|=1u<<(slot&31);
#endif
  c=&blood54_nodes[slot];c->ccb_Flags=CEL_FLAGS;c->ccb_NextPtr=0;
  c->ccb_SourcePtr=(CelData*)((const u8*)blood39_words+blood39_frames[frame].offset);
  c->ccb_PLUTPtr=blood54_palette(slot,(u_short)clut,pal);
  c->ccb_PRE0=((u32)(h-1)<<6)|B54_PRE;c->ccb_PRE1=(u32)(w-1)|PRE1_TLLSB_PDC0;c->ccb_PIXC=PIXC_OPAQUE;
  x0=(flip&1)?x+sx:x;x1=(flip&1)?x:x+sx;y0=(flip&2)?y+sy:y;y2=(flip&2)?y:y+sy;
#ifdef RT90_BLOOD
  if(sx==w && sy==h) {
    c->ccb_XPos=x0*65536;c->ccb_YPos=y0*65536;
    c->ccb_HDX=(flip&1)?-(1<<20):1<<20;c->ccb_HDY=0;
    c->ccb_VDX=0;c->ccb_VDY=(flip&2)?-(1<<16):1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
  } else place_ccb(c,x0,y0,x1,y0,x0,y2,w,h);
#else
  place_ccb(c,x0,y0,x1,y0,x0,y2,w,h);
#endif
#ifdef RT54_CHECK
  blood54_check_live(c,x,y,sx,sy,flip,w,h,pal);
#endif
#ifdef RT209_BLOODSTAT
  /* [1] drops [2] plain 1:1 [3] shrunk [4] enlarged (either way) [5] mixed [6] src px [7] dest px
     [8] dest rows [9] src rows [10] partly off screen [11] fully off screen [12] max sx [13] max sy [14] max w [15] max h */
  { extern volatile u32 rt209b[16]; int ax=sx<0?-sx:sx, ay=sy<0?-sy:sy;
    rt209b[1]++; rt209b[6]+=w*h; rt209b[7]+=ax*ay; rt209b[8]+=ay; rt209b[9]+=h;
    if(ax==w&&ay==h)rt209b[2]++; else if(ax<=w&&ay<=h)rt209b[3]++; else if(ax>=w&&ay>=h)rt209b[4]++; else rt209b[5]++;
    if(x+ax<=0||x>=320||y+ay<=0||y>=240)rt209b[11]++; else if(x<0||y<0||x+ax>320||y+ay>240)rt209b[10]++;
    if((u32)ax>rt209b[12])rt209b[12]=ax; if((u32)ay>rt209b[13])rt209b[13]=ay; if((u32)w>rt209b[14])rt209b[14]=w; if((u32)h>rt209b[15])rt209b[15]=h; }
#endif
  queue_cel(ot,c);return 1;
}
#ifdef RT209_BLOODSTAT
volatile u32 rt209b[16]={0x42323039,0};
#endif

#ifdef RT210_BLOOD
/* v210: the common drop (unscaled, a shared palette) on a short path. Each ordering table has
   its own pool, reset in one step when the table is cleared for its next list; the shared
   palettes carry the generation of the last list that used them instead of reference counts, and
   are reused only once no list still in either table uses them. Anything else (scaled drops,
   private palettes, a full pool) goes to blood54_draw, unchanged. */
#define B210_PARTS 2
#define B210_N 32
static CCB b210_ccb[B210_PARTS][B210_N];
static struct { u_long *base; u32 bytes; int used; u32 gen; } b210_part[B210_PARTS];
static struct { u32 version; u16 clut,valid; u32 gen; u16 colors[B54_PLUT]; } b210_pal[B54_PALETTES];
static u32 b210_gen; static int b210_lastpal, b210_ready;
/* v210b: per animation frame, what a drop's cel needs; and the part the current list uses */
typedef struct { const void *src; u32 pre0,pre1,wh; } B210F;
static B210F b210_f[sizeof(blood39_frames)/sizeof(blood39_frames[0])];
static int b210_now=-1;
static u16 b210_lclut=0xffff; static Clut *b210_lpal; static u32 b210_lver; static int b210_lk=-1;
/* [1] short-path drops [2] palette fills [3] palettes full [4] pool full [5] pool taken from another table [6] table unknown [7] other */
volatile u32 rt210[8]={0x42323130,0};
static void blood210_clear(u_long *ot,int n)
{
  int k,p=-1; u32 old=0xffffffffu;
  if(!b210_ready){
    for(p=0;p<B210_PARTS;p++)for(k=0;k<B210_N;k++){CCB *c=&b210_ccb[p][k];
      memset(c,0,sizeof(*c));c->ccb_PIXC=PIXC_OPAQUE;}
    for(k=0;k<(int)(sizeof(b210_f)/sizeof(b210_f[0]));k++){int w=blood39_frames[k].w,h=blood39_frames[k].h;
      b210_f[k].src=(const u8*)blood39_words+blood39_frames[k].offset;b210_f[k].pre0=((u32)(h-1)<<6)|B54_PRE;
      b210_f[k].pre1=(u32)(w-1)|PRE1_TLLSB_PDC0;b210_f[k].wh=((u32)w<<16)|(u32)h;}
    b210_ready=1;p=-1;
  }
  b210_gen++;
  for(k=0;k<B210_PARTS;k++)if(b210_part[k].base==ot){p=k;break;}
  if(p<0){
    for(k=0;k<B210_PARTS;k++)if(b210_part[k].gen<old){old=b210_part[k].gen;p=k;}
    if(b210_part[p].base && b210_part[p].used)rt210[5]++;
    b210_part[p].base=ot;
  }
  b210_part[p].bytes=(u32)n*sizeof(*ot);b210_part[p].used=0;b210_part[p].gen=b210_gen;
  b210_now=p;
}
static int blood210_draw(u_long *ot,u32 key,int x,int y,int sx,int sy,int flip,int w,int h,int clut)
{
  int frame,p,k;CCB *c;Clut *pal;
  frame=blood54_lookup(key);
  if(frame<0 || sx!=w || sy!=h || blood39_frames[frame].w!=w || blood39_frames[frame].h!=h){rt210[7]++;goto old;}
#ifdef RT90_BLOOD
  if(rt66_outside(x,y,sx,sy))return 1;
#endif
  if((u32)ot-(u32)b210_part[0].base<b210_part[0].bytes)p=0;
  else if((u32)ot-(u32)b210_part[1].base<b210_part[1].bytes)p=1;
  else {rt210[6]++;goto old;}
  if(b210_part[p].used>=B210_N){rt210[4]++;goto old;}
  {
    static u_short last_clut=0xffff;static Clut *last_pal;
    if(clut!=last_clut || !last_pal || !last_pal->used){last_pal=find_clut((u_short)clut);last_clut=(u_short)clut;}
    pal=last_pal;
  }
  if(!pal || !pal->ver || pal->fsrc){rt210[7]++;goto old;}
  k=b210_lastpal;
  if(!(b210_pal[k].valid && b210_pal[k].clut==(u16)clut && b210_pal[k].version==pal->ver)){
    for(k=0;k<B54_PALETTES;k++)if(b210_pal[k].valid && b210_pal[k].clut==(u16)clut && b210_pal[k].version==pal->ver)break;
    if(k==B54_PALETTES){
      for(k=0;k<B54_PALETTES;k++)if(!b210_pal[k].valid || (b210_pal[k].gen!=b210_part[0].gen && b210_pal[k].gen!=b210_part[1].gen))break;
      if(k==B54_PALETTES){rt210[3]++;goto old;}
      blood54_colors(b210_pal[k].colors,pal);b210_pal[k].clut=(u16)clut;b210_pal[k].version=pal->ver;b210_pal[k].valid=1;rt210[2]++;
    }
    b210_lastpal=k;
  }
  b210_pal[k].gen=b210_part[p].gen;
  c=&b210_ccb[p][b210_part[p].used++];
  c->ccb_Flags=CEL_FLAGS;
  c->ccb_SourcePtr=(CelData*)((const u8*)blood39_words+blood39_frames[frame].offset);
  c->ccb_PLUTPtr=b210_pal[k].colors;
  c->ccb_PRE0=((u32)(h-1)<<6)|B54_PRE;c->ccb_PRE1=(u32)(w-1)|PRE1_TLLSB_PDC0;
  if(flip&1){c->ccb_XPos=(x+w)<<16;c->ccb_HDX=-(1<<20);}else{c->ccb_XPos=x<<16;c->ccb_HDX=1<<20;}
  if(flip&2){c->ccb_YPos=(y+h)<<16;c->ccb_VDY=-(1<<16);}else{c->ccb_YPos=y<<16;c->ccb_VDY=1<<16;}
  rt54_blood[3]++;rt210[1]++;
  queue_cel(ot,c);return 1;
old:
  return blood54_draw(ot,key,x,y,sx,sy,flip,w,h,clut);
}
/* v210b: the object drawer's own call for a plain drop: five words in registers and on the
   stack (xy = x<<16|y, cf = clut|flip<<16, wh = w<<16|h). 0: not handled here, the caller goes on
   to rt_blood39 (the path above). */
static int b210_palette(u16 clut)
{
  Clut *pal; int k;
  pal=find_clut(clut);
  if(!pal || !pal->ver || pal->fsrc)return -1;
  for(k=0;k<B54_PALETTES;k++)if(b210_pal[k].valid && b210_pal[k].clut==clut && b210_pal[k].version==pal->ver)break;
  if(k==B54_PALETTES){
    for(k=0;k<B54_PALETTES;k++)if(!b210_pal[k].valid || (b210_pal[k].gen!=b210_part[0].gen && b210_pal[k].gen!=b210_part[1].gen))break;
    if(k==B54_PALETTES){rt210[3]++;return -1;}
    blood54_colors(b210_pal[k].colors,pal);b210_pal[k].clut=clut;b210_pal[k].version=pal->ver;b210_pal[k].valid=1;rt210[2]++;
  }
  b210_lclut=clut;b210_lpal=pal;b210_lver=pal->ver;b210_lk=k;b210_lastpal=k;
  return k;
}
int rt210_blood(u_long *ot,u32 key,u32 xy,u32 cf,u32 wh)
{
  const B210F *f;CCB *c;int x,y,k,p;u32 i;
  rt54_blood[1]++;
  { extern int rt209_noblood; if(rt209_noblood) return 1; }   /* v209, v248: the settings: no blood */
  i=key-BLOOD54_FIRST;
  if(i>BLOOD54_LAST-BLOOD54_FIRST || (i&3) || (k=blood54_index[i>>2])==255)return 0;
  f=&b210_f[k];
  if(f->wh!=wh)return 0;              /* (also before the first list: all 0) */
  x=(s32)xy>>16;y=(s32)(xy<<16)>>16;
  if(x+(int)(wh>>16)<0 || x>319 || y+(int)(wh&0xffff)<0 || y>239)return 1;
  p=b210_now;
  if(p<0 || (u32)ot-(u32)b210_part[p].base>=b210_part[p].bytes || b210_part[p].used>=B210_N)return 0;
  k=b210_lk;
  if((u16)cf!=b210_lclut || k<0 || !b210_lpal->used || b210_lpal->ver!=b210_lver){k=b210_palette((u16)cf);if(k<0)return 0;}
  b210_pal[k].gen=b210_part[p].gen;
  c=&b210_ccb[p][b210_part[p].used++];
  c->ccb_Flags=CEL_FLAGS;c->ccb_SourcePtr=(CelData*)f->src;c->ccb_PLUTPtr=b210_pal[k].colors;
  c->ccb_PRE0=f->pre0;c->ccb_PRE1=f->pre1;
  if(cf&0x10000){c->ccb_XPos=(x+(int)(wh>>16))<<16;c->ccb_HDX=-(1<<20);}else{c->ccb_XPos=x<<16;c->ccb_HDX=1<<20;}
  if(cf&0x20000){c->ccb_YPos=(y+(int)(wh&0xffff))<<16;c->ccb_VDY=-(1<<16);}else{c->ccb_YPos=y<<16;c->ccb_VDY=1<<16;}
  queue_cel(ot,c);return 1;
}
#endif
