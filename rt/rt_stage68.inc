/* Static background blocks use the same native CELs and queue as rt_obj,
   without traversing the general HUD/effect/fighter dispatch. */
#ifdef RT68_NATIVE_BG
volatile u32 rt68_stage[16]={0x56363853,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
int rt_stage68(u_long *ot,int x,int y,int flip,int u,int v,int w,int h,int tpage,int clut)
{
  int hf=flip&1,vf=(flip>>1)&1,sw=w,sh=h,us=u,vs=v,x0,x1,y0,y2,k;
  TMemo *m;const T8Tile *t;CCB *c;
  rt68_stage[1]++;
  if(rt65_fatal || ((tpage>>7)&3)!=1 || nobjc_frame>=NOBJC)return 0;
  if(hf && --us<0){us=0;sw--;}
  if(vf && --vs<0){vs=0;sh--;}
  if(us+sw>255)sw--;
  if(vs+sh>255)sh--;
  if(sw<=0 || sh<=0)return 0;
  us+=hf;vs+=vf;
  if(rt66_outside(x,y,w,h)){rt68_stage[2]++;return 1;}
  m=tm_get(tpage,us,vs,sw,sh);
  if(!m || !m->t)return 0;
  t=m->t;k=T8IDX(t);
  x0=hf?x+w:x;x1=hf?x:x+w;y0=vf?y+h:y;y2=vf?y:y+h;
  c=&objc[nobjc];BG67_MARK(c,GRAVE123_FAR(k)?2:1);
  nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
  c->ccb_Flags=CEL_FLAGS;
  c->ccb_SourcePtr=(CelData*)t8_pixels(t);
  c->ccb_PLUTPtr=t8_plut(k<T8MAX?k:T8MAX-1,t->rep,(u_short)clut);
#ifdef RT68_KEY
  c->ccb_Width=k;c->ccb_Height=bg68_last_ver;
  rt68_keys[1]++;
#endif
  c->ccb_PRE0=((u32)(sh-1)<<6)|T216_BPP(t);
  c->ccb_PRE1=(u32)(sw-1)|PRE1_TLLSB_PDC0;
  c->ccb_PIXC=0x1f001f00u;
  place_ccb(c,x0,y0,x1,y0,x0,y2,sw,sh);
  px_t16+=sw*sh;queue_cel(ot,c);rt68_stage[3]++;
  return 1;
}

#ifdef RT168_TILES
/* v168: Bridge papers and leaves (v170: any stage's animated scenery, RT168_ANIMS). Their images name a stage tile directly
   (page, u, v), so they skip the texture memo and the persistent-cel cache,
   which miss on every animation step. Geometry matches rt_stage68. */
volatile u32 rt168_tiles[8]={0x54313638};
#ifdef RT182_PROBE
volatile u32 rt182_len[10];
#endif
static struct {const u16 *tpg;const T8Tile *t;} tile168[128];
static const u8 *tile168_bank;
extern void *RT168_ANIMS[];
/* The tile an image record names, cached by record. */
static const T8Tile *tile168_get(const u16 *tpg)
{
  u32 slot=(((u32)tpg>>3)^((u32)tpg>>10))&127;const T8Tile *t;
#ifdef RT198_PIT
  /* v198: a mulch image's slot points at its first record in the gore file */
  if(rt198_gore && (u32)tpg-(u32)(rt198_gore+PIT198_GORE_RECS_AT)<(u32)(48*PIT198_GORE_RECS))return (const T8Tile*)tpg;
#endif
  if(tile168_bank!=t8_blob){memset(tile168,0,sizeof(tile168));tile168_bank=t8_blob;}
  /* slot by address hash; the record pointer is checked */
  if(tile168[slot].tpg==tpg)return tile168[slot].t;
  t=t8_find(tpg[0],tpg[1],tpg[2]);if(!t || t->u!=tpg[1] || t->v!=tpg[2])return 0;
  tile168[slot].tpg=tpg;tile168[slot].t=t;
  rt168_tiles[2]++;return t;
}
#ifdef RT198_PIT
/* v198: the gore records are let go with the gore file: forget the pointers to them */
static void tile168_forget(void){memset(tile168,0,sizeof(tile168));}
#endif
/* alloc_vram_mem: a Bridge image that names a stage tile needs no texture slot. */
int rt168_known(const void *img){return t8_blob && tile168_get((const u16*)img)!=0;}
#ifdef RT198_PIT
static u16 *rt198_gore_plut(const T8Tile *,u_short);   /* rt_pit198.inc */
#endif
#ifdef RT201_SELPROG
/* v267: a fighter's square on the select screen: strips one under the other, each with its own 31 colours; never flipped or scaled.
   Its cels are kept from frame to frame, and made again only when it moves or its palette changes (picked: flash, then dim) */
#define SQ267_N 15
typedef struct {const T8Tile *t;int x,y;u32 clut,ver;CCB c[4];} Sq267;
static Sq267 *sq267s;static const u8 *sq267_bank;   /* from the pool: in the program they cost it a memory page */
static void sq267_cel(CCB *c,const T8Tile *p,int x,int y,int clut)
{
  int k=T8IDX(p);
  c->ccb_Flags=CEL_FLAGS;c->ccb_SourcePtr=(CelData*)t8_pixels(p);
  c->ccb_PLUTPtr=t8_plut(k<T8MAX?k:T8MAX-1,p->rep,(u_short)clut);
#ifdef RT68_KEY
  c->ccb_Width=k;c->ccb_Height=bg68_last_ver;
#endif
  c->ccb_PRE0=((u32)(p->h-1)<<6)|T216_BPP(p);c->ccb_PRE1=(u32)(p->w-1)|PRE1_TLLSB_PDC0;c->ccb_PIXC=0x1f001f00u;
  place_ccb(c,x,y,x+p->w,y,x,y+p->h,p->w,p->h);
}
static int sq267(u_long *ot,const T8Tile *t,int x,int y,int clut)
{
  int n=t->pad,i=SQ267_N,j,at;CCB *c;Clut *cl=find_clut((u_short)clut);u32 ver=cl?cl->ver:0;
#ifndef SQ267_NOMEM   /* test: as if there were none */
  /* v268: any memory: on a second visit, after a match and the title, only video memory is left */
  if(!sq267s)sq267s=(Sq267*)AllocMem(sizeof(Sq267)*SQ267_N,MEMTYPE_ANY);
#endif
  if(sq267s){
    if(sq267_bank!=t8_blob){memset(sq267s,0,sizeof(Sq267)*SQ267_N);sq267_bank=t8_blob;}
    for(i=0;i<SQ267_N && sq267s[i].t && sq267s[i].t!=t;i++);
  }
  if(i==SQ267_N || n>4){   /* no place to keep them: made each frame */
    for(j=0;j<n && nobjc_frame<NOBJC;j++){
      c=&objc[nobjc];BG67_MARK(c,1);nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
      sq267_cel(c,t+j,x,y+t[j].v-t->v,clut);px_t16+=t->w*t[j].h;queue_cel(ot,c);rt168_tiles[4]++;
    }
    return 1;
  }
  c=sq267s[i].c;
  if(sq267s[i].t!=t || sq267s[i].x!=x || sq267s[i].y!=y || sq267s[i].clut!=(u32)(clut&0xffff) || sq267s[i].ver!=ver || !ver){
    sq267s[i].t=t;sq267s[i].x=x;sq267s[i].y=y;sq267s[i].clut=(u32)(clut&0xffff);sq267s[i].ver=ver;
    for(j=0;j<n;j++){sq267_cel(&c[j],t+j,x,y+t[j].v-t->v,clut);if(j)c[j-1].ccb_NextPtr=&c[j];}
  }
  px_t16+=t->w*50;rt168_tiles[4]+=n;
  queue_cel(ot,&c[n-1]);at=(int)*ot-1;      /* the last one makes or joins the list's entry; the others go in front of it, as a chain */
  if(q[at].p==(void*)((u32)&c[n-1]|1u)){for(j=0;j<n-1;j++)c[j].ccb_Flags&=~CCB_LAST;q[at].p=(void*)((u32)c|1u);q[at].link+=(u32)(n-1)<<16;nn+=n-1;}
  return 1;
}
#endif
int rt168_tile(u_long *ot,const u16 *tpg,int x,int y,int flip,int w,int h,int clut)
{
  int hf=flip&1,vf=(flip>>1)&1,sw=w,sh=h,us,vs,x0,x1,y0,y2,k;
  const T8Tile *t;CCB *c;
  rt168_tiles[1]++;
#if defined(RT172_KNOCK) && defined(RT172_FORCE_THRU)
  {extern void *KNOCK_STBREAK1[];extern volatile u32 rt172[];
   if((u32)tpg-(u32)KNOCK_STBREAK1<96){rt172[6]+=((u32)tpg-(u32)KNOCK_STBREAK1<32)?1:0x10000;rt172[7]=((u32)(x&0xffff)<<16)|(u32)(y&0xffff);}}
#endif
  if(rt65_fatal || nobjc_frame>=NOBJC)return 0;
  t=tile168_get(tpg);
#ifdef RT172_KNOCK
  if(!t){rt168_tiles[6]++;return 1;}   /* the other stage's object: its bank is not resident */
#else
  if(!t)return 0;
#endif
#ifdef RT201_SELPROG
  if(t->pad>1){if(rt66_outside(x,y,w,h)){rt168_tiles[3]++;return 1;}return sq267(ot,t,x,y,clut);}
#endif
  us=t->u;vs=t->v;
  if(hf && --us<0){us=0;sw--;}
  if(vf && --vs<0){vs=0;sh--;}
  if(us+sw>255)sw--;
  if(vs+sh>255)sh--;
  if(sw<=0 || sh<=0 || sw>t->w || T8_BAD_HEIGHT(sh,t))return 0;
  if(rt66_outside(x,y,w,h)){rt168_tiles[3]++;return 1;}
#ifdef RT198_PIT
  if(!t8_pixels(t))return 1;      /* v198: a fall tile before the fall file is in */
  {int part,parts=t->pad?t->pad:1;  /* v198: a tile of more than 31 colours is drawn in parts */
  for(part=0;part<parts;part++,t++){
  if(nobjc_frame>=NOBJC)return 1;
#endif
  k=T8IDX(t);
  x0=hf?x+w:x;x1=hf?x:x+w;y0=vf?y+h:y;y2=vf?y:y+h;
  c=&objc[nobjc];BG67_MARK(c,1);
  nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
  c->ccb_Flags=CEL_FLAGS;
  c->ccb_SourcePtr=(CelData*)t8_pixels(t);
#ifdef RT198_PIT
  if(rt198_gore && (u32)t-(u32)rt198_gore<(u32)PIT198_GORE_BYTES)c->ccb_PLUTPtr=rt198_gore_plut(t,(u_short)clut);
  else
#endif
  c->ccb_PLUTPtr=t8_plut(k<T8MAX?k:T8MAX-1,t->rep,(u_short)clut);
#ifdef RT68_KEY
  c->ccb_Width=k;c->ccb_Height=bg68_last_ver;
#endif
#ifdef RT198_PIT
  c->ccb_PRE0=((u32)(sh-1)<<6)|(t->pad2==4?PRE0_BPP_4:stage62_bpp);   /* v198: a 4-bit fall or gore tile */
#else
  c->ccb_PRE0=((u32)(sh-1)<<6)|T216_BPP(t);
#endif
  c->ccb_PRE1=(u32)(sw-1)|PRE1_TLLSB_PDC0;
  c->ccb_PIXC=0x1f001f00u;
  place_ccb(c,x0,y0,x1,y0,x0,y2,sw,sh);
  px_t16+=sw*sh;queue_cel(ot,c);rt168_tiles[4]++;
#ifdef RT198_PIT
  }}
#endif
  return 1;
}
#endif
#endif
