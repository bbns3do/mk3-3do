/* Shorten packed background streams only below a proven opaque cover.
   CCB order remains unchanged. No fighter is used as an occluder. */
#ifdef RT68_OCCLUDE
#include "rt_occlusion68_data.inc"
typedef struct {int l,t,r,b;} Occ68Rect;
static Occ68Rect occ68_cover[NOBJC];
volatile u32 rt68_occ[16]={0x5636384f,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

static void occ68_prepare(void **ord,int count)
{
  int j,n=0;
  if(rt65_fatal)return;
  rt68_occ[1]++;
  for(j=count-1;j>=0;j--) {
    CCB *c;int slot,k,h,w,x,y,l,r,b,cut,xx,i,far,top,newh;
    const unsigned char *box;u16 *pal;Occ68Rect *d;
    if(!((u32)ord[j]&1u))continue;
    c=(CCB*)((u32)ord[j]&~1u);
    if((u32)c<(u32)objc || (u32)c>=(u32)(objc+NOBJC))continue;
    slot=c-objc;
    if(bg67_stage[slot]!=1)continue;
    /* Only axis-aligned, unscaled, forward vertical native scenery. */
    if(c->ccb_HDY || c->ccb_VDX || c->ccb_HDDX || c->ccb_HDDY ||
       c->ccb_VDY!=(1<<16) ||
       (c->ccb_HDX!=(1<<20) && c->ccb_HDX!=-(1<<20)) ||
       (c->ccb_XPos&65535) || (c->ccb_YPos&65535) ||
       c->ccb_PIXC!=0x1f001f00u || !(c->ccb_Flags&CCB_PACKED))continue;
    k=occ68_tile[slot];
    if(k<0 || k>=sizeof(occ68_solid)/sizeof(occ68_solid[0]))continue;
    box=occ68_solid[k];
    h=((c->ccb_PRE0>>6)&1023)+1;w=(c->ccb_PRE1&2047)+1;
    if(h!=box[0] || !h)continue;
    x=c->ccb_XPos>>16;y=c->ccb_YPos>>16;
    l=c->ccb_HDX<0?x-w:x;r=l+w;b=y+h;
    if(l<0)l=0;if(r>320)r=320;
    if(l>=r || y>=240 || b<=0)continue;
    rt68_occ[2]++;
    /* A chain of solid intervals must cover every visible source column.
       Its maximum top edge is a conservative start of the covered band. */
    xx=l;cut=y;
    while(xx<r) {
      far=xx;top=y;
      for(i=0;i<n;i++) {
        d=&occ68_cover[i];
        if(d->l<=xx && d->r>far && d->b>=b) {far=d->r;top=d->t;}
      }
      if(far==xx){cut=b;break;}
      if(top>cut)cut=top;
      if(cut>=b)break;
      xx=far;
    }
    if(cut<b && xx>=r) {
      newh=cut-y;if(newh<0)newh=0;
      rt68_occ[3]++;rt68_occ[4]+=(h-newh)*w;rt68_occ[5]+=h-newh;
      if(!newh){c->ccb_Flags|=CCB_SKIP;rt68_occ[6]++;}
      else c->ccb_PRE0=(c->ccb_PRE0&~(1023u<<6))|((u32)(newh-1)<<6);
      h=newh;
    }
    if(!h || n>=NOBJC)continue;
    pal=(u16*)c->ccb_PLUTPtr;
    if(!pal)continue;
    for(i=1;i<32;i++)if(!pal[i])break;
    if(i<32){rt68_occ[7]++;continue;}
    l=c->ccb_HDX<0?x-box[3]:x+box[1];
    r=c->ccb_HDX<0?x-box[1]:x+box[3];
    b=box[4];if(b>h)b=h;
    if(b<=box[2] || l>=r)continue;
    d=&occ68_cover[n++];d->l=l;d->r=r;d->t=y+box[2];d->b=y+b;
    rt68_occ[8]++;
  }
  if((u32)n>rt68_occ[9])rt68_occ[9]=n;
}
#endif
