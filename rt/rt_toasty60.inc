/* Exact packed portrait, immutable CCB/PLUT snapshots while an OT is pending. */
volatile u32 rt60_toasty[20]={0x56363054,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT60_NATIVE
#include "native_toasty60.h"
#define T60_POOL 4
typedef struct { CCB cel[2];u16 colors[2][32];u_long *owner,*last;u32 version;int clut,semi,W,H,flip,valid; } Toasty60Role;
#ifdef RT244_HEAP
static Toasty60Role *toasty60_role,toasty60_immediate;
#else
static Toasty60Role toasty60_role[T60_POOL],toasty60_immediate;
#endif
static int toasty60_owned;
static u16 toasty143_masks[2][2][32];
static void queue_cel(u_long *,CCB *);
#ifdef RT60_CHECK
static void toasty60_selftest(void);
static void toasty60_check(const u16 colors[2][32],Clut *pal,int semi)
{
  int pass,x,y,k;
  for(pass=0;pass<2;pass++){
    const Toasty60Pass *p=&toasty60_passes[pass];const u8 *data=(const u8*)toasty60_words+p->offset;
    for(y=0;y<70;y++)for(x=0;x<78;x++){
      int original=loading59_source[y*256+x],slot=0,index=coded143_index(data,p->bpp,78,x,y);u16 pc,c;
      for(k=1;k<32;k++)if(p->rep[k] && p->rep[k]==original)slot=k;
      pc=slot?CLUT_C(pal,original):0;c=pc?psx2rgb(pc):0;if(pc && !(c&0x7fff))c|=1;if(!semi)c&=0x7fff;
      if(index!=slot || colors[pass][index]!=c){rt60_toasty[11]++;rt_fatal("coded Toasty source mismatch");}rt60_toasty[10]++;
    }
  }
}

#endif
static int toasty60_colors(Toasty60Role *r,int clut,int semi)
{
  Clut *pal=find_clut((u_short)clut);int pass,i;
  if(!pal || CLUT_C(pal,0))return 0;
  if(r->valid && r->clut==clut && r->version==pal->ver && r->semi==semi){rt60_toasty[7]++;return 1;}
  for(pass=0;pass<2;pass++) {
    r->colors[pass][0]=0;
    for(i=1;i<32;i++) {
      int ix=toasty60_passes[pass].rep[i];u16 pc=ix?CLUT_C(pal,ix):0,c=pc?psx2rgb(pc):0;
      if(pc && !(c&0x7fff))c|=1;if(!semi)c&=0x7fff;r->colors[pass][i]=c;
    }
  }
  r->clut=clut;r->version=pal->ver;r->semi=semi;rt60_toasty[6]++;
#ifdef RT60_CHECK
  toasty60_check(r->colors,pal,semi);
#endif
  return 1;
}
static void toasty60_clear(u_long *ot,int n)
{
  int i;for(i=0;i<T60_POOL;i++)if(toasty60_role[i].owner && (u32)toasty60_role[i].owner-(u32)ot<(u32)n*sizeof(*ot))
    {toasty60_role[i].owner=0;toasty60_owned--;rt60_toasty[14]++;}
}
static int toasty60_queue(u_long *ot,const void *img,int tp,int u,int v,int w,int h,int clut,int x,int y,int W,int H,int flip)
{
  extern const u8 TOASTY[],combo_heap[];
  Toasty60Role *r;int i,slot=-1,fresh,shape,pass;
  if(w!=78 || h!=70 || u || v!=170 || ((tp^load_tpage)&0x19f) ||
     ((u32)img!=(u32)(TOASTY+16)-(u32)combo_heap && img!=TOASTY+16))return 0;
  rt60_toasty[3]++;
  if((flip&1) || W<=0 || H<=0 || !loading59_source){rt60_toasty[11]++;return 0;}
#ifdef RT60_CHECK
  toasty60_selftest();
#endif
  for(i=0;i<T60_POOL;i++)if(!toasty60_role[i].owner)
    {if(slot<0)slot=i;if(toasty60_role[i].last==ot){slot=i;break;}}
  if(slot<0){rt60_toasty[11]++;return 0;}r=&toasty60_role[slot];fresh=!r->valid;
  if(!toasty60_colors(r,clut,0)){rt60_toasty[11]++;return 0;}
  shape=fresh || r->W!=W || r->H!=H || r->flip!=flip;
  for(pass=0;pass<2;pass++) {
    CCB *c=&r->cel[pass];
    if(fresh) {
      memset(c,0,sizeof(*c));c->ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_PACKED;
      c->ccb_SourcePtr=(CelData*)((const u8*)toasty60_words+toasty60_passes[pass].offset);c->ccb_PLUTPtr=r->colors[pass];
      c->ccb_PRE0=(69u<<6)|(toasty60_passes[pass].bpp==4?PRE0_BPP_4:PRE0_BPP_6);c->ccb_PRE1=77|PRE1_TLLSB_PDC0;c->ccb_PIXC=PIXC_OPAQUE;
    }
    if(shape)place_ccb(c,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H),78,70);
    c->ccb_XPos=x*65536;c->ccb_YPos=(y+(flip?H:0))*65536;c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
  }
  r->owner=r->last=ot;r->W=W;r->H=H;r->flip=flip;r->valid=1;
  toasty60_owned++;if((u32)toasty60_owned>rt60_toasty[13])rt60_toasty[13]=toasty60_owned;
  queue_cel(ot,&r->cel[1]);queue_cel(ot,&r->cel[0]);rt60_toasty[4]++;rt60_toasty[5]+=2;
  return 1;
}
static int toasty60_texture(VEnt *e,int u,int v,int w,int h,int clut,int semi,int x0,int y0,int x1,int y1,int x2,int y2)
{
  Toasty60Role *r=&toasty60_immediate;Clut *pal;int pass,changed;
  if(u || v || w!=78 || h!=70 || (e->kind!=V_RAW && e->kind!=V_UI140) || e->rowmap || e->w!=128 || e->h!=70 ||
     !loading59_source || rt_origin(e->src)!=loading59_source)return 0;
  pal=find_clut((u_short)clut);if(!pal || CLUT_C(pal,0)){rt60_toasty[11]++;return 0;}
  changed=!r->valid || r->clut!=clut || r->version!=pal->ver || r->semi!=semi;
  if(changed && npool)cel_flush();if(!toasty60_colors(r,clut,semi))return 0;r->valid=1;
  for(pass=0;pass<2;pass++) {
    int part,parts;u32 mode=coded143_pmode(r->colors[pass],semi,toasty60_passes[pass].bpp);
    parts=mode==0xffffffffu?2:1;
    if(parts==2 && changed)coded143_masks(toasty143_masks[pass],r->colors[pass]);
    for(part=0;part<parts;part++){
      CCB *c=cel_new(CODED143_FLAGS|(parts==2?(part?PMODE_ONE:PMODE_ZERO):mode),
        (void*)((const u8*)toasty60_words+toasty60_passes[pass].offset),parts==2?toasty143_masks[pass][part]:r->colors[pass],
        (69u<<6)|(toasty60_passes[pass].bpp==4?PRE0_BPP_4:PRE0_BPP_6),77|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
      place_ccb(c,x0,y0,x1,y1,x2,y2,78,70);
    }
  }rt60_toasty[8]++;rt60_toasty[9]+=2;return 1;
}
#ifdef RT60_CHECK
static int toasty60_testing;
static void toasty60_expect(int good)
{if(!good){rt60_toasty[11]++;rt_fatal("TOASTY pending snapshot mismatch");}rt60_toasty[12]++;}
static void toasty60_selftest(void)
{
  extern const u8 TOASTY[];extern const u32 LOADING_P[];
  static int done;static Toasty60Role saved[T60_POOL],a_snapshot,b_snapshot;
  static u_long a[4],b[4],c[4];static OTab tables[4];static u16 palette[123];
  int i,old_tables,owned,clut=GetClut(0,510);u32 failures=rt60_toasty[11];
  if(done || toasty60_testing)return;done=1;toasty60_testing=1;
  memcpy(saved,toasty60_role,sizeof(saved));memset(toasty60_role,0,sizeof(toasty60_role));
  memcpy(tables,otabs,sizeof(tables));old_tables=notabs;owned=toasty60_owned;toasty60_owned=0;
  LoadMk3Palette((u16*)(LOADING_P+1),123,0,510);
  toasty60_expect(toasty60_queue(a+1,TOASTY+16,load_tpage,0,170,78,70,clut,11,12,78,70,0));a_snapshot=toasty60_role[0];
  memcpy(palette,LOADING_P+1,sizeof(palette));for(i=1;i<123;i++)palette[i]^=0x001f;
  LoadMk3Palette(palette,123,0,510);
  toasty60_expect(toasty60_queue(b+1,TOASTY+16,load_tpage,0,170,78,70,clut,77,33,117,105,2));b_snapshot=toasty60_role[1];
  toasty60_expect(!memcmp(&a_snapshot,&toasty60_role[0],sizeof(a_snapshot)));
  toasty60_expect(toasty60_queue(a+1,TOASTY+16,load_tpage,0,170,78,70,clut,22,23,78,70,0));
  toasty60_expect(toasty60_queue(b+1,TOASTY+16,load_tpage,0,170,78,70,clut,24,25,78,70,0));
  toasty60_expect(!toasty60_queue(c+1,TOASTY+16,load_tpage,0,170,78,70,clut,0,0,78,70,0));rt60_toasty[11]=failures;
  toasty60_expect(!memcmp(&a_snapshot,&toasty60_role[0],sizeof(a_snapshot)) && !memcmp(&b_snapshot,&toasty60_role[1],sizeof(b_snapshot)));
  ClearOTag(a+2,1);toasty60_expect(toasty60_owned==4);
  ClearOTag(a+1,1);toasty60_expect(toasty60_owned==2 && toasty60_role[1].owner==b+1);
  toasty60_expect(toasty60_queue(c+1,TOASTY+16,load_tpage,0,170,78,70,clut,3,4,78,70,0));
  toasty60_expect(!memcmp(&b_snapshot,&toasty60_role[1],sizeof(b_snapshot)));
  ClearOTag(c+1,1);ClearOTag(b+1,1);toasty60_expect(!toasty60_owned);
  memcpy(toasty60_role,saved,sizeof(saved));memcpy(otabs,tables,sizeof(tables));notabs=old_tables;toasty60_owned=owned;
  toasty60_testing=0;
}
#endif
#endif
