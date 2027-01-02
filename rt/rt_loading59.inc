/* Prebuilt packed loading views; source indices and live palettes are exact. */
volatile u32 rt59_native[16]={0x5635394e,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#if defined(RT59_NATIVE) && !defined(RT201_FIGHT)   /* v273: (src/mkinit.c: no such message in a fight program) */
#include "native_loading59.h"
extern const unsigned char *rt_origin(const void *);
static struct { u16 colors[32]; u32 version; int clut,semi,valid;u16 masked[2][32]; } loading59_palette[3];
#ifdef RT59_CHECK
static void loading59_check(const Loading59Asset *a,const VEnt *e,int clut,int semi)
{
  Clut *pal=find_clut((u_short)clut);int pass,x,y,k;
  for(pass=a->first;pass<a->first+a->count;pass++){
    const Loading59Pass *p=&loading59_passes[pass];const u8 *data=(const u8*)loading59_words+p->offset;
    for(y=0;y<a->h;y++)for(x=0;x<a->w;x++){
      int original=e->src[(a->v+y)*e->w*2+a->u+x],slot=0,index=coded143_index(data,p->bpp,a->w,x,y);u16 pc,c;
      for(k=1;k<32;k++)if(p->rep[k] && p->rep[k]==original)slot=k;
      pc=slot?CLUT_C(pal,original):0;c=pc?psx2rgb(pc):0;if(pc && !(c&0x7fff))c|=1;if(!semi)c&=0x7fff;
      if(index!=slot || loading59_palette[pass].colors[index]!=c){rt59_native[9]++;rt_fatal("coded loading source mismatch");}rt59_native[14]++;
    }
  }rt59_native[10]++;
}

#endif
static int loading59_draw(VEnt *e,int u,int v,int w,int h,int clut,int semi,
                         int x0,int y0,int x1,int y1,int x2,int y2)
{
  const Loading59Asset *a=0;Clut *pal;int asset,pass,i,changed=0;
  if((e->kind!=V_RAW && e->kind!=V_UI140) || e->rowmap || e->w!=128 || e->h!=70 ||
     !loading59_source || rt_origin(e->src)!=loading59_source)return 0;
  for(asset=0;asset<2;asset++) {
    a=&loading59_assets[asset];if(a->u==u && a->v==v && a->w==w && a->h==h)break;
  }
  if(asset==2)return 0;
  pal=find_clut((u_short)clut);if(!pal || CLUT_C(pal,0)){rt59_native[9]++;return 0;}
  for(pass=a->first;pass<a->first+a->count;pass++)
    if(!loading59_palette[pass].valid || loading59_palette[pass].clut!=clut ||
       loading59_palette[pass].version!=pal->ver || loading59_palette[pass].semi!=semi)changed=1;
  if(changed) {
    if(npool)cel_flush(); /* an older palette can still be in the pending batch */
    for(pass=a->first;pass<a->first+a->count;pass++) {
      const Loading59Pass *p=&loading59_passes[pass];
      loading59_palette[pass].colors[0]=0;
      for(i=1;i<32;i++) {
        u16 pc=p->rep[i]?CLUT_C(pal,p->rep[i]):0,color=pc?psx2rgb(pc):0;
        if(pc && !(color&0x7fff))color|=1;
        if(!semi)color&=0x7fff;
        loading59_palette[pass].colors[i]=color;
      }
      coded143_masks(loading59_palette[pass].masked,loading59_palette[pass].colors);
      loading59_palette[pass].clut=clut;loading59_palette[pass].version=pal->ver;
      loading59_palette[pass].semi=semi;loading59_palette[pass].valid=1;
    }
    rt59_native[7]++;
  } else rt59_native[8]++;
#ifdef RT59_CHECK
  loading59_check(a,e,clut,semi);
#endif
  for(pass=a->first;pass<a->first+a->count;pass++) {
    const Loading59Pass *p=&loading59_passes[pass];int part,parts;u32 mode=coded143_pmode(loading59_palette[pass].colors,semi,p->bpp);
    parts=mode==0xffffffffu?2:1;
    for(part=0;part<parts;part++){
      CCB *c=cel_new(CODED143_FLAGS|(parts==2?(part?PMODE_ONE:PMODE_ZERO):mode),
        (void*)((const u8*)loading59_words+p->offset),parts==2?loading59_palette[pass].masked[part]:loading59_palette[pass].colors,
        ((u32)(h-1)<<6)|(p->bpp==4?PRE0_BPP_4:PRE0_BPP_6),(w-1)|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
      place_ccb(c,x0,y0,x1,y1,x2,y2,w,h);rt59_native[6]++;
    }
  }
  rt59_native[5]++;rt59_native[12]|=1u<<asset;return 1;
}
#endif
