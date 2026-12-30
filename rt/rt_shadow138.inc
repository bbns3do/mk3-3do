/* Fighter silhouettes reuse resident packet data, one native CEL per player. */
volatile u32 rt138_shadows[16]={0x53313853};
static u16 grave138_shadow_plut[32];
static CCB *grave138_make_shadow(const void *img,int x,int y,int w,int h,int flip,int clutid)
{
  const CelRec *r;const u8 *src;CCB *c;int i,sh=h>>2;u32 id;
  rt138_shadows[1]++;
  if(!img || !rt214_mk3c(img) || sh<1){rt138_shadows[3]++;return 0;}
  id=(((u32)((const u8*)(img))[4]<<24)|((u32)((const u8*)(img))[5]<<16)|((u32)((const u8*)(img))[6]<<8)|((const u8*)(img))[7]);r=cel_get(id,&src);
  if(!r || h!=r->h){rt138_shadows[4]++;return 0;}
  if(x>=320 || y>=240 || x+w<=0 || y+sh<=0){rt138_shadows[5]++;return 0;}
  if(nobjc_frame>=NOBJC){rt138_shadows[6]++;return 0;}
#ifdef RT207_SHADOW_SOLID
#ifndef RT207_SHADOW_RGB
#define RT207_SHADOW_RGB 0x0842   /* v207 option: solid shadow colour (RGB555, very dark grey) */
#endif
  if(!grave138_shadow_plut[1])for(i=1;i<32;i++)grave138_shadow_plut[i]=RT207_SHADOW_RGB;
#else
  if(!grave138_shadow_plut[1])for(i=1;i<32;i++)grave138_shadow_plut[i]=1;
#endif
  c=&objc[nobjc];BG67_MARK(c,0);nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
  c->ccb_Flags=CEL_FLAGS;c->ccb_SourcePtr=(CelData*)src;c->ccb_PLUTPtr=grave138_shadow_plut;
  /* v257: CEL_BPP: the bosses' 6-bit pictures were read as 4-bit rows here, which run past their ends */
  c->ccb_PRE0=((u32)(r->h-1)<<6)|CEL_BPP(id);c->ccb_PRE1=(r->w-1)|PRE1_TLLSB_PDC0;
  /* Ignore source color after its transparency test, halve framebuffer RGB. */
#ifdef RT207_SHADOW_SOLID
  c->ccb_PIXC=0x1f001f00u;c->ccb_NextPtr=0;   /* v207 option: a solid shadow, as MK2 and SF2 draw theirs (no framebuffer read) */
#else
  c->ccb_PIXC=0x00810081u;c->ccb_NextPtr=0;
#endif
  place_ccb(c,(flip&1)?x+w:x,(flip&2)?y+sh:y,(flip&1)?x:x+w,(flip&2)?y+sh:y,(flip&1)?x+w:x,(flip&2)?y:y+sh,r->w,r->h);
  rt138_shadows[2]++;rt138_shadows[7]=id;rt138_shadows[8]=clutid;
  return c;
}

int rt_shadow138(u_long *ot,const void *img,int x,int y,int w,int h,int flip,int clutid)
{
  CCB *c=grave138_make_shadow(img,x,y,w,h,flip,clutid);
  if(c)queue_cel(ot,c);return c!=0;
}
