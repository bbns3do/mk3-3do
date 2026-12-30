/* Layers 7 and 6 are composed at their initial alignment. */
typedef struct {u16 x,y,w,h,bpp,pad;u32 offset,bytes;u16 rep[32];} Grave139Cell;
#ifndef GRAVE139_CELLS
#define GRAVE139_CELLS 3   /* v216f: 4 in the Graveyard (its hills' extension, tools/farext216.py) */
#endif
static u16 grave139_pluts[GRAVE139_CELLS][32];static u32 grave139_versions[GRAVE139_CELLS][2];
volatile u32 rt139[24]={0x53313946};
static void grave139_draw(const Grave135Prim *p)
{
  const u32 *h=(const u32*)(t8_blob+GRAVE139_OFFSET);const Grave139Cell *cells=(const Grave139Cell*)(t8_blob+h[7]);
  int i,j,pi,x=(int)h[5]-(h[1]==1?0:p->worldx),y=(int)h[6]-(h[1]==1?0:p->worldy),x7=0,y7=0,fixed=0,all=0;
#ifdef RT165_CULL
  int cull_ok=h[1] || grave165_ok(p);   /* the split cells are untrimmed: no patches */
#endif
  if(h[0]!=0x47313339 || h[2]>GRAVE139_CELLS || h[1]>2)rt_fatal("merged distant scenery metadata");
  if(h[1]==2){
    /* v188: layer 7 stays where its own list puts it (the arcade does not
       scroll it); layer 6 scrolls with the far plane. */
    if(rt188_x7==0x7fffffff)rt_fatal("distant layer 7 position");
    x7=(int)h[3]-rt188_x7;y7=(int)h[4]-p->worldy;rt139[9]=rt188_x7;
  }
  K213_BEGIN(p->plane);
  if(grave127_frame!=frame_no){grave127_frame=frame_no;rt127[4]=0;}
  S255(rt139[1]++);rt139[2]=h[1];rt139[3]=p->worldx;rt139[4]=p->worldy;
  for(pi=11;pi<=12;pi++){
    Grave127Palette *pal=&grave127_palette[pi];Clut *cl=find_clut(pal->id);
    if(!cl || !cl->used)rt_fatal("merged distant palette");
    if(!pal->valid || pal->colorsver!=cl->ver){
#ifdef RT166_PALETTES
      grave166_colors(pal,pi,cl);
#else
      for(j=0;j<64;j++){u16 pc=j<cl->n?CLUT_C(cl,j):0,c=psx2rgb(pc)&0x7fff;pal->colors[j]=pc?(c?c:1):0;}
#endif
      pal->valid=1;pal->ver=pal->colorsver=cl->ver;S255(rt139[5]++);
    }
    if(bg150_active)bg150_watch(pi,cl);
  }
  for(i=0;i<(int)h[2];i++){
    const Grave139Cell *r=&cells[i];CCB *c;int cx=x+r->x,cy=y+r->y;
    if(h[1]==2 && r->pad){cx=x7+r->x;cy=y7+r->y;all++;}
#ifdef RT163_NATIVE_SUBMIT
    if(h[1]==2 && r->pad)bg188_bounds_y(cx,cy,r->w,r->h);
    else if(h[1]!=1)bg163_bounds(cx,cy,r->w,r->h);
#endif
    if(cx>=320 || cy>=240 || cx+r->w<=0 || cy+r->h<=0){S255(rt139[6]++);continue;}
    if(grave139_versions[i][0]!=grave127_palette[11].ver || grave139_versions[i][1]!=grave127_palette[12].ver){
      for(j=0;j<32;j++){int code=r->rep[j];grave139_pluts[i][j]=code?grave127_palette[(code-1)>>6].colors[(code-1)&63]:0;}
      grave139_versions[i][0]=grave127_palette[11].ver;grave139_versions[i][1]=grave127_palette[12].ver;
    }
    c=bg150_far_new(i,RT215_SCENE(CEL_FLAGS),(void*)(t8_blob+r->offset),grave139_pluts[i],((u32)(r->h-1)<<6)|((r->bpp&0xff)==4?PRE0_BPP_4:PRE0_BPP_6),(r->w-1)|PRE1_TLLSB_PDC0,0x1f001f00u);
    grave135_place(c,cx,cy);if(bg150_active)bg150_emit(c);rt127[3]++;rt127[4]++;S255(rt139[7]++);
    K213_NOTE_FAR(i);
    if(h[1]==2 && r->pad)fixed++;
#ifdef RT165_CULL
    if(h[1]!=2)grave165_after(1,i,c,grave139_pluts[i],cull_ok);   /* (its patch goes by the cell's left end: before the mirror below) */
#endif
#ifdef RT215_FARMIRROR
    /* v215: a cell stored mirrored (tools/farmirror215.py) is drawn right to left from its right end */
    if(r->bpp&0x100){c->ccb_XPos=(cx+r->w)*65536;c->ccb_HDX=-(1<<20);}
#endif
  }
  rt139[8]=fixed;rt139[10]=x7;rt139[15]=all;
  if(rt127[4]>rt127[5])rt127[5]=rt127[4];
}
