/* Static complete announcement CELs. Pixels never change after build. */
volatile u32 rt52_announce[22]={0x56353241,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT52_TIMING
unsigned long rt_announce52_clock(void) { return m_now(); }
void rt_announce52_record(unsigned long start)
{
  u32 elapsed=m_now()-start;S255(rt52_announce[20]+=elapsed);
  if(elapsed>rt52_announce[21])rt52_announce[21]=elapsed;
}
#endif
#ifdef RT52_STATIC_ANNOUNCE
#ifdef RT164_MONO_TEXT
#include "native_announce164_data.h"
#else
#include "native_announce52_data.h"
#endif
#define A52_BANKS 2
#define A52_ROLES 8
#ifdef RT164_MONO_TEXT
typedef struct { Text164Cel t; u32 version; int asset,clut,valid,supported,empty; } Announce52Role;
#else
typedef struct { CCB cel; u16 colors[16]; u32 version; int asset,clut,valid,supported,empty; } Announce52Role;
#endif
#ifdef RT244_HEAP   /* v244: rt_gpu.c heap244_alloc */
static Announce52Role (*announce52_role)[A52_ROLES];
#else
static Announce52Role announce52_role[A52_BANKS][A52_ROLES];
#endif
static struct { u_long *owner,*last; u32 used; } announce52_bank[A52_BANKS];
static int announce52_owned;
#ifdef RT52_CHECK
static void announce52_selftest(int);
#endif
int rt_fixed53_lookup(const char *text,int font,int spacing,int space)
{
  int i;for(i=27;i<ANNOUNCE52_ASSETS;i++)if(font==rt52_assets[i].font&&spacing==rt52_assets[i].spacing&&space==rt52_assets[i].space&&!strcmp(text,rt52_assets[i].text))return i+1;
  return 0;
}
int rt_announce52_lookup(const char *text,int font,int spacing,int space)
{
  int i;S255(rt52_announce[1]++);
  for(i=0;i<ANNOUNCE52_ASSETS;i++) {
#ifndef RT53_FIXED_TEXT
    if(i>=27)break;
#endif
    if(font==rt52_assets[i].font&&spacing==rt52_assets[i].spacing&&space==rt52_assets[i].space&&!strcmp(text,rt52_assets[i].text))
      {S255(rt52_announce[2]++);return i+1;}
  }return 0;
}
static void announce52_clear(u_long *ot,int n)
{
  int b;
  for(b=0;b<A52_BANKS;b++)
    if(announce52_bank[b].owner && (u32)announce52_bank[b].owner-(u32)ot<(u32)n*sizeof(*ot))
      {announce52_bank[b].owner=0;announce52_bank[b].used=0;announce52_owned--;S255(rt52_announce[14]++);}
}
#ifdef RT52_CHECK
static u32 announce52_read(const u8 *data,int *bit,int n)
{
  u32 value=0;while(n--){value=(value<<1)|((data[*bit>>3]>>(7-(*bit&7)))&1);(*bit)++;}return value;
}
#ifdef RT164_MONO_TEXT
void rt_announce52_verify(int asset,const void *glyphs,int n,int advance)
{
  static u8 reference[8192];
  const Announce52Asset *a=&rt52_assets[asset-1];const Glyph27 *g=(const Glyph27*)glyphs;
  int i,x,y,mask=TEXT164_ANNOUNCE+asset-1;
  if(advance!=a->advance){S255(rt52_announce[13]++);rt_fatal("announcement advance mismatch");}
  if(a->refw*a->refh>sizeof(reference))rt_fatal("announcement reference size");
  for(i=0;i<n;i++)if(g[i].x<0 || g[i].y<0 || g[i].x+g[i].w>a->refw || g[i].y+g[i].h>a->refh)
    {S255(rt52_announce[13]++);rt_fatal("announcement reference bounds mismatch");}
  memset(reference,0,sizeof(reference));
  for(i=n-1;i>=0;i--)for(y=0;y<g[i].h;y++)for(x=0;x<g[i].w;x++)
    {
      int index=font143_index(g[i].v-170+y,g[i].u+x);
      if(index)reference[(g[i].y+y)*a->refw+g[i].x+x]=(u8)index;
    }
  /* every reference pixel, plus one pixel beyond, against the 1-bit mask */
  for(y=-1;y<=a->refh;y++)for(x=-1;x<=a->refw;x++)
    text164_verify(mask,x,y,(x>=0 && y>=0 && x<a->refw && y<a->refh)?reference[y*a->refw+x]:0);
  S255(rt52_announce[11]++);
}
#else
void rt_announce52_verify(int asset,const void *glyphs,int n,int advance)
{
  static u8 reference[8192],decoded[8192];
  const Announce52Asset *a=&rt52_assets[asset-1];const Glyph27 *g=(const Glyph27*)glyphs;
  const u8 *data=(const u8*)announce52_words+a->offset;
  int i,x,y,off=0,good=advance==a->advance;u32 mask=0;
  if(a->refw*a->refh>sizeof(reference))rt_fatal("announcement reference size");
  for(i=0;i<n;i++)if(g[i].x<0 || g[i].y<0 || g[i].x+g[i].w>a->refw || g[i].y+g[i].h>a->refh)
    {S255(rt52_announce[13]++);rt_fatal("announcement reference bounds mismatch");}
  memset(reference,0,sizeof(reference));memset(decoded,0,sizeof(decoded));
  for(i=n-1;i>=0;i--)for(y=0;y<g[i].h;y++)for(x=0;x<g[i].w;x++)
    {
      int index=font143_index(g[i].v-170+y,g[i].u+x);
      if(index)reference[(g[i].y+y)*a->refw+g[i].x+x]=(u8)index;
    }
  for(y=0;y<a->h;y++)
    {
      int next=off+(data[off]+2)*4,bit=(off+1)*8;
      if(next>(int)a->bytes){good=0;break;}
      x=0;
      while(x<a->w)
        {
          int kind=(int)announce52_read(data,&bit,2),count,index;
          if(!kind)break;
          count=(int)announce52_read(data,&bit,6)+1;
          if(x+count>a->w){good=0;break;}
          if(kind==3)index=(int)announce52_read(data,&bit,4);else index=0;
          while(count--)
            {
              int value=kind==1?(int)announce52_read(data,&bit,4):index;
              decoded[(y+a->dy)*a->refw+x+a->dx]=(u8)value;if(value)mask|=1u<<value;x++;
            }
          if(bit>next*8){good=0;break;}
        }
      off=next;
    }
  if(off!=(int)a->bytes || mask!=a->mask || memcmp(reference,decoded,a->refw*a->refh))good=0;
  if(!good){S255(rt52_announce[13]++);rt_fatal("prebuilt announcement pixel/layout mismatch");}
  S255(rt52_announce[11]++);
}
#endif
#ifdef RT164_MONO_TEXT
static void announce52_draw_check(Announce52Role *role,const Announce52Asset *a,Clut *pal,int x,int y)
{
  const Text164Mask *m=&text164_masks[role->t.mask];const Text164Group *g=&text164_groups[m->group];
  CCB *c=&role->t.face,*s=&role->t.shade;int good;
  good=role->t.mask==TEXT164_ANNOUNCE+role->asset-1 &&
     c->ccb_SourcePtr==(CelData*)(text164_words+m->offset) && s->ccb_SourcePtr==c->ccb_SourcePtr &&
     c->ccb_PLUTPtr==role->t.face_plut && s->ccb_PLUTPtr==role->t.shade_plut &&
     c->ccb_PRE0==TEXT187_PRE0(m) && c->ccb_PRE1==(((u32)(m->wpr-2)<<PRE1_WOFFSET8_SHIFT)|(m->w-1)|PRE1_TLLSB_PDC0) &&
     s->ccb_PRE0==c->ccb_PRE0 && s->ccb_PRE1==c->ccb_PRE1 && c->ccb_PIXC==PIXC_OPAQUE && !(c->ccb_Flags&CCB_PACKED) &&
     c->ccb_XPos==(x+m->ox)<<16 && c->ccb_YPos==(y+m->oy)<<16 &&
     s->ccb_XPos==(x+m->ox+1)<<16 && s->ccb_YPos==(y+m->oy+1)<<16 &&
     c->ccb_HDX==1<<20 && c->ccb_VDY==1<<16 && !c->ccb_HDY && !c->ccb_VDX && !c->ccb_HDDX && !c->ccb_HDDY &&
     role->t.face_plut[0]==0 && role->t.face_plut[TEXT187_FACE_IX(m)]==text164_color(pal,g->face) &&
     role->t.shade_plut[0]==0 && role->t.shade_plut[1]==(g->shadow?text164_color(pal,g->shadow):0);
  (void)a;
  if(!good){S255(rt52_announce[13]++);rt_fatal("prebuilt announcement CEL mismatch");}
  S255(rt52_announce[12]++);
}
#else
static void announce52_draw_check(Announce52Role *role,const Announce52Asset *a,Clut *pal,int x,int y)
{
  CCB reference,*c=&role->cel;int i,good=1;
  memset(&reference,0,sizeof(reference));place_ccb(&reference,x+a->dx,y+a->dy,x+a->dx+a->w,y+a->dy,x+a->dx,y+a->dy+a->h,a->w,a->h);
  if(c->ccb_SourcePtr!=(CelData*)((const u8*)announce52_words+a->offset) || c->ccb_PLUTPtr!=role->colors ||
     c->ccb_PRE0!=(((u32)(a->h-1)<<6)|PRE0_BPP_4) || c->ccb_PRE1!=((a->w-1)|PRE1_TLLSB_PDC0) ||
     c->ccb_PIXC!=PIXC_OPAQUE || !(c->ccb_Flags&CCB_PACKED) ||
     c->ccb_XPos!=reference.ccb_XPos || c->ccb_YPos!=reference.ccb_YPos || c->ccb_HDX!=reference.ccb_HDX ||
     c->ccb_HDY!=reference.ccb_HDY || c->ccb_VDX!=reference.ccb_VDX || c->ccb_VDY!=reference.ccb_VDY ||
     c->ccb_HDDX!=reference.ccb_HDDX || c->ccb_HDDY!=reference.ccb_HDDY)good=0;
  for(i=0;i<16;i++)
    {
      u16 pc=i?CLUT_C(pal,i):0,color=pc?(psx2rgb(pc)&0x7fff):0;
      if(pc&&!color)color=1;
      if(role->colors[i]!=color)good=0;
    }
  if(!good){S255(rt52_announce[13]++);rt_fatal("prebuilt announcement CEL mismatch");}
  S255(rt52_announce[12]++);
}
#endif
#endif
#ifdef RT57_AUDIT
static void announce57_reject(int asset,int role,int clut,int why)
{
  const Announce52Asset *a;
  if(asset>0 && asset<=ANNOUNCE52_ASSETS) {
#ifdef RT164_MONO_TEXT
    const Text164Mask *m=&text164_masks[TEXT164_ANNOUNCE+asset-1];
    a=&rt52_assets[asset-1];rt57_file("LINKED\\TEXT164.BIN",text164_words,sizeof(text164_words));
    rt57_event(RT57_ANNOUNCE,(const u8*)(text164_words+m->offset),0,asset,role,m->w,m->h,why,clut);
#else
    a=&rt52_assets[asset-1];rt57_file("LINKED\\ANNOUNCE.BIN",announce52_words,sizeof(announce52_words));
    rt57_event(RT57_ANNOUNCE,(const u8*)announce52_words+a->offset,0,asset,role,a->w,a->h,why,clut);
#endif
  } else rt57_event(RT57_ANNOUNCE,0,0,asset,role,0,0,why,clut);
}
#else
#define announce57_reject(a,b,c,d) ((void)0)
#endif
int rt_announce52_draw(u_long *ot,int role_index,int asset,int x,int y,int clut)
{
  const Announce52Asset *a;Announce52Role *role;CCB *c;Clut *pal;
  int b,free_=-1,fresh,copy,i,why=0;u32 mask=0;
  S255(rt52_announce[4]++);
#ifdef RT52_FORCE_FALLBACK
  announce57_reject(asset,role_index,clut,1);S255(rt52_announce[10]++);return 0;
#endif
#ifdef RT52_CHECK
  announce52_selftest(clut);
#endif
  if(role_index<0 || role_index>=A52_ROLES || asset<=0 || asset>ANNOUNCE52_ASSETS){why=2;goto fallback;}
  a=&rt52_assets[asset-1];pal=find_clut((u_short)clut);if(!pal){why=3;goto fallback;}if(CLUT_C(pal,0)){why=4;goto fallback;}
  for(b=0;b<A52_BANKS;b++)if(announce52_bank[b].owner==ot)break;
  if(b==A52_BANKS)
    {
      for(b=0;b<A52_BANKS;b++)if(!announce52_bank[b].owner)
        {if(free_<0)free_=b;if(announce52_bank[b].last==ot){free_=b;break;}}
      if(free_<0){why=5;goto fallback;}
      b=free_;announce52_bank[b].owner=announce52_bank[b].last=ot;announce52_bank[b].used=0;
      announce52_owned++;if((u32)announce52_owned>rt52_announce[15])rt52_announce[15]=announce52_owned;
    }
  if(announce52_bank[b].used&(1u<<role_index)){why=6;goto fallback;}
  role=&announce52_role[b][role_index];
#ifdef RT164_MONO_TEXT
  (void)c;(void)i;
  copy=!role->valid || role->asset!=asset || role->clut!=clut || role->version!=pal->ver;
  if(copy)
    {
      /* same palette coverage rule as the 4-bit CELs */
      for(i=1;i<16;i++)if(CLUT_C(pal,i))mask|=1u<<i;
      role->supported=(mask&a->mask)==a->mask || !(mask&a->mask);role->empty=!(mask&a->mask);
      role->clut=clut;role->version=pal->ver;S255(rt52_announce[7]++);
    }
  else S255(rt52_announce[8]++);
  if(!role->valid || role->asset!=asset)S255(rt52_announce[6]++);
  role->valid=1;role->asset=asset;
  if(!role->supported){S255(rt52_announce[19]++);why=7;goto fallback;}
  if(!text164_prepare(&role->t,TEXT164_ANNOUNCE+asset-1,pal,clut)){why=3;goto fallback;}
  announce52_bank[b].used|=1u<<role_index;
  rt52_announce[16]|=1u<<(asset-1);rt52_announce[17]=sizeof(text164_words);
  text164_at(&role->t,x,y);
#ifdef RT52_CHECK
  announce52_draw_check(role,a,pal,x,y);
#endif
  if(role->empty){S255(rt52_announce[9]++);return 1;}
  text164_queue(ot,&role->t);S255(rt52_announce[5]++);return 1;
#else
  c=&role->cel;
  fresh=!role->valid || role->asset!=asset;copy=fresh || role->clut!=clut || role->version!=pal->ver;
  if(fresh)
    {
      memset(c,0,sizeof(*c));c->ccb_Flags=CEL_FLAGS;
      c->ccb_SourcePtr=(CelData*)((const u8*)announce52_words+a->offset);c->ccb_PLUTPtr=role->colors;
      c->ccb_PRE0=((u32)(a->h-1)<<6)|PRE0_BPP_4;c->ccb_PRE1=(a->w-1)|PRE1_TLLSB_PDC0;
      c->ccb_HDX=1<<20;c->ccb_VDY=1<<16;c->ccb_PIXC=PIXC_OPAQUE;S255(rt52_announce[6]++);
    }
  if(copy)
    {
      role->colors[0]=0;
      for(i=1;i<16;i++)
        {u16 pc=CLUT_C(pal,i),color=psx2rgb(pc)&0x7fff;role->colors[i]=pc?(color?color:1):0;if(pc)mask|=1u<<i;}
      role->supported=(mask&a->mask)==a->mask || !(mask&a->mask);role->empty=!(mask&a->mask);
      role->clut=clut;role->version=pal->ver;S255(rt52_announce[7]++);
    }
  else S255(rt52_announce[8]++);
  role->valid=1;role->asset=asset;
  if(!role->supported){S255(rt52_announce[19]++);why=7;goto fallback;}
  announce52_bank[b].used|=1u<<role_index;
  rt52_announce[16]|=1u<<(asset-1);rt52_announce[17]=sizeof(announce52_words);
  c->ccb_XPos=(x+a->dx)*65536;c->ccb_YPos=(y+a->dy)*65536;c->ccb_NextPtr=0;c->ccb_Flags&=~CCB_LAST;
#ifdef RT52_CHECK
  announce52_draw_check(role,a,pal,x,y);
#endif
  if(role->empty){S255(rt52_announce[9]++);return 1;}
  queue_cel(ot,c);S255(rt52_announce[5]++);return 1;
#endif
fallback:
  announce57_reject(asset,role_index,clut,why);S255(rt52_announce[10]++);return 0;
}
#ifdef RT52_CHECK
static void announce52_expect(int good)
{
  if(!good){S255(rt52_announce[13]++);rt_fatal("static announcement lifetime assertion");}
  S255(rt52_announce[18]++);
}
static void announce52_selftest(int clut)
{
  static int done;static u_long a[4],b[4],d[4];
  OTab tables[4];int old_count,old_objc;
#ifdef RT164_MONO_TEXT
  Text164Cel saved_a,saved_b;
#define A52_SAVE(dst,r) (dst=(r).t)
#define A52_SAME(dst,r) (!memcmp(&dst,&(r).t,sizeof(dst)))
#else
  CCB saved_a,saved_b;u16 colors_a[16],colors_b[16];
#endif
  if(done)return;done=1;old_count=notabs;old_objc=nobjc_frame;memcpy(tables,otabs,sizeof(tables));
  announce52_expect(rt_announce52_draw(a+1,0,1,13,14,clut));
#ifdef RT164_MONO_TEXT
  A52_SAVE(saved_a,announce52_role[0][0]);
#else
  saved_a=announce52_role[0][0].cel;memcpy(colors_a,announce52_role[0][0].colors,sizeof(colors_a));
#endif
  announce52_expect(rt_announce52_draw(b+1,0,2,33,44,clut));
#ifdef RT164_MONO_TEXT
  A52_SAVE(saved_b,announce52_role[1][0]);
#else
  saved_b=announce52_role[1][0].cel;memcpy(colors_b,announce52_role[1][0].colors,sizeof(colors_b));
#endif
  announce52_expect(!rt_announce52_draw(a+1,0,3,99,99,clut));
#ifdef RT164_MONO_TEXT
  announce52_expect(A52_SAME(saved_a,announce52_role[0][0]));
#else
  announce52_expect(!memcmp(&saved_a,&announce52_role[0][0].cel,sizeof(saved_a))&&!memcmp(colors_a,announce52_role[0][0].colors,sizeof(colors_a)));
#endif
  announce52_expect(!rt_announce52_draw(d+1,0,1,13,14,clut));
  ClearOTag(a+2,1);announce52_expect(announce52_bank[0].owner==a+1&&announce52_bank[1].owner==b+1);
  ClearOTag(a+1,1);announce52_expect(!announce52_bank[0].owner&&announce52_bank[1].owner==b+1);
  announce52_expect(rt_announce52_draw(d+1,0,3,55,66,clut));
#ifdef RT164_MONO_TEXT
  announce52_expect(A52_SAME(saved_b,announce52_role[1][0]));
#else
  announce52_expect(!memcmp(&saved_b,&announce52_role[1][0].cel,sizeof(saved_b))&&!memcmp(colors_b,announce52_role[1][0].colors,sizeof(colors_b)));
#endif
  ClearOTag(d+1,1);ClearOTag(b+1,1);announce52_expect(announce52_owned==0);
  memcpy(otabs,tables,sizeof(tables));notabs=old_count;nobjc_frame=old_objc;
  memset(announce52_role,0,sizeof(announce52_role));memset(announce52_bank,0,sizeof(announce52_bank));
}
#endif
#endif
