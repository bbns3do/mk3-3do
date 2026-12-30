static void bg150_append(Bg150Chain *g)
{
  if(!g->count)return;
  g->tail->ccb_Flags&=~CCB_LAST;g->tail->ccb_NextPtr=0;
  if(blast)blast->ccb_NextPtr=g->head;else bfirst=g->head;
  blast=g->tail;g->queued=frame_no+1;
  rt150[5]++;rt150[6]+=g->count;
}
#ifdef RT166_PALETTES
/* A chain whose palettes only changed colour (a fade step) keeps its CEL list:
   recolour the PLUTs its cells point at instead of rebuilding every CCB.
   Returns 0 when a cell's blend mode would change, so the chain is rebuilt. */
static int grave166_refresh(Bg150Chain *g,const Grave135Prim *p)
{
  CCB *c=g->head;int left=g->count,j,i;
  if(p->plane==STAGE168_FAR_PLANE)return 0;   /* the three far cells are cheap to rebuild */
  {
    const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
    grave206_share();
    while(left-- > 0){
      /* v215: the cell index from the CEL's place in its array (the cel comes first in Grave143Cel) */
      i=((u32)c-(u32)grave143_cels)/sizeof(Grave143Cel);
      if((u32)c<(u32)grave143_cels || (u32)i>=(u32)GRAVE127_GROUPS || c!=&grave143_cels[i].cel)i=GRAVE127_GROUPS;
      if(i<GRAVE127_GROUPS){
        const Grave127Cell *r=&cells[i];Grave127Palette *pal;Clut *cl;
#ifdef RT193_MIXED
        if(r->palette&0x8000)return 0;   /* v193: a mixed-palette cell: rebuild the chain */
#endif
        pal=&grave127_palette[r->palette];cl=find_clut(pal->id);
        if(!cl || !cl->used)return 0;
        if(!pal->valid || pal->ver!=cl->ver)grave127_pal_update(pal,r->palette,cl);
        {
          /* A hardware-multiplier fade step changes only the blend: set it on
             the cell and on its patch CEL, which always follows the cell. */
          u32 pixc=pal->fastlevel>0?grave138_pixc(pal->fastlevel):0x1f001f00u;
          if(c->ccb_PIXC!=pixc){
            c->ccb_PIXC=pixc;rt166[7]++;
#ifdef RT165_CULL
            if(left>0 && c->ccb_NextPtr>=grave165_cels && c->ccb_NextPtr<grave165_cels+GRAVE165_COUNT)c->ccb_NextPtr->ccb_PIXC=pixc;
#endif
          }
        }
        if(grave143_pal[G206(i)].ver!=pal->colorsver){
          if(grave143_pal[G206(i)].used==frame_no)cel_flush();
          for(j=0;j<32;j++)grave143_pal[G206(i)].colors[j]=r->rep[j]?pal->colors[r->rep[j]]:0;
          grave143_pal[G206(i)].ver=pal->colorsver;S255(rt143[2]++);
        }
        grave143_pal[G206(i)].used=frame_no;
      }
      c=c->ccb_NextPtr;
    }
  }
  for(j=0;j<g->dep_count;j++){i=g->dep_indices[j];g->versions[i]=g->dep[i]->ver;}
  rt166[4]++;
  return 1;
}
#endif
#if defined(RT196_BGLOCK) && defined(STAGE168_MERGE_PLANE)
/* v196: what the baked layer picture depends on: its screen y and the
   versions of its palettes (fades change them every step). */
