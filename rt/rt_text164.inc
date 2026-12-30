/* V164: white combat text as coded 1-bit CELs.
   Announcements, combo digits, the HITS/DAMAGE labels and fighter names share
   one 1-bit face mask per asset (tools/make_text164.py). Text with a shadow is
   drawn as two CCBs that read the same mask: the shadow at +1,+1 in the live
   colour of the shadow index, then the face in the live colour of the face
   index. Both colours are read from the current palette, so fades and flashes
   still apply. Each CCB has its own two-colour PLUT. */
/* magic, face CELs, shadow CELs, palette builds, palette hits, failures,
   checks, checked pixels, scaled placements */
volatile u32 rt164[12]={0x53313634};
#ifdef RT164_MONO_TEXT
#ifdef RT187_AA_TEXT
/* v187: the build's fighters' text as coded 2-bit masks with the arcade's
   antialiased edges (tools/make_text187.py); other fighters' text is blank */
#ifdef RT216_PTEXT
#include "text216_prog.h"   /* v228: made for this program's fighters by tools/build_windows.py */   /* v216: the same masks as packed CELs (tools/pack_text216.py) */
#else
#include "native_text187_data.h"
#endif
#else
#include "native_text164_data.h"
#define TEXT187_BPP2(m) 0
#endif
#define TEXT187_PRE0(m) (((u32)((m)->h-1)<<6)|(TEXT187_BPP2(m)?PRE0_BPP_2:PRE0_BPP_1))
#define TEXT187_FACE_IX(m) (TEXT187_BPP2(m)?3:1)   /* the PLUT entry that holds the face colour */
/* Face PLUT: a 2-bit mask's entries 1..3 are the group's levels (lv[0], lv[1],
   face); a 1-bit mask uses entry 1.  COLOR(index) gives the live colour.
   A shadow PLUT repeats the shadow colour in every entry the mask uses. */
#ifdef RT187_AA_TEXT
#define TEXT187_FACE(plut,m,g,COLOR) do{ if(TEXT187_BPP2(m)){(plut)[1]=COLOR((g)->lv[0]);(plut)[2]=COLOR((g)->lv[1]);(plut)[3]=COLOR((g)->face);} \
                                         else (plut)[1]=COLOR((g)->face); }while(0)
#else
#define TEXT187_FACE(plut,m,g,COLOR) do{ (void)(m); (plut)[1]=COLOR((g)->face); }while(0)
#endif
#define TEXT187_SHADE(plut,m,c) do{ (plut)[1]=(c); if(TEXT187_BPP2(m))(plut)[2]=(plut)[3]=(c); }while(0)
#ifdef TEXT216_PACKED
#define TEXT216_PK(m) (!(m)->wpr)   /* v216: a packed mask (tools/pack_text216.py) */
#else
#define TEXT216_PK(m) 0
#endif
#define TEXT164_FLAGS (CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE)
/* One drawable text item: a face CCB, an optional shadow CCB and their PLUTs.
   Coded 1-bit cels use PLUT entries 0 and 1; eight entries match the tested
   1-bit FPS meter layout. */
typedef struct { CCB face,shade; u16 face_plut[8],shade_plut[8]; u32 version; int clut,mask,valid; } Text164Cel;

static u16 text164_color(Clut *pal,int index)
{
  u16 pc=CLUT_C(pal,index),color;
  if(!pc)return 0;
  color=psx2rgb(pc)&0x7fff;
  return color?color:1;
}
static void text164_ccb(CCB *c,const Text164Mask *m,u16 *plut)
{
  memset(c,0,sizeof(*c));
  c->ccb_Flags=TEXT164_FLAGS|(TEXT216_PK(m)?CCB_PACKED:0);
  c->ccb_SourcePtr=(CelData*)(text164_words+m->offset);
  c->ccb_PLUTPtr=plut;
  c->ccb_PRE0=TEXT187_PRE0(m);
  c->ccb_PRE1=((u32)(m->wpr-2)<<PRE1_WOFFSET8_SHIFT)|(m->w-1)|PRE1_TLLSB_PDC0;
  c->ccb_HDX=1<<20;c->ccb_VDY=1<<16;c->ccb_PIXC=PIXC_OPAQUE;
}
/* Prepare (or reuse) both CCBs for one mask and palette. Returns 0 when the
   palette is missing. */
