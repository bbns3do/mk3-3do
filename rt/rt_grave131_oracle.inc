#ifdef RT131_ORACLE
#include "grave127_palette.h"
typedef struct {u16 plane,palette,x,y,w,h;u32 flip,offset;u8 rep[32];} Grave131Ref;
volatile u32 rt131[16]={0x5331334f};
static const u8 *grave131_reference;
static u16 grave131_ref_pluts[101][32],grave131_merged_pluts[GRAVE127_GROUPS][32];
static u16 grave131_color(int pi,int index,int level)
{
  const u16 *original=grave127_pal_sources[pi];u16 pc,c;
  if(index==0 || index>=((const u32*)original)[0])return 0;
  pc=original[2+index];
  if(level!=128)pc=fade1(pc,level,index);
  c=psx2rgb(pc)&0x7fff;return pc?(c?c:1):0;
}
static void grave131_place(CCB *c,int x,int y,int w,int h,int flip)
{
  c->ccb_XPos=(x+((flip&16)?w:0))*65536;c->ccb_YPos=(y+((flip&32)?h:0))*65536;
  c->ccb_HDX=(flip&16)?-(1<<20):1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=(flip&32)?-(1<<16):1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
}
void rt131_step(unsigned long tick)
{
  static const int camera[6]={-100,0,160,320,580,800},height[3]={-16,0,16},levels[19]={128,120,112,104,96,88,80,72,64,56,48,40,32,24,16,8,0,64,64};
  Clut saved143[GRAVE127_PALS],*cl143[GRAVE127_PALS];int far_levels[2];
  int i,j,code,plane,worldx,worldy,level,li,pass,refplane,wx,wy,drawplane;long bytes;Item keep;GrafCon gc;Rect rc;
  const Grave131Ref *refs;const Grave127Cell *cells;u32 *a,*b,words,k;
  if(tick<200 || rt131[1]==99 || rt131[1]==100)return;
  if(!grave131_reference) {
    grave131_reference=rt_load_disc_file("GREF131.BIN",&bytes);
    if(!grave131_reference || ((const u32*)grave131_reference)[0]!=0x47524546 || ((const u32*)grave131_reference)[1]!=101)rt_fatal("source scenery oracle file");
    rt131[1]=1;
  }
  if(bg67_item<0)rt_fatal("oracle needs the offscreen cache bitmap");
  code=(int)rt131[2];plane=code%6+1;code/=6;worldx=camera[code%6];code/=6;worldy=height[code%3];code/=3;li=code%19;level=levels[li];
  rt131[3]=plane;rt131[4]=(u32)worldx;rt131[5]=(u32)worldy;rt131[6]=level;
  for(i=0;i<GRAVE127_PALS;i++){
    int lev=plane==6 && i>=11?(li==17?(i==12?64:4):li==18?(i==12?64:128):level):level;
    cl143[i]=find_clut(grave127_palette[i].id);if(!cl143[i])rt_fatal("coded oracle palette");saved143[i]=*cl143[i];
    cl143[i]->fsrc=grave127_pal_sources[i]+2;cl143[i]->flevel=lev;cl143[i]->ver=++clut_ver;grave127_palette[i].valid=0;
    if(i>=11)far_levels[i-11]=lev;
  }
  refs=(const Grave131Ref*)(grave131_reference+16);cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  for(i=0;i<101;i++)if(refs[i].plane==plane || (plane==6 && refs[i].plane==7))for(j=0;j<32;j++)grave131_ref_pluts[i][j]=grave131_color(refs[i].palette,refs[i].rep[j],plane==6?far_levels[refs[i].palette-11]:level);
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==plane)for(j=0;j<32;j++)grave131_merged_pluts[i][j]=grave131_color(cells[i].palette,cells[i].rep[j],level);
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;bg67_valid=bg67_still=0;memset(bg67_prepared,0,sizeof(bg67_prepared));
  SetFGPen(&gc,0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++) {
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
    if(!pass)for(drawplane=7;drawplane>=1;drawplane--)for(i=0;i<101;i++)if(refs[i].plane==drawplane && (drawplane==plane || (plane==6 && drawplane==7))) {
      const Grave131Ref *r=&refs[i];CCB *c=cel_new(CEL_FLAGS,(void*)(grave131_reference+r->offset),grave131_ref_pluts[i],((u32)(r->h-1)<<6)|PRE0_BPP_6,(r->w-1)|PRE1_TLLSB_PDC0,0x1f001f00u);
      refplane=r->plane;wx=worldx;wy=worldy;
      if(plane==6){
#ifdef RT139_STATIC
        wx=refplane==7?17:44;wy=0;
#else
        if(refplane==7)wx-=27;
#endif
      }
      grave131_place(c,r->x+grave127_x[refplane-1]-wx,r->y+grave127_y[refplane-1]-wy,r->w,r->h,r->flip);
    }
    if(pass){Grave135Prim p;p.plane=plane;p.worldx=worldx;p.worldy=worldy;rt135_draw(&p);}
    cel_flush();
  }
  for(i=0;i<GRAVE127_PALS;i++){*cl143[i]=saved143[i];grave127_palette[i].valid=0;}
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;words=320*240/2;
  for(k=0;k<words;k++)if(a[k]!=b[k]) {
    u16 ah=(u16)(a[k]>>16),al=(u16)a[k],bh=(u16)(b[k]>>16),bl=(u16)b[k];
    /* Hardware substitutes red-LSB black for a zero math result. The
       indexed path stores blue-LSB black. Permit only this exact encoding
       difference; transparency, all other colors and positions stay exact. */
    if((ah==bh || (ah==1 && bh==0x400)) && (al==bl || (al==1 && bl==0x400))){
      rt131[12]+=(ah!=bh)+(al!=bl);continue;
    }
    if(!rt131[7]){rt131[8]=(k%160)*2;rt131[9]=k/160;rt131[10]=a[k];rt131[11]=b[k];}
    rt131[7]++;
  }
  if(rt131[7]){rt131[1]=99;return;}
  rt131[2]++;if(rt131[2]==2052)rt131[1]=100;
}
#endif