static u32 bg196_key(const Grave135Prim *p)
{
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  u32 h=2166136261u^(u32)(p->worldy+1000);int i;
  if(!grave127_palette)return 0;
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==STAGE168_MERGE_PLANE && cells[i].palette<GRAVE127_PALS){
    Clut *cl=find_clut(grave127_palette[cells[i].palette].id);
    h=(h^(cl?cl->ver:0xffffffffu))*16777619u;
  }
  h=(h^(u32)t8_blob)*16777619u;
  return h?h:1;
}
static void bg196_fill(Item bm,int rows)
{
  GrafCon gc;Rect rc;
  SetFGPen(&gc,(Color)(clear_pix&0x7fff));
  rc.rect_XLeft=0;rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=rows;
  FillRect(bm,&gc,&rc);
}
#endif
static void rt135_draw(const void *vp)
{
  const Grave135Prim *p=(const Grave135Prim*)vp;
  Bg150Chain *g;
  int i,j,good=1,camera=0;
  u32 f0,s0;
#if defined(RT196_MEASURE) && defined(STAGE168_MERGE_PLANE)
  {extern volatile u32 rt196[16];static int last=0x7fffffff;
   if(p->plane==STAGE168_MERGE_PLANE){rt196[1]++;
     if(p->worldy!=last){if(last!=0x7fffffff)rt196[2]++;last=p->worldy;}
     if((int)p->worldy<(int)rt196[3])rt196[3]=p->worldy;if((int)p->worldy>(int)rt196[4])rt196[4]=p->worldy;
     if(p->worldy==0)rt196[8]++;else if(p->worldy<0)rt196[9]++;else rt196[10]++;}}
#endif
  if(p->plane<1 || p->plane>STAGE176_PLANES){rt150[10]++;rt_fatal("background chain plane");return;}
#if defined(RT215_ALSC) && defined(RT206_FPSCLOCK)
  if(rt215_dirty)rt215_apply();
#endif
#ifdef RT213_RANGE
  {extern volatile u32 rt213r[16];static u32 st213;static int wy213;
   u32 o=(u32)(grave127_x[p->plane-1]-p->worldx+1000);
   if(o<rt213r[2*p->plane-2])rt213r[2*p->plane-2]=o;if(o>rt213r[2*p->plane-1])rt213r[2*p->plane-1]=o;
   if(p->stamp!=st213){st213=p->stamp;wy213=p->worldy;}else if(p->worldy!=wy213)rt213r[14]++;
   rt213r[15]++;}
#endif
#if defined(RT196_PINY) && defined(STAGE168_MERGE_PLANE)
  /* v197 option (visual change): the locked back layer keeps its rest height
     when the camera rises (jumps, shakes), so the SPORT picture always fits */
  if(p->plane==STAGE168_MERGE_PLANE){static Grave135Prim q;q=*p;q.worldy=0;p=&q;vp=&q;}
#endif
#if defined(RT196_BGLOCK) && defined(STAGE168_MERGE_PLANE)
  bg196_bake=0;
  if(p->plane==STAGE168_MERGE_PLANE && bg196_buf){
    u32 key=bg196_key(p);
    if(key==bg196_last)bg196_still++;else bg196_still=0;
    bg196_last=key;
    if(bg196_cur){
      if(bg196_cur==key){rt196b[3]++;return;}         /* the buffer already holds it */
      cel_flush();bg196_fill(cur_bitmap,BG196_ROWS);rt196b[4]++;   /* a picture for another key: erase it */
      bg196_cur=0;
    }
    bg196_bake=bg196_still>=2 && key!=bg196_baked && clear_pix_ok;
  }
#endif
  g=&bg150_chains[p->plane-1];rt150[2]++;
  if(g->queued==frame_no+1){cel_flush();rt150[8]++;}
  if(!(rt150[1]&1)){
    g->valid=0;rt135_draw_base(vp);
#ifdef STAGE168_CROP_OFFSET
    stage168_crop(p);
#endif
    return;
  }
  if(!g->valid || g->bank!=t8_blob || g->epoch!=bg150_epoch)good=0;
#ifdef GRAVE139_OFFSET
  /* v188: layer 7 moves only when its own list moves (round starts set it):
     shift its CELs like a camera move while all of them were queued, else rebuild */
  if(p->plane==STAGE168_FAR_PLANE && g->far_mode==2 && g->x7!=rt188_x7){
    if(g->far_fixed!=g->far_fixed_all){if(good)S255(rt139[11]++);good=0;}
    else {camera=1;S255(rt139[14]++);}
  }
#endif
  if(g->x!=p->worldx || g->y!=p->worldy){camera=1;
#ifdef RT163_NATIVE_SUBMIT
    if(p->worldx<g->minx || p->worldx>g->maxx || p->worldy<g->miny || p->worldy>g->maxy){good=0;rt163[12]++;
#ifdef RT216_RBSTAT
      /* v216 test: [1] x left the range [2] y left it [3] both [4..10] per plane [11] total px past the range [12] most px past */
      {extern volatile unsigned long rt216r[16];int ox=p->worldx<g->minx?g->minx-p->worldx:p->worldx>g->maxx?p->worldx-g->maxx:0;
       int oy=p->worldy<g->miny?g->miny-p->worldy:p->worldy>g->maxy?p->worldy-g->maxy:0;
       rt216r[ox&&oy?3:ox?1:2]++;if(p->plane<=7)rt216r[3+p->plane]++;rt216r[11]+=(u32)(ox+oy);if((u32)(ox+oy)>rt216r[12])rt216r[12]=(u32)(ox+oy);}
#endif
    }
#else
    good=0;
#endif
  }
#ifdef RT165_CULL
  /* Trimmed cells are followed by patch CELs only while the removal does not hold. */
  if(good && g->cull165!=grave165_ok(p)){good=0;
#ifdef GRAVE139_OFFSET
    if(p->plane==STAGE168_FAR_PLANE)S255(rt139[12]++);
#endif
  }
#endif
  /* Visit exactly the palettes captured while preparing this chain. */
#ifdef RT166_PALETTES
  /* Every palette change bumps clut_ver and every scenery palette slot change
     bumps stage75_all_revision: with neither, the dependencies still hold. */
  if(good && (g->seen_clut!=clut_ver || g->seen_rev!=stage75_all_revision)){
    int stale=0;
    for(j=0;j<g->dep_count;j++){
      Clut *cl;Grave127Palette *pal;
      i=g->dep_indices[j];
      cl=g->dep[i];pal=&grave127_palette[i];rt150[9]++;
      if(!cl->used || !pal->valid || pal->id!=g->ids[i]){good=0;break;}
      if(cl->ver!=g->versions[i] || pal->ver!=g->versions[i])stale=1;
    }
    if(good && stale)good=grave166_refresh(g,p);
#ifdef GRAVE139_OFFSET
    if(stale && p->plane==STAGE168_FAR_PLANE)S255(rt139[13]++);
#endif
    if(good){g->seen_clut=clut_ver;g->seen_rev=stage75_all_revision;}
  }
#else
  if(good)for(j=0;j<g->dep_count;j++){
    Clut *cl;Grave127Palette *pal;
    i=g->dep_indices[j];
    cl=g->dep[i];pal=&grave127_palette[i];rt150[9]++;
    if(!cl->used || !pal->valid || pal->id!=g->ids[i] || cl->ver!=g->versions[i] || pal->ver!=g->versions[i]){good=0;break;}
  }
#endif
  if(good){
#ifdef RT163_NATIVE_SUBMIT
    if(camera)bg163_translate(g,p->worldx,p->worldy,p->plane==STAGE168_FAR_PLANE?g->far_mode:0);   /* v188: mode 2 moves only layer 6 in x */
#endif
    rt150[3]++;rt150[p->plane==STAGE168_FAR_PLANE?12:11]++;
    if(grave127_frame!=frame_no){grave127_frame=frame_no;rt127[4]=0;}
    rt127[3]+=g->count;rt127[4]+=g->count;
#ifdef GRAVE139_OFFSET
    if(p->plane==STAGE168_FAR_PLANE){S255(rt139[1]++);rt139[2]=g->far_mode;rt139[3]=p->worldx;rt139[4]=p->worldy;S255(rt139[7]+=g->count);}
    else
#endif
    {rt135[2]+=g->count;S255(rt143[1]+=g->count);S255(rt143[3]+=g->count);rt143[4]+=g->n4;rt143[5]+=g->n6;S255(rt143[15]+=g->count);rt138_fades[1]+=g->fast;rt138_fades[2]+=g->slow;}
#ifdef RT_FPS
    m_cels+=g->count;
#endif
  }else{
    rt150[4]++;rt150[camera?14:15]++;
    g->head=g->tail=0;g->count=g->n4=g->n6=0;g->dep_mask=0;g->dep_count=0;g->valid=0;
    g->bank=t8_blob;g->epoch=bg150_epoch;g->x=p->worldx;g->y=p->worldy;
#ifdef RT163_NATIVE_SUBMIT
    g->minx=g->miny=-0x7fffffff;g->maxx=g->maxy=0x7fffffff;
#endif
    f0=rt138_fades[1];s0=rt138_fades[2];bg150_active=g;
    rt135_draw_base(vp);bg150_active=0;
    g->fast=rt138_fades[1]-f0;g->slow=rt138_fades[2]-s0;
#ifdef GRAVE139_OFFSET
    if(p->plane==STAGE168_FAR_PLANE){g->far_mode=rt139[2];g->far_fixed=rt139[8];g->far_fixed_all=rt139[15];g->x7=rt188_x7;}
#endif
    g->valid=1;
#ifdef RT166_PALETTES
    g->seen_clut=clut_ver;g->seen_rev=stage75_all_revision;
#endif
#ifdef RT165_CULL
    g->cull165=grave165_ok(p);
#endif
    if((u32)g->count>rt150[13])rt150[13]=g->count;
  }
#ifdef STAGE168_CROP_OFFSET
  stage168_crop(p);
#endif
#ifdef RT213_CROP
  k213_crop(p,g);
#endif
  bg150_append(g);
  if(rt127[4]>rt127[5])rt127[5]=rt127[4];
#if defined(RT196_BGLOCK) && defined(STAGE168_MERGE_PLANE)
  if(bg196_bake && g->head && g->tail){
    /* bake: the layer alone over the clear colour, into the VRAM picture */
    CCB *t=g->tail,*nx;u32 fl;
    cel_flush();
    nx=t->ccb_NextPtr;fl=t->ccb_Flags;
    t->ccb_NextPtr=0;t->ccb_Flags|=CCB_LAST;
    bg196_fill(bg196_item,BG196_ROWS);
    DrawCels(bg196_item,g->head);
    t->ccb_NextPtr=nx;t->ccb_Flags=fl;
    bg196_baked=bg196_last;bg196_bake=0;rt196b[5]++;
  }
#endif
}
