volatile u32 rt143[24]={0x53313433};
#define CODED143_FLAGS (CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_PACKED)
/* 6-bit pixels carry their own P bit. Preserve the former palette-derived
   P selection through an override, or two disjoint PLUT masks if mixed. */
static u32 coded143_pmode(const u16 *colors,int semi,int bpp)
{
  int i,m=0;if(!semi || bpp!=6)return 0;
  for(i=1;i<32;i++)if(colors[i]&0x7fff)m|=(colors[i]&0x8000)?2:1;
  return m==3?0xffffffffu:m==2?PMODE_ONE:PMODE_ZERO;
}
static void coded143_masks(u16 out[2][32],const u16 *colors)
{
  int i;for(i=0;i<32;i++){out[0][i]=(colors[i]&0x8000)?0:colors[i];out[1][i]=(colors[i]&0x8000)?colors[i]:0;}
}
#ifdef RT143_CHECK
static void coded143_check(CCB *c)
{
  for(;c;c=c->ccb_NextPtr){
    int b=c->ccb_PRE0&7;rt143[12]++;
    if((c->ccb_PRE0&PRE0_LINEAR) || b<1 || b>4){rt143[b==5?10:11]++;rt_fatal("non-coded or >6-bit art CEL");}
    rt143[5+b]++;
  }
}
#endif
#if defined(RT45_CHECK_HUD) || defined(RT48_CHECK) || defined(RT59_CHECK) || defined(RT60_CHECK)
static int coded143_read(const u8 *p,int *bit,int n)
{int v=0;while(n--){v=(v<<1)|((p[*bit>>3]>>(7-(*bit&7)))&1);(*bit)++;}return v;}
static int coded143_index(const u8 *p,int bpp,int w,int x,int y)
{
  int at=0,n,kind,v,bit;while(y--)p+=((u32)p[0]+2)*4;bit=8;
  while(at<w){kind=coded143_read(p,&bit,2);if(!kind)return 0;n=coded143_read(p,&bit,6)+1;
    if(kind==2){if(x<at+n)return 0;at+=n;}
    else if(kind==3){v=coded143_read(p,&bit,bpp);if(x<at+n)return v;at+=n;}
    else while(n--){v=coded143_read(p,&bit,bpp);if(at++==x)return v;}
  }return 0;
}
#endif
