/* Control-panel pixels are prebuilt; palettes retain live colors and STP. */
/* magic, panels, CELs, palette builds/hits, name loads, failures, checks,
   pixels checked, peak nodes, preparation clock, asset masks low/high,
   mirrored CELs, semitransparent CELs, zero-size submissions */
volatile u32 rt45_hud[16]={0x56343548,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT45_TIMING
u32 rt_hud45_clock(void) { return m_now(); }
#endif
#ifdef RT45_NATIVE_HUD
#ifdef RT164_MONO_TEXT
#include "native_hud164_data.h"
/* names (29..46), the HITS/DAMAGE labels (47, 48) and DANGER (49) are 1-bit text */
#define HUD164_MONO(asset) ((asset)>=HUD45_NAMES && (asset)<HUD45_EXTRAS+3)
static int hud164_mask(int asset)
{
  return asset<HUD45_EXTRAS?TEXT164_NAMES+asset-HUD45_NAMES:TEXT164_LABELS+asset-HUD45_EXTRAS;
}
#else
#include "native_hud45_data.h"
#endif
/* v253: the bars are one texel wide and a bar is W pixels: HDX=W<<20. Until v252 a part-full bar's step was the
   divided one, rounded down, and lost its last pixel: on player 2's side that is the fixed outer end, a red column. */
static void hud151_place(CCB *c,int asset,int x,int y,int W,int H,int flip)
{
  const Hud45Asset *a=&hud45_assets[asset];
#ifdef RT151_TINY_BARS
  if(asset==27 || asset==28){
    int sw=asset==27?132:38,sh=asset==27?7:3;
    c->ccb_XPos=(x+(flip?W:0))*65536;c->ccb_YPos=y*65536;
    c->ccb_HDX=(flip?-W:W)*1048576;
    c->ccb_HDY=c->ccb_VDX=c->ccb_HDDX=c->ccb_HDDY=0;
    c->ccb_VDY=H==sh?H*65536:fdiv(H*65536,sh)*sh;
    return;
  }
#endif
  place_ccb(c,x+(flip?W:0),y,x+(flip?0:W),y,x+(flip?W:0),y+H,a->w,a->h);
}
#ifdef RT156_POOLS
#define HUD45_POOL 16   /* v184: 4 measured at most (round, winner and finisher text); made once at startup and kept */
#else
#define HUD45_POOL 64
#endif
#ifdef RT156_POOLS
typedef struct {CCB nodes[HUD45_POOL];u16 palettes[HUD45_POOL][32];} Hud156Fallback;
static Hud156Fallback *hud156_fallback;
#define hud45_nodes (hud156_fallback->nodes)
#define hud45_palettes (hud156_fallback->palettes)
#else
static CCB hud45_nodes[HUD45_POOL];
static u16 hud45_palettes[HUD45_POOL][32];
#endif
static u_long *hud45_owner[HUD45_POOL];
static int hud45_cursor,hud45_owned,hud45_names[2];
#ifdef RT156_POOLS
void hud184_prealloc(void){if(!hud156_fallback){hud156_fallback=(Hud156Fallback*)rt156_alloc(sizeof(*hud156_fallback));rt156[9]++;}}
static void hud156_collect(void)
{
  /* v184: kept (it was taken and given back every round, which split the heap) */
}
#endif

/* v207 option (visual change): the HUD pieces the game draws half-transparent (the health-bar
   backing) drawn solid: a see-through CEL reads the framebuffer and costs about twice as much */
#ifdef RT207_HUD_OPAQUE
#define HUD207_PIXC(semi) ((void)(semi),PIXC_OPAQUE)
#else
#define HUD207_PIXC(semi) ((semi)?PIXC_STP_AVG:PIXC_OPAQUE)
#endif
typedef struct { u32 version; u16 clut,semi,valid,colors[32]; } Hud45Cache;
#ifdef RT244_HEAP
static Hud45Cache *hud45_cache;
#else
static Hud45Cache hud45_cache[HUD45_ASSETS];
#endif
static void hud45_clear(u_long *ot,int n)
{
  int i;
  if(!hud45_owned)return;
  for(i=0;i<HUD45_POOL;i++)
    if(hud45_owner[i] && (u32)hud45_owner[i]-(u32)ot<(u32)n*sizeof(*ot))
      { hud45_owner[i]=0; hud45_owned--; }
}
void rt_hud45_name(int player,int character)
{
  hud45_names[player]=character>=0 && character<18 ? character : 0;
  S255(rt45_hud[5]++);
}
int rt_hud45_name_asset(int player) { return HUD45_NAMES+hud45_names[player]; }
static u16 hud45_color(Clut *pal,int index,int semi)
{
  u16 pc=CLUT_C(pal,index),color;
  if(!pc) return 0;
  color=psx2rgb(pc); if(!(color&0x7fff)) color|=1;
  if(!semi) color&=0x7fff;
  return color;
}
#ifdef RT45_CHECK_HUD
static void hud45_check(int asset,int tp,Clut *pal,const u16 *colors,int semi)
{
  const Hud45Asset *a=&hud45_assets[asset];
  const u8 *pixels=(const u8*)hud45_words+a->offset,*src;
  const u16 *rowmap=0;
  static u8 decoded[68*7];
  int stride,x,y,lu=0,lv=0;
  if(asset<HUD45_NAMES || asset>=HUD45_EXTRAS)
    {
      TMemo *m=tm_get(tp,a->u,a->v,a->w,a->h);
      if(!m || !m->src || m->kind!=V_RAW) { S255(rt45_hud[6]++); rt_fatal("HUD original page unavailable"); }
      src=m->src; rowmap=m->rowmap; stride=m->w*2; lu=m->lu; lv=m->lv;
    }
  else
    {
      extern const u8 *name_anim_imgs[];
      extern u8 *rt_unbetter(u8 *,u8 *,int);
      const u8 *original=name_anim_imgs[asset-HUD45_NAMES];
      int n=(original[0] | original[1]<<8 | original[2]<<16)-4;
      n=n+n/3-(original[3]>>6); stride=(a->w+3)&~3;
      if(rt_unbetter((u8*)original+4,decoded,n)-decoded!=stride*a->h)
        { S255(rt45_hud[6]++); rt_fatal("HUD original name extent mismatch"); }
      src=decoded;
    }
#ifdef RT164_MONO_TEXT
  if(HUD164_MONO(asset))
    {
      int mask=hud164_mask(asset);
      for(y=-1;y<=a->h;y++) for(x=-1;x<=a->w;x++)
        text164_verify(mask,x,y,(x>=0 && y>=0 && x<a->w && y<a->h)?VROW(rowmap,src,lv+y,stride)[lu+x]:0);
      (void)pixels;(void)colors;(void)semi;(void)pal;
      S255(rt45_hud[7]++); S255(rt45_hud[8]+=a->w*a->h);
      return;
    }
#endif
  for(y=0;y<a->h;y++) for(x=0;x<a->w;x++)
    {
      int ix=VROW(rowmap,src,lv+y,stride)[lu+x],slot=coded143_index(pixels,a->bpp,a->w,x,y);
      u16 pc,expected=0;
#ifdef HUD164_FOUR_BIT
      /* 4-bit HUD art draws each source index with its kept index (merge map) */
      ix=HUD164_Q(asset,ix);
#endif
      pc=CLUT_C(pal,ix);
      if(pc) { expected=psx2rgb(pc); if(!(expected&0x7fff)) expected|=1; if(!semi) expected&=0x7fff; }
      if(slot>31 || a->rep[slot]!=ix || colors[slot]!=expected)
        { S255(rt45_hud[6]++); rt_fatal("HUD original pixel/palette mismatch"); }
    }
  S255(rt45_hud[7]++); S255(rt45_hud[8]+=a->w*a->h);
}
#endif
static const u16 *hud45_plut(int asset,int tp,int clut,int semi)
{
  const Hud45Asset *a=&hud45_assets[asset];
  Clut *pal=find_clut((u_short)clut);
  int i;
  if(!pal || CLUT_C(pal,0)) { S255(rt45_hud[6]++); rt_fatal("HUD palette unavailable or invalid transparency"); }
  if(hud45_cache[asset].valid && hud45_cache[asset].version==pal->ver &&
     hud45_cache[asset].clut==clut && hud45_cache[asset].semi==semi)
    { S255(rt45_hud[4]++); return hud45_cache[asset].colors; }
  hud45_cache[asset].colors[0]=0;
  for(i=1;i<32;i++) hud45_cache[asset].colors[i]=a->rep[i] ? hud45_color(pal,a->rep[i],semi) : 0;
#ifdef RT45_CHECK_HUD
  hud45_check(asset,tp,pal,hud45_cache[asset].colors,semi);
#endif
  hud45_cache[asset].valid=1; hud45_cache[asset].version=pal->ver;
  hud45_cache[asset].clut=(u16)clut; hud45_cache[asset].semi=(u16)semi; S255(rt45_hud[3]++);
  return hud45_cache[asset].colors;
}
#ifdef RT164_MONO_TEXT
/* Fallback-pool 1-bit text: face first, shadow second (drawn underneath). */
static void hud164_draw(u_long *ot,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
{
  const Hud45Asset *a=&hud45_assets[asset];
  int mask=hud164_mask(asset),pass,slot=hud45_cursor,i;
  const Text164Mask *m=&text164_masks[mask];
  const Text164Group *g=&text164_groups[m->group];
  Clut *pal=find_clut((u_short)clut);
  CCB *c;u16 color;
  if(!pal || CLUT_C(pal,0)) { S255(rt45_hud[6]++); rt_fatal("HUD palette unavailable or invalid transparency"); }
#ifdef RT45_CHECK_HUD
  hud45_plut(asset,tp,clut,semi);
#else
  (void)tp;
#endif
  for(pass=0;pass<(g->shadow?2:1);pass++){
  color=hud45_color(pal,pass?g->shadow:g->face,semi);
  if(!color) continue;
  for(i=0;i<HUD45_POOL && hud45_owner[slot];i++) slot=(slot+1)&(HUD45_POOL-1);
  if(i==HUD45_POOL) { S255(rt45_hud[6]++); rt_fatal("HUD CEL arena exhausted"); }
  hud45_owner[slot]=ot; hud45_cursor=(slot+1)&(HUD45_POOL-1); hud45_owned++;
  if((u32)hud45_owned>rt45_hud[9]) rt45_hud[9]=hud45_owned;
  c=&hud45_nodes[slot];
  text164_ccb(c,m,hud45_palettes[slot]);
  memset(hud45_palettes[slot],0,8*sizeof(u16));
  if(pass) TEXT187_SHADE(hud45_palettes[slot],m,color);
  else {
#define H187C(i) hud45_color(pal,(i),semi)
    TEXT187_FACE(hud45_palettes[slot],m,g,H187C);
#undef H187C
  }
  c->ccb_PIXC=HUD207_PIXC(semi);
  if(flip) text164_place(c,m,x+W,y,x,y,x+W,y+H,a->w,a->h,pass);
  else text164_place(c,m,x,y,x+W,y,x,y+H,a->w,a->h,pass);
  queue_cel(ot,c); S255(rt45_hud[2]++); rt164[pass?2:1]++;
  }
  if(asset<32) rt45_hud[11]|=1u<<asset; else rt45_hud[12]|=1u<<(asset-32);
  if(flip) S255(rt45_hud[13]++);
  if(semi) S255(rt45_hud[14]++);
}
#endif
#ifdef RT47_PROFILE
static void r47_base_rt_hud45_draw(u_long *ot,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
#else
void rt_hud45_draw(u_long *ot,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
#endif
{
  const Hud45Asset *a;
  const u16 *colors;
  CCB *c;
  int slot=hud45_cursor,i,pass,parts;u32 mode;
#ifdef RT45_CHECK_HUD
  static int all_checked;
  if(!all_checked)
    {
      all_checked=1;
      for(i=1;i<HUD45_ASSETS;i++) { hud45_plut(i,tp,clut,0); hud45_plut(i,tp,clut,1); }
    }
#endif
  if(W<=0 || H<=0) { S255(rt45_hud[15]++); return; }
  if(asset<=0 || asset>=HUD45_ASSETS) { S255(rt45_hud[6]++); rt_fatal("HUD asset out of range"); }
#ifdef RT156_POOLS
  if(!hud156_fallback){hud156_fallback=(Hud156Fallback*)rt156_alloc(sizeof(*hud156_fallback));rt156[9]++;}
#endif
#ifdef RT164_MONO_TEXT
  if(HUD164_MONO(asset)) { hud164_draw(ot,asset,tp,clut,x,y,W,H,flip,semi); return; }
#endif
  a=&hud45_assets[asset]; colors=hud45_plut(asset,tp,clut,semi);
  mode=coded143_pmode(colors,semi,a->bpp);parts=mode==0xffffffffu?2:1;
  for(pass=0;pass<parts;pass++){
  for(i=0;i<HUD45_POOL && hud45_owner[slot];i++) slot=(slot+1)&(HUD45_POOL-1);
  if(i==HUD45_POOL) { S255(rt45_hud[6]++); rt_fatal("HUD CEL arena exhausted"); }
  hud45_owner[slot]=ot; hud45_cursor=(slot+1)&(HUD45_POOL-1); hud45_owned++;
  if((u32)hud45_owned>rt45_hud[9]) rt45_hud[9]=hud45_owned;
  for(i=0;i<32;i++)hud45_palettes[slot][i]=(parts==2 && ((colors[i]>>15)&1)!=pass)?0:colors[i];
  c=&hud45_nodes[slot];
  c->ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_PACKED|(parts==2?(pass?PMODE_ONE:PMODE_ZERO):mode);
  c->ccb_NextPtr=0; c->ccb_SourcePtr=(CelData*)((const u8*)hud45_words+a->offset);
  c->ccb_PLUTPtr=hud45_palettes[slot];
  c->ccb_PRE0=((u32)(a->h-1)<<6)|(a->bpp==4?PRE0_BPP_4:PRE0_BPP_6);
  c->ccb_PRE1=(a->w-1)|PRE1_TLLSB_PDC0;
  c->ccb_PIXC=HUD207_PIXC(semi);
  if(W==a->w && H==a->h && asset!=27 && asset!=28)
    {
      c->ccb_XPos=(x+(flip?W:0))*65536; c->ccb_YPos=y*65536;
      c->ccb_HDX=flip ? -(1<<20) : 1<<20; c->ccb_HDY=0;
      c->ccb_VDX=0; c->ccb_VDY=1<<16; c->ccb_HDDX=0; c->ccb_HDDY=0;
    }
  else hud151_place(c,asset,x,y,W,H,flip);
  queue_cel(ot,c); S255(rt45_hud[2]++);
  if(asset<32) rt45_hud[11]|=1u<<asset; else rt45_hud[12]|=1u<<(asset-32);
  if(flip) S255(rt45_hud[13]++);
  if(semi) S255(rt45_hud[14]++);
  }
}
#ifdef RT47_PROFILE
void rt_hud45_draw(u_long *ot,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
{
  r47_enter(4); r47_base_rt_hud45_draw(ot,asset,tp,clut,x,y,W,H,flip,semi); r47_leave();
}
#endif

static int hud45_region(int u,int v,int w,int h)
{
  int i;
  for(i=HUD45_EXTRAS;i<HUD45_ASSETS;i++)
    if(u==hud45_assets[i].u && v==hud45_assets[i].v && w==hud45_assets[i].w && h==hud45_assets[i].h) return i;
  return 0;
}
#endif
