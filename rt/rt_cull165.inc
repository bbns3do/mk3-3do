/* v165: Graveyard scenery cells ship with their never-visible pixels removed
   (tools/make_cull165.py). The removal holds while every plane sits inside the
   envelope the tool assumed and the occluding planes have no transparent
   colours. This checks that once per frame; when it does not hold, each
   trimmed cell is followed by its patch CEL, which restores the cell exactly. */
#ifdef RT165_CULL
#ifdef RT216_GTILE4
#ifdef RT139_STATIC
#error "v216k: the 4-bit tile bank is built for the shared far layer only"
#endif
#include "grave216t_cull.h"
#else
#include "grave165_cull.h"
#endif
/* magic, checks, accepted, stale planes, key out of range, plane outside the
   envelope, palette with a transparent colour, patch CELs drawn, last w1 */
volatile u32 rt165[12]={0x43313635};
/* per plane 2..6: lowest and highest deviation seen from the model (offset by 1000) */
volatile u32 rt165_dev[10]={1000,1000,1000,1000,1000,1000,1000,1000,1000,1000};
/* heap, so the CCBs do not add to the program's page count */
static CCB *grave165_cels;
static u32 grave165_queued[GRAVE165_COUNT];
static signed char grave165_index[2][GRAVE127_GROUPS];
static u32 grave165_palver[GRAVE127_PALS];
static u8 grave165_palok[GRAVE127_PALS],grave165_palset[GRAVE127_PALS],grave165_ready;
static const Grave135Prim *grave165_row;
static u32 grave165_stamp;
static int grave165_state;
static void grave165_init(void)
{
  int k;
  for(k=0;k<GRAVE127_GROUPS;k++)grave165_index[0][k]=grave165_index[1][k]=-1;
  for(k=0;k<GRAVE165_COUNT;k++){
    const Grave165Patch *g=&grave165_patch[k];
    if(g->w && g->cell<GRAVE127_GROUPS)grave165_index[g->far][g->cell]=(signed char)k;
  }
  grave165_cels=(CCB*)AllocMem(sizeof(CCB)*GRAVE165_COUNT,MEMTYPE_ANY);
  if(!grave165_cels)rt_fatal("v165 patch CEL allocation");
  memset(grave165_cels,0,sizeof(CCB)*GRAVE165_COUNT);
  grave165_ready=1;
}
/* A zero colour in an index that an occluding cell draws would make that
   pixel transparent, so the cover would no longer be complete. */
