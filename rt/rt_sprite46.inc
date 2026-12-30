/* Native CEL stubs never require synthetic VRAM allocation. */
/* magic, preparations, submissions, lazy allocations, source rejects,
   checked submissions, failures, forced fallbacks, geometry mask,
   allocation self-checks, actual legacy stub allocations, spare */
volatile u32 rt46_sprite[12]={0x56343653,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT46_NATIVE_SPRITES
static u32 sprite46_id;   /* v225: the cel sprite46_get found */
static const CelRec *sprite46_get(const void *image,int w,int h,const u8 **pixels)
{
  u32 id;
  u32 offset;
  int chunk;
  const CelSet *set;
  const CelRec *r;
  if(!image || !rt214_mk3c(image)) return 0;
  id=(((u32)((const u8*)(image))[4]<<24)|((u32)((const u8*)(image))[5]<<16)|((u32)((const u8*)(image))[6]<<8)|((const u8*)(image))[7]);
  if((id>>16)>=NCSET) return 0;
  sprite46_id=id;
  set=cset[id>>16];
  if(!set || !set->rec || (int)(id&65535)>=set->n) return 0;
  r=CREC(set,id&65535); chunk=r->o_hi>>8;
  offset=((u32)(r->o_hi&255)<<16)|r->o_lo;
  if(chunk>=NCCH || !set->chunk[chunk] || offset>=(u32)set->csize[chunk]) return 0;
  *pixels=set->chunk[chunk]+offset;
  return (!w && !h) || (w>0 && h>0 && r->w==w && r->h==h) ? r : 0;
}
int rt_sprite46_source(const void *image,int w,int h)
{
  const u8 *pixels;
  if(w<=0 || h<=0 || w>253 || h>254) return 0;
  return sprite46_get(image,w,h,&pixels)!=0;
}
int rt_sprite46_size(const void *image,int *w,int *h)
{
  const u8 *pixels;
  const CelRec *r=sprite46_get(image,0,0,&pixels);
  if(!r) return 0;
  *w=r->w; *h=r->h; return 1;
}
extern int rt_obj(u_long *,int,int,int,int,int,int,int,int,int,int,int,const void *);
#ifdef RT46_CHECK_SPRITES
static void sprite46_check(const CCB *c,const CelRec *r,const u8 *pixels,
                           int x,int y,int sx,int sy,int flip,int clut)
{
  Clut *pal=find_clut((u_short)clut);
  int i,dx=(flip&1)?-sx:sx,dy=(flip&2)?-sy:sy;
  int left=x+((flip&1)?sx:0),top=y+((flip&2)?sy:0);
  int good=pal && (const void*)c->ccb_SourcePtr==(const void*)pixels &&
    c->ccb_XPos==left*65536 && c->ccb_YPos==top*65536 &&
    c->ccb_HDX==(dx*1048576)/r->w && c->ccb_VDY==(dy*65536)/r->h &&
    c->ccb_HDY==0 && c->ccb_VDX==0 && c->ccb_HDDX==0 && c->ccb_HDDY==0 &&
    c->ccb_PRE0==(((u32)(r->h-1)<<6)|PRE0_BPP_6) &&
    c->ccb_PRE1==((u32)(r->w-1)|PRE1_TLLSB_PDC0) && c->ccb_PIXC==PIXC_OPAQUE;
  if(good) for(i=0;i<32;i++)
    {
      u16 pc=(i && r->rep[i]) ? CLUT_C(pal,r->rep[i]) : 0;
      u16 expected=pc ? psx2rgb(pc)&0x7fff : 0;
      if(pc && !expected) expected=1;
      if(((const u16*)c->ccb_PLUTPtr)[i]!=expected) { good=0; break; }
    }
  if(!good) { S255(rt46_sprite[6]++); rt_fatal("native sprite geometry/palette mismatch"); }
  S255(rt46_sprite[5]++);
}
#endif
int rt_sprite46_draw(u_long *ot,const void *image,int x,int y,int sx,int sy,
                     int flip,int w,int h,int clut)
{
  const u8 *pixels;
  const CelRec *r=sprite46_get(image,w,h,&pixels);
#ifdef RT225_ROSTER
  int spear;
#endif
#if defined(RT225_ROSTER) && !defined(RT46_CHECK_SPRITES)
  /* v227: a shorter image (Sheeva's ground pound, chop_off_his_height: the victim is moved down and his
     height cut by as much, so his feet go into the ground): the frame's first h rows, below */
  if(!r && sx==w && sy==h && h>0) { r=sprite46_get(image,0,0,&pixels); if(r && r->w!=w) r=0; if(r && r->h<h) sy=h=r->h; }   /* (v228: or taller by a little: Sektor's crusher's bar) */
#endif
#ifdef RT225_ROSTER
  /* v228: Smoke's spear (250 wide): stored mirrored and unpacked, so its first columns can be cut off at his chest */
  if(!r && (sprite46_id>>16)==14 && w>0) { r=sprite46_get(image,0,0,&pixels); if(r && (r->w!=250 || w>250)) r=0; }
  spear=r && (sprite46_id>>16)==14 && r->w==250; if(spear) { flip^=1; if(sx!=w || sy!=h || nobjc_frame>=NOBJC || !cel_ready()) return 1; }
#endif
  if(!r) { S255(rt46_sprite[4]++); return 0; }
#ifdef RT46_FORCE_FALLBACK
  S255(rt46_sprite[7]++); return 0;
#endif
#if defined(RT225_ROSTER) && !defined(RT46_CHECK_SPRITES)
  /* v225: unscaled (nearly every sprite): the cel rt_obj's direct branch would build, without finding the
     frame a second time or asking the HUD, glyph and tile paths about it. The larger frames, whose
     synthetic UVs rt_obj trims, and the TOASTY picture's size still go there */
  if(sx==w && sy==h && w<=252 && h<=253 && !(w==78 && h==70) && nobjc_frame<NOBJC && cel_ready())
    {
      CCB *c=&objc[nobjc];int hf=flip&1,vf=(flip>>1)&1;
      BG67_MARK(c,0);nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
      rt109[26]++;rt109[28]|=1u<<((sprite46_id>>16)&31u);
#ifdef RT216_FINISH
      rt225_drawn[sprite46_id>>16]=(u8)(r->o_hi>>8);
#endif
      c->ccb_Flags=CEL_FLAGS;
      c->ccb_SourcePtr=(CelData*)pixels;
      c->ccb_PLUTPtr=cel_plut_id(sprite46_id,r,(u_short)clut);
      c->ccb_PRE0=((u32)(h-1)<<6)|CEL_BPP(sprite46_id);
      c->ccb_PRE1=(u32)(w-1)|PRE1_TLLSB_PDC0;
      if(spear) { c->ccb_Flags&=~CCB_PACKED; c->ccb_PRE1|=30u<<PRE1_WOFFSET8_SHIFT; }
      c->ccb_PIXC=0x1F001F00u;
      c->ccb_XPos=(hf?x+w:x)<<16;c->ccb_YPos=(vf?y+h:y)<<16;
      c->ccb_HDX=hf?-(1<<20):1<<20;c->ccb_HDY=0;
      c->ccb_VDX=0;c->ccb_VDY=vf?-(1<<16):1<<16;
      c->ccb_HDDX=0;c->ccb_HDDY=0;
      px_p6+=w*h;st_cel++;
      queue_cel(ot,c);
      S255(rt46_sprite[2]++);rt46_sprite[8]|=1u<<(flip&3);
      return 1;
    }
#endif
  /* Interior synthetic UVs express a full frame for every flip. They are
     consumed only by the existing direct CEL branch, without a VRAM lookup. */
  if(!rt_obj(ot,x,y,sx,sy,flip,2,1,w,h,0,clut,image)) return 0;
#ifdef RT46_CHECK_SPRITES
  sprite46_check(&objc[(nobjc-1)&(NOBJC-1)],r,pixels,x,y,sx,sy,flip,clut);
#endif
  S255(rt46_sprite[2]++);
  rt46_sprite[8]|=1u<<(flip&3);
  if(sx!=w || sy!=h) rt46_sprite[8]|=16;
  return 1;
}
#ifdef RT225_ROSTER
/* v236: the rings of one fighter (rt/ring236.h), dx, dy from the world to the screen. What a picture's cel needs is kept
   while the file's cels, the palette and its version stay the same */
#include "ring236.h"
#ifdef RT216_FINISH
#define PL6_236(cs) ((cs)->pl6!=0)
#else   /* the select program: no kept palettes */
#define PL6_236(cs) 0
#endif
int rt236_rings(u_long *ot,int side,int dx,int dy,int clut)
{
  static struct { const u8 *pixels; u16 *plut; u32 pre0,pre1; int f; } k5[5];
  static CCB ring[2][3][5]; static u8 turn[2],ready;   /* the last two lists may still be drawn: three sets a side */
  CCB *cc,*last=0,*prev=0; int n=0,nr; u8 ord[5];
  static const void *kset,*kchunk; static u32 kver; static int kclut=-1,kok;
  const RING236 *g=rt236_ring[side];CelSet *cs;Clut *cl;int b;u32 now=(u32)present_count+1;
  if(!cel_ready()) return 1;
  if(!ready)
    { int s; for(s=0;s<30;s++) { cc=&ring[0][0][0]+s; memset(cc,0,sizeof(*cc)); cc->ccb_PIXC=0x1F001F00u; cc->ccb_VDY=1<<16; } ready=1; }
  if(++turn[side]==3) turn[side]=0;
  cc=ring[side][turn[side]];
  cs=cset[*(const u8*)rt236_puff[0].img=='M'?((const u8*)rt236_puff[0].img)[5]:0];
  cl=find_clut((u_short)clut);
  if(!cs || !cs->rec || !cl) return 1;
  if(kset!=(void*)cs->rec || kchunk!=(void*)cs->chunk[0] || kclut!=clut || kver!=cl->ver || !cl->ver || !PL6_236(cs))
    { kset=cs->rec;kchunk=cs->chunk[0];kclut=clut;kver=cl->ver;kok=0; }
  /* in the order the game's list had them: the lower ring in front */
  { int i,k,j; long yy[5];
    for(i=k=0;i<5;i++) if(g[i].age>=0)
      { long v=g[i].y-((long)rt236_puff[g[i].age>>2].oy<<16);
        for(j=k++;j>0 && yy[j-1]<v;j--) { yy[j]=yy[j-1]; ord[j]=ord[j-1]; }
        yy[j]=v; ord[j]=(u8)i; }
    nr=k; }
  for(b=0;b<nr;b++)
    {
      const RING236 *g=rt236_ring[side]+ord[b];
      const PUFF236 *p; CCB *c; int i=g->age>>2,x,y;
      p=&rt236_puff[i];
      x=(int)(g->x>>16)-(g->flip?p->w-p->ox:p->ox)+dx; y=(int)(g->y>>16)-p->oy+dy;
      if(x>=320 || y>=240 || x+p->w<=0 || y+p->h<=0) continue;
      if(!(kok>>i&1))
        {
          const CelRec *r=sprite46_get(p->img,p->w,p->h,&k5[i].pixels);
          if(!r) continue;
          k5[i].f=(int)(sprite46_id&0xffff);
          k5[i].plut=cel_plut_id(sprite46_id,r,(u_short)clut);
          k5[i].pre0=((u32)(p->h-1)<<6)|CEL_BPP(sprite46_id); k5[i].pre1=(u32)(p->w-1)|PRE1_TLLSB_PDC0;
#ifdef RT216_FINISH
          rt225_drawn[sprite46_id>>16]=(u8)(r->o_hi>>8);
#endif
#ifdef RT216_FINISH
          if(cs->pl6 && cl->ver && k5[i].plut==cs->pl6[k5[i].f]) kok|=1<<i;
#endif
        }
#ifdef RT216_FINISH
      else cs->pl6used[k5[i].f]=now;
#endif
      c=cc++;
      c->ccb_Flags=CEL_FLAGS;
      c->ccb_SourcePtr=(CelData*)k5[i].pixels; c->ccb_PLUTPtr=k5[i].plut;
      if(g->flip) { c->ccb_XPos=(x+p->w)<<16; c->ccb_HDX=-(1<<20); } else { c->ccb_XPos=x<<16; c->ccb_HDX=1<<20; }
      c->ccb_YPos=y<<16; c->ccb_PRE0=k5[i].pre0; c->ccb_PRE1=k5[i].pre1;
      if(!last) last=c; else c->ccb_NextPtr=prev;
      prev=c; n++;
    }
  if(!last) return 1;
  /* the first ring goes in as any cel; the others, linked in front of it here, join its run at once */
  queue_cel(ot,last);
  if(n>1)
    {
      int at=(int)*ot-1;
      if(at>=0 && at<NQ && q[at].tail && (CCB*)((u32)q[at].p&~1u)==last)
        { q[at].p=(void*)((u32)prev|1u);q[at].link+=(u32)(n-1)<<16;nn+=n-1;rt163[1]+=(u32)(n-1);rt163[3]+=(u32)(n-1); }
    }
  return 1;
}
#endif
#endif
