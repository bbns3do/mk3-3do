/* Native combo popup preparation. Logical game objects and timing are retained. */
volatile u32 rt48_combo[22]={0x56343843,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
unsigned long rt_combo48_clock(void)
{
#ifdef RT48_TIMING
  return m_now();
#else
  return 0;
#endif
}
void rt_combo48_setup(unsigned long start)
{
  u32 elapsed=rt_combo48_clock()-start;
  S255(rt48_combo[5]++); S255(rt48_combo[6]+=elapsed);
  if(elapsed>rt48_combo[7]) rt48_combo[7]=elapsed;
}
#ifdef RT48_NATIVE_COMBO
#ifndef RT164_MONO_TEXT
#include "native_combo48.h"
#endif
#define C48_BANKS 2
#define C48_ROLES 6
#ifdef RT164_MONO_TEXT
/* digits 0-9 (kinds 1..10) and the HITS/DAMAGE labels (kinds 11, 12) */
static const struct { u8 u,v,w,h; } combo164_digits[10]={
  {42,207,8,9},{50,207,6,9},{56,207,9,9},{65,207,9,9},{74,207,8,9},
  {82,207,7,9},{89,207,8,10},{97,207,8,9},{105,207,9,10},{114,207,8,10}};
typedef struct {
  const void *object;
  Text164Cel t;
  int kind,valid;
} Combo48Role;
#else
typedef struct {
  const void *object;
  CCB cel;
  u16 colors[32];
  u32 version;
  int kind,clut,valid;
} Combo48Role;
#endif
#ifdef RT244_HEAP
static Combo48Role (*combo48_roles)[C48_ROLES];
#else
static Combo48Role combo48_roles[C48_BANKS][C48_ROLES];
#endif
static struct { u_long *owner,*last; u32 used; } combo48_bank[C48_BANKS];
static int combo48_owned;
static void combo48_clear(u_long *ot,int n)
{
  int b;
  for(b=0;b<C48_BANKS;b++)
    if(combo48_bank[b].owner && (u32)combo48_bank[b].owner-(u32)ot<(u32)n*sizeof(*ot))
      { combo48_bank[b].owner=0; combo48_bank[b].used=0; combo48_owned--; S255(rt48_combo[15]++); }
}
#if defined(RT164_MONO_TEXT) && defined(RT48_CHECK)
static void combo164_check(Combo48Role *role,int x,int y,int u,int v,int w,int h,int tp,Clut *pal)
{
  const Text164Mask *m=&text164_masks[role->t.mask];const Text164Group *g=&text164_groups[m->group];
  const u8 *src=0;const u16 *rowmap=0;int stride=0,lu=0,lv=0,xx,yy;
  CCB *c=&role->t.face,*s=&role->t.shade;
  if(role->kind>10)
    {
      TMemo *t=tm_get(tp,u,v,w,h);
      if(!t || !t->src || t->kind!=V_RAW) { S255(rt48_combo[11]++); rt_fatal("combo label original page unavailable"); }
      src=t->src; rowmap=t->rowmap; stride=t->w*2; lu=t->lu; lv=t->lv;
    }
  for(yy=-1;yy<=h;yy++) for(xx=-1;xx<=w;xx++)
    {
      int inside=xx>=0 && yy>=0 && xx<w && yy<h,original=0;
      if(inside) original=role->kind>10?VROW(rowmap,src,lv+yy,stride)[lu+xx]:font143_index(v-170+yy,u+xx);
      text164_verify(role->t.mask,xx,yy,original);
    }
  if(c->ccb_SourcePtr!=(CelData*)(text164_words+m->offset) || s->ccb_SourcePtr!=c->ccb_SourcePtr ||
     c->ccb_PRE0!=TEXT187_PRE0(m) || c->ccb_PRE1!=(((u32)(m->wpr-2)<<PRE1_WOFFSET8_SHIFT)|(m->w-1)|PRE1_TLLSB_PDC0) ||
     c->ccb_XPos!=(x+m->ox)<<16 || c->ccb_YPos!=(y+m->oy)<<16 ||
     s->ccb_XPos!=(x+m->ox+1)<<16 || s->ccb_YPos!=(y+m->oy+1)<<16 ||
     c->ccb_HDX!=1<<20 || c->ccb_VDY!=1<<16 || c->ccb_HDY || c->ccb_VDX ||
     role->t.face_plut[TEXT187_FACE_IX(m)]!=text164_color(pal,g->face) || role->t.shade_plut[1]!=(g->shadow?text164_color(pal,g->shadow):0) ||
     role->t.face_plut[0] || role->t.shade_plut[0])
    { S255(rt48_combo[11]++); rt_fatal("combo 1-bit CEL reference mismatch"); }
  S255(rt48_combo[10]++);
}
#endif
static int combo48_native(u_long *ot,const void *object,int x,int y,int u,int v,int w,int h,int tp,int clut)
{
  Combo48Role *role; Clut *pal;
#ifdef RT164_MONO_TEXT
  int b,j,kind=0,free_=-1,slot=-1,i,mask;
#else
  CCB *c;
  const Combo48Digit *d=0; const Hud45Asset *a=0;
  int b,j,kind=0,free_=-1,slot=-1,fresh,copy,rb,i;
#endif
#ifdef RT48_FORCE_FALLBACK
  return 0;
#endif
#ifdef RT164_MONO_TEXT
  if(((tp^control_floor_tpage)&0x19f)==0 && v==0)
    {
      if(u==65 && w==26 && h==10) kind=11;
      else if(u==0 && w==65 && h==10) kind=12;
    }
  if(!kind && (tp&0x19f)==0x8c)
    for(i=0;i<10;i++) if(u==combo164_digits[i].u && v==combo164_digits[i].v &&
      w==combo164_digits[i].w && h==combo164_digits[i].h) { kind=i+1; break; }
  mask=kind>10?TEXT164_LABELS+kind-11:TEXT164_DIGITS+kind-1;
#else
  if(((tp^control_floor_tpage)&0x19f)==0 && v==0)
    {
      if(u==65 && w==26 && h==10) { kind=11; a=&hud45_assets[47]; }
      else if(u==0 && w==65 && h==10) { kind=12; a=&hud45_assets[48]; }
    }
  if(!kind && (tp&0x19f)==0x8c)
    for(i=0;i<10;i++) if(u==combo48_digits[i].u && v==combo48_digits[i].v &&
      w==combo48_digits[i].w && h==combo48_digits[i].h) { kind=i+1; d=&combo48_digits[i]; break; }
#endif
  if(!kind) { S255(rt48_combo[19]++); return 0; }
  pal=find_clut((u_short)clut); if(!pal || CLUT_C(pal,0)) return 0;
  for(b=0;b<C48_BANKS;b++) if(combo48_bank[b].owner==ot) break;
  if(b==C48_BANKS)
    {
      for(b=0;b<C48_BANKS;b++) if(!combo48_bank[b].owner)
        { if(free_<0) free_=b; if(combo48_bank[b].last==ot) { free_=b; break; } }
      if(free_<0) return 0;
      b=free_; combo48_bank[b].owner=combo48_bank[b].last=ot;
      combo48_bank[b].used=0; combo48_owned++;
      if((u32)combo48_owned>rt48_combo[16]) rt48_combo[16]=combo48_owned;
    }
  for(j=0;j<C48_ROLES;j++) if(!(combo48_bank[b].used&(1u<<j)))
    { if(slot<0) slot=j; if(combo48_roles[b][j].object==object) { slot=j; break; } }
  if(slot<0) return 0;
  combo48_bank[b].used|=1u<<slot;
#ifdef RT164_MONO_TEXT
  role=&combo48_roles[b][slot];
  if(!role->valid || role->kind!=kind) S255(rt48_combo[12]++);
  if(role->t.valid && role->t.mask==mask && role->t.clut==clut && role->t.version==pal->ver) S255(rt48_combo[14]++);
  else S255(rt48_combo[13]++);
  text164_prepare(&role->t,mask,pal,clut);
  text164_at(&role->t,x,y);
  role->object=object;role->kind=kind;role->valid=1;
#ifdef RT48_CHECK
  combo164_check(role,x,y,u,v,w,h,tp,pal);
#endif
  text164_queue(ot,&role->t);S255(rt48_combo[8]++);
  rt48_combo[21]|=1u<<(kind-1);
  if(kind>10) S255(rt48_combo[17]++); else S255(rt48_combo[18]++);
  return 1;
#else
  role=&combo48_roles[b][slot];c=&role->cel;
  fresh=!role->valid || role->kind!=kind;
  copy=fresh || role->clut!=clut || role->version!=pal->ver;
  if(fresh)
    {
      memset(c,0,sizeof(*c));
      c->ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|(a?CCB_PACKED:0);
      c->ccb_SourcePtr=(CelData*)(a?((const u8*)hud45_words+a->offset):((const u8*)combo48_words+d->offset));
      c->ccb_PLUTPtr=role->colors; rb=a?a->rb:d->rb;
      c->ccb_PRE0=((u32)(h-1)<<6)|(a?(a->bpp==4?PRE0_BPP_4:PRE0_BPP_6):PRE0_BPP_4);
      c->ccb_PRE1=(a?0:((u32)(rb/4-2)<<PRE1_WOFFSET8_SHIFT))|(w-1)|PRE1_TLLSB_PDC0;
      c->ccb_HDX=1<<20; c->ccb_VDY=1<<16; c->ccb_PIXC=PIXC_OPAQUE;
      S255(rt48_combo[12]++);
    }
  if(copy)
    {
      for(i=0;i<32;i++)
        {
          u16 pc=0,color=0;
          if(i && (a?a->rep[i]:(i<16))) pc=CLUT_C(pal,a?a->rep[i]:i);
          if(pc) { color=psx2rgb(pc)&0x7fff; if(!color) color=1; }
          role->colors[i]=color;
        }
      role->clut=clut; role->version=pal->ver; S255(rt48_combo[13]++);
    }
  else S255(rt48_combo[14]++);
  c->ccb_XPos=x*65536;c->ccb_YPos=y*65536;c->ccb_NextPtr=0;c->ccb_Flags&=~CCB_LAST;
  role->object=object;role->kind=kind;role->valid=1;
#ifdef RT48_CHECK
  {
    CCB ref; int xx,yy,good=1; const u8 *src=(const u8*)c->ccb_SourcePtr;
    memset(&ref,0,sizeof(ref));place_ccb(&ref,x,y,x+w,y,x,y+h,w,h);
    if(c->ccb_XPos!=ref.ccb_XPos || c->ccb_YPos!=ref.ccb_YPos || c->ccb_HDX!=ref.ccb_HDX ||
       c->ccb_HDY!=ref.ccb_HDY || c->ccb_VDX!=ref.ccb_VDX || c->ccb_VDY!=ref.ccb_VDY ||
       c->ccb_HDDX!=ref.ccb_HDDX || c->ccb_HDDY!=ref.ccb_HDDY) good=0;
    for(yy=0;yy<h;yy++) for(xx=0;xx<w;xx++)
      {
        int index=a?coded143_index(src,a->bpp,a->w,xx,yy):(src[yy*d->rb+xx/2]>>(xx&1?0:4))&15;
        int original=a?a->rep[index]:font143_index(v-170+yy,u+xx);
        u16 pc=original?CLUT_C(pal,original):0;
        u16 expected=pc?(psx2rgb(pc)&0x7fff):0;
        if(pc && !expected) expected=1;
        if(role->colors[index]!=expected) good=0;
      }
    if(!good) { S255(rt48_combo[11]++); rt_fatal("combo CEL reference mismatch"); }
    S255(rt48_combo[10]++);
  }
#endif
  queue_cel(ot,c);S255(rt48_combo[8]++);
  rt48_combo[21]|=1u<<(kind-1);
  if(a) S255(rt48_combo[17]++); else S255(rt48_combo[18]++);
  return 1;
#endif
}
#ifdef RT48_CHECK
static void combo48_assert(int condition)
{
  if(!condition) { S255(rt48_combo[11]++);rt_fatal("combo pending-list assertion failed"); }
  S255(rt48_combo[20]++);
}
static void combo48_selftest(int tp,int clut)
{
  static int done,objects[8];static u_long a[4],b[4],d[4];
#ifdef RT164_MONO_TEXT
  OTab tables[4];Text164Cel saved_a,saved_b;
#define C48_SAVE_A() (saved_a=combo48_roles[0][0].t)
#define C48_SAVE_B() (saved_b=combo48_roles[1][0].t)
#define C48_SAME_A() (!memcmp(&saved_a,&combo48_roles[0][0].t,sizeof(saved_a)))
#define C48_SAME_B() (!memcmp(&saved_b,&combo48_roles[1][0].t,sizeof(saved_b)))
#else
  OTab tables[4];CCB saved_a,saved_b;u16 colors_a[32],colors_b[32];
#define C48_SAVE_A() (saved_a=combo48_roles[0][0].cel,memcpy(colors_a,combo48_roles[0][0].colors,sizeof(colors_a)))
#define C48_SAVE_B() (saved_b=combo48_roles[1][0].cel,memcpy(colors_b,combo48_roles[1][0].colors,sizeof(colors_b)))
#define C48_SAME_A() (!memcmp(&saved_a,&combo48_roles[0][0].cel,sizeof(saved_a)) && !memcmp(colors_a,combo48_roles[0][0].colors,sizeof(colors_a)))
#define C48_SAME_B() (!memcmp(&saved_b,&combo48_roles[1][0].cel,sizeof(saved_b)) && !memcmp(colors_b,combo48_roles[1][0].colors,sizeof(colors_b)))
#endif
  int old_count,old_objc,i;
  if(done) return;
  done=1;old_count=notabs;old_objc=nobjc_frame;memcpy(tables,otabs,sizeof(tables));
  combo48_assert(combo48_native(a+1,objects,11,12,65,0,26,10,tp,clut));
  C48_SAVE_A();
  for(i=1;i<6;i++) combo48_assert(combo48_native(a+1,objects+i,20+i,31,0,0,65,10,tp,clut));
  combo48_assert(!combo48_native(a+1,objects+6,77,88,65,0,26,10,tp,clut));
  combo48_assert(C48_SAME_A());
  combo48_assert(combo48_native(b+1,objects,3,4,0,0,65,10,tp,clut));
  C48_SAVE_B();
  combo48_assert(!combo48_native(d+1,objects,3,4,65,0,26,10,tp,clut));
  ClearOTag(a+2,1);combo48_assert(combo48_bank[0].owner==a+1 && combo48_bank[1].owner==b+1);
  ClearOTag(a+1,1);combo48_assert(!combo48_bank[0].owner && combo48_bank[1].owner==b+1);
  combo48_assert(combo48_native(d+1,objects,55,42,65,0,26,10,tp,clut));
  combo48_assert(C48_SAME_B());
  ClearOTag(d+1,1);ClearOTag(b+1,1);combo48_assert(combo48_owned==0);
  for(i=0;i<10;i++)
    {
#ifdef RT164_MONO_TEXT
      combo48_assert(combo48_native(a+1,objects,13,14,combo164_digits[i].u,combo164_digits[i].v,combo164_digits[i].w,combo164_digits[i].h,0x8c,clut));
#else
      const Combo48Digit *digit=&combo48_digits[i];
      combo48_assert(combo48_native(a+1,objects,13,14,digit->u,digit->v,digit->w,digit->h,0x8c,clut));
#endif
      ClearOTag(a+1,1);
    }
  combo48_assert(!combo48_native(a+1,objects,13,14,99,99,3,3,0,clut));
  memcpy(otabs,tables,sizeof(tables));notabs=old_count;nobjc_frame=old_objc;
  memset(combo48_roles,0,sizeof(combo48_roles));memset(combo48_bank,0,sizeof(combo48_bank));
}
#endif
#endif
int rt_combo48_draw(u_long *ot,const void *object,int x,int y,int scale_x,int scale_y,int flip,
                    int u,int v,int w,int h,int tp,int clut,const void *img)
{
  u32 start=rt_combo48_clock(),elapsed; int result=0;
  S255(rt48_combo[1]++);
#ifdef RT48_HIDE_COMBO
  S255(rt48_combo[2]++);result=1;
#else
#ifdef RT48_NATIVE_COMBO
#ifdef RT48_CHECK
  combo48_selftest(control_floor_tpage,clut);
#endif
  if(scale_x==0x100 && scale_y==0x100 && !flip)
    result=combo48_native(ot,object,x,y,u,v,w,h,tp,clut);
#endif
  if(!result)
    {
      int W=scale_x==0x100?w:(w<<8)/scale_x;
      int H=scale_y==0x100?h:(h<<8)/scale_y;
      S255(rt48_combo[9]++);
      result=rt_obj(ot,x,y,W,H,flip,u,v,w,h,tp,clut,img);
    }
#endif
  elapsed=rt_combo48_clock()-start;S255(rt48_combo[3]+=elapsed);
  if(elapsed>rt48_combo[4]) rt48_combo[4]=elapsed;
  return result;
}