static int grave165_palettes(void)
{
  static u32 seen_ver=0xffffffffu,seen_rev;static int seen_ok;
  int pi,j;
  /* Every palette change bumps clut_ver; scenery palette slots change with stage75_all_revision. */
  if(seen_ver==clut_ver && seen_rev==stage75_all_revision)return seen_ok;
  seen_ver=clut_ver;seen_rev=stage75_all_revision;seen_ok=0;
  {
    /* palette slots only change with stage75_all_revision */
    static Clut *slot[GRAVE127_PALS];static u32 slot_rev=0xffffffffu;
    if(slot_rev!=stage75_all_revision){
      for(pi=0;pi<GRAVE127_PALS;pi++)slot[pi]=(grave165_used[pi][0]|grave165_used[pi][1])?find_clut(grave127_palette[pi].id):0;
      slot_rev=stage75_all_revision;
    }
  for(pi=0;pi<GRAVE127_PALS;pi++){
    const u32 *m=grave165_used[pi];Clut *cl;
    if(!m[0] && !m[1])continue;
    cl=slot[pi];
    if(!cl)cl=slot[pi]=find_clut(grave127_palette[pi].id);
    if(!cl || !cl->used)return 0;
    if(!grave165_palset[pi] || grave165_palver[pi]!=cl->ver){
      int ok=1;
      /* A fading CLUT gives every entry but the first the STP bit (fade1), so
         it has no zero colour; occluders never draw entry 0 (grave165_used). */
      if(!cl->fsrc){
        for(j=0;j<64 && ok;j++)if(((m[j>>5]>>(j&31))&1) && !(j<cl->n?cl->c[j]:0))ok=0;
      }else if(m[0]&1)ok=CLUT_C(cl,0)!=0;
      grave165_palok[pi]=(u8)ok;grave165_palver[pi]=cl->ver;grave165_palset[pi]=1;
    }
    if(!grave165_palok[pi])return 0;
  }
  }
  seen_ok=1;
  return 1;
}
/* p is any plane's prim; its six siblings were written by the same list build. */
static int grave165_ok(const Grave135Prim *p)
{
  const Grave135Prim *row=p-(p->plane-1);
  int k,w1,bad=0;
  if(!grave165_ready)grave165_init();
  if(row==grave165_row && row[0].stamp==grave165_stamp)return grave165_state;
  grave165_row=row;grave165_stamp=row[0].stamp;grave165_state=0;rt165[1]++;
  for(k=0;k<6;k++)if(row[k].stamp!=row[0].stamp || row[k].plane!=k+1){rt165[3]++;return 0;}
  w1=row[0].worldx;rt165[9]=(u32)w1;
  if(w1<GRAVE165_KEY_LO || w1>GRAVE165_KEY_HI){rt165[4]++;return 0;}
#ifdef RT139_STATIC
  for(k=1;k<5;k++){
#else
  for(k=1;k<6;k++){
#endif
    const int *m=grave165_model[k-1];
    int d=row[k].worldx-(((w1*m[0])>>16)+m[1]);
    if(rt165_dev[2*k-2]==1000 || (u32)(d+1000)<rt165_dev[2*k-2])rt165_dev[2*k-2]=(u32)(d+1000);
    if(rt165_dev[2*k-1]==1000 || (u32)(d+1000)>rt165_dev[2*k-1])rt165_dev[2*k-1]=(u32)(d+1000);
    if(row[k].worldy!=row[0].worldy || d<m[2] || d>m[3])bad=1;
  }
  if(bad){rt165[5]++;return 0;}
  if(!grave165_palettes()){rt165[6]++;return 0;}
#ifdef RT165_FORCE_PATCH
  rt165[7]++;return 0;   /* test: always draw the patch CELs */
#endif
  grave165_state=1;rt165[2]++;
  return 1;
}
/* Called straight after a scenery cell is queued: when the removal does not
   hold, queue the removed pixels with the cell's own palette and blend. */
#ifdef RT208_VCLIP
static int grave208_ctop(int cell);   /* rt_grave127.inc */
#endif
static void grave165_after(int far,int cell,const CCB *c,void *plut,int ok)
{
  const Grave165Patch *g;CCB *d;int k;
  if(ok || cell<0 || cell>=GRAVE127_GROUPS)return;
  k=grave165_index[far][cell];
  if(k<0)return;
  g=&grave165_patch[k];d=&grave165_cels[k];
  if(grave165_queued[k]==frame_no+1)cel_flush();
  d->ccb_Flags=RT215_SCENE(CEL_FLAGS);d->ccb_SourcePtr=(CelData*)(t8_blob+g->offset);d->ccb_PLUTPtr=plut;
  d->ccb_PRE0=((u32)(g->h-1)<<6)|(g->bpp==4?PRE0_BPP_4:PRE0_BPP_6);d->ccb_PRE1=(g->w-1)|PRE1_TLLSB_PDC0;
  d->ccb_PIXC=c->ccb_PIXC;
#ifdef RT208_VCLIP
  /* v208: a cell drawn from its first visible row sits lower by the rows it skipped; its patch
     keeps the cell's own origin (the patch is not clipped, so it reads its rows in full) */
  grave135_place(d,(int)(c->ccb_XPos>>16)+g->dx,(int)(c->ccb_YPos>>16)+g->dy-(far?0:grave208_ctop(cell)));
#else
  grave135_place(d,(int)(c->ccb_XPos>>16)+g->dx,(int)(c->ccb_YPos>>16)+g->dy);
#endif
  d->ccb_Flags&=~CCB_LAST;d->ccb_NextPtr=0;
  if(bg150_active)bg150_emit(d);
  else {if(blast)blast->ccb_NextPtr=d;else bfirst=d;blast=d;}
  grave165_queued[k]=frame_no+1;rt165[8]++;
#ifdef RT_FPS
  m_cels++;
#endif
}
#endif