static int text164_prepare(Text164Cel *t,int mask,Clut *pal,int clut)
{
  const Text164Mask *m=&text164_masks[mask];
  const Text164Group *g=&text164_groups[m->group];
  if(!pal){S255(rt164[5]++);return 0;}
  if(!t->valid || t->mask!=mask)
    {
      text164_ccb(&t->face,m,t->face_plut);
      text164_ccb(&t->shade,m,t->shade_plut);
      memset(t->face_plut,0,sizeof(t->face_plut));memset(t->shade_plut,0,sizeof(t->shade_plut));
      t->mask=mask;t->valid=1;t->version=~pal->ver;
    }
  if(t->version!=pal->ver || t->clut!=clut)
    {
#define T187C(i) text164_color(pal,(i))
      TEXT187_FACE(t->face_plut,m,g,T187C);
#undef T187C
      TEXT187_SHADE(t->shade_plut,m,g->shadow?text164_color(pal,g->shadow):0);
      t->version=pal->ver;t->clut=clut;S255(rt164[3]++);
    }
  else S255(rt164[4]++);
  return 1;
}
/* Place one CCB of a mask. (x0,y0)-(x1,y1)-(x2,y2) is the box of the whole
   aw x ah source asset, as passed to place_ccb for the 4-bit CEL; the crop
   offset is applied with the same per-texel increments, so a scaled or
   mirrored mask covers exactly the texels it covered in the full asset.
   d moves the CCB by d source texels right and down (1 for the shadow),
   which is one screen pixel for unscaled text. */
static void text164_place(CCB *c,const Text164Mask *m,int x0,int y0,int x1,int y1,int x2,int y2,int aw,int ah,int d)
{
  if(x1-x0==aw && y1==y0 && x2==x0 && y2-y0==ah)
    {
      c->ccb_XPos=(x0+m->ox+d)<<16;c->ccb_YPos=(y0+m->oy+d)<<16;
      c->ccb_HDX=1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
      return;
    }
  place_ccb(c,x0,y0,x1,y1,x2,y2,aw,ah);
  c->ccb_XPos+=(m->ox+d)*(c->ccb_HDX>>4)+(m->oy+d)*c->ccb_VDX;
  c->ccb_YPos+=(m->ox+d)*(c->ccb_HDY>>4)+(m->oy+d)*c->ccb_VDY;
  S255(rt164[8]++);
}
/* Unscaled placement of both CCBs at the original asset origin. */
static void text164_at(Text164Cel *t,int x,int y)
{
  const Text164Mask *m=&text164_masks[t->mask];
  t->face.ccb_XPos=(x+m->ox)<<16;t->face.ccb_YPos=(y+m->oy)<<16;
  t->shade.ccb_XPos=(x+m->ox+1)<<16;t->shade.ccb_YPos=(y+m->oy+1)<<16;
}
/* Queue the shadow after the face: OT runs draw newest first, so the shadow
   is drawn underneath. */
static void text164_queue(u_long *ot,Text164Cel *t)
{
  const Text164Group *g=&text164_groups[text164_masks[t->mask].group];
  t->face.ccb_NextPtr=0;t->face.ccb_Flags&=~CCB_LAST;
  queue_cel(ot,&t->face);rt164[1]++;
  if(g->shadow && t->shade_plut[1])
    {t->shade.ccb_NextPtr=0;t->shade.ccb_Flags&=~CCB_LAST;queue_cel(ot,&t->shade);rt164[2]++;}
}
static int text164_bit(int mask,int x,int y)
{
  const Text164Mask *m=&text164_masks[mask];
#ifdef TEXT216_PACKED
  if(TEXT216_PK(m))rt_fatal("v216: packed text has no bit check (build the checks with --no-ptext216)");
#endif
  x-=m->ox;y-=m->oy;
  if(x<0 || y<0 || x>=m->w || y>=m->h)return 0;
  if(TEXT187_BPP2(m))return (int)((text164_words[m->offset+y*m->wpr+(x>>4)]>>(30-2*(x&15)))&3u)!=0;
  return (int)((text164_words[m->offset+y*m->wpr+(x>>5)]>>(31-(x&31)))&1u);
}
/* Reference check: a source pixel with palette index ix must be lit exactly
   when ix is in the group's lit set. Used by the existing *_CHECK builds. */
static int text164_expect(int mask,int ix)
{
  const Text164Group *g=&text164_groups[text164_masks[mask].group];
  return ix<32?(int)((g->on_lo>>ix)&1u):ix<64?(int)((g->on_hi>>(ix-32))&1u):0;
}
static void text164_verify(int mask,int x,int y,int ix)
{
#ifdef RT187_AA_TEXT
  if(!TEXT187_BPP2(&text164_masks[mask])){S255(rt164[9]++);return;}   /* an absent fighter's text, blank on purpose */
#endif
  if(text164_bit(mask,x,y)!=text164_expect(mask,ix)){S255(rt164[5]++);rt_fatal("1-bit text mask mismatch");}
  S255(rt164[7]++);
}
#endif
