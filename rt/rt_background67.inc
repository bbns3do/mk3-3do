/* Native background reuse with three active framebuffers and a fourth
   bitmap. Copies are queued only after the destination leaves display.
   Keys compare every hardware projection word and all 32 PLUT entries. */
#ifdef RT67_CACHE
#ifdef RT67_LAYER
#define BG67_MAX 16
#else
#define BG67_MAX 96
#endif
typedef struct {
  u32 words[13];
#ifdef RT68_KEY
  u32 palette[2];
#endif
#if !defined(RT68_KEY) || defined(RT67_VERIFY)
  u16 colors[32];
#endif
} BG67Key;
#ifdef RT67_VERIFY
static BG67Key bg67_keys[BG67_MAX];
#else
static BG67Key bg67_keys[1]; /* Production keys are persistent CCB identities + revision. */
#endif
static int bg67_count,bg67_valid,bg67_still;
static u32 bg67_color,bg67_pending,bg67_pending_count,bg67_frame;
static u32 bg67_generation;
volatile u32 rt67_bg[24]={0x56363743,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

#ifdef RT75_KEYS
static CCB *stage75_pointers[BG67_MAX];
static u32 stage75_revision;
#ifdef RT67_LAYER
#define S75_REVISION stage75_far_revision
#else
#define S75_REVISION stage75_all_revision
#endif
#define S75_SNAPSHOT() do {stage75_revision=S75_REVISION;memcpy(stage75_pointers,stage,n*sizeof(CCB*));} while(0)
#else
#define S75_SNAPSHOT()
#endif
static void bg67_allocate(void)
{
  int bytes;TagArg tags[4];
  if(bg67_item>=0 || !platform_up || !sc.sc_NumBitmapPages)return;
  bytes=sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM);
  bg67_buffer=(u8*)AllocMem(bytes,MEMTYPE_VRAM|MEMTYPE_STARTPAGE);
  if(!bg67_buffer){rt67_bg[22]++;return;}
  tags[0].ta_Tag=CBM_TAG_WIDTH;tags[0].ta_Arg=(void*)320;
  tags[1].ta_Tag=CBM_TAG_HEIGHT;tags[1].ta_Arg=(void*)240;
  tags[2].ta_Tag=CBM_TAG_BUFFER;tags[2].ta_Arg=bg67_buffer;
  tags[3].ta_Tag=CBM_TAG_DONE;tags[3].ta_Arg=0;
  bg67_item=CreateBitmap(tags);
  if(bg67_item<0){FreeMem(bg67_buffer,bytes);bg67_buffer=0;rt67_bg[22]++;return;}
#ifdef RT68_LINECLIP
  if(SetCEControl(bg67_item,ASCALL,ASCALL)<0)rt68_clip[2]++;
  else rt68_clip[1]++;
#endif
  rt67_bg[21]++;
}
/* No image reuse is useful during the scrolling fatality. Return the
   image allocation before loading the deferred shaft, saws and wall. */
void rt67_background_release(void)
{
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  bg67_valid=bg67_still=0;
  memset(bg67_prepared,0,sizeof(bg67_prepared));
  buffer_cleared=0;scr_clear=-1;clear_pix_ok=0;
  if(bg67_item>=0) {
    DeleteItem(bg67_item);bg67_item=-1;
    FreeMem(bg67_buffer,sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM));
    bg67_buffer=0;rt67_bg[18]=0;rt67_bg[20]++;
  }
}
void rt67_background_resume(void) { bg67_allocate(); }

static int bg67_is_stage(CCB *c)
{
  if(rt127_owns(c))return 1;
#ifdef RT72_STAGE
  if((u32)c>=(u32)stage72_cels && (u32)c<(u32)(stage72_cels+32)) {
#ifdef RT67_LAYER
    return GRAVE123_FAR(c->ccb_Width);
#else
    return 1;
#endif
  }
#endif
  if((u32)c<(u32)objc || (u32)c>=(u32)(objc+NOBJC))return 0;
#ifdef RT67_LAYER
  return bg67_stage[c-objc]==2;
#else
  return bg67_stage[c-objc]!=0;
#endif
}
static void bg67_key(CCB *c,BG67Key *k)
{
  k->words[0]=c->ccb_Flags&~CCB_LAST;k->words[1]=(u32)c->ccb_SourcePtr;
  memcpy(&k->words[2],&c->ccb_XPos,11*sizeof(u32));
#ifdef RT68_KEY
  memcpy(k->palette,&c->ccb_Width,sizeof(k->palette));
#endif
#if !defined(RT68_KEY) || defined(RT67_VERIFY)
  memcpy(k->colors,c->ccb_PLUTPtr,sizeof(k->colors));
#endif
}
static int bg67_same(CCB *c,const BG67Key *k)
{
#ifdef RT68_KEY
  int same=k->words[0]==(c->ccb_Flags&~CCB_LAST) && k->words[1]==(u32)c->ccb_SourcePtr &&
    rt_same(&k->words[2],&c->ccb_XPos,11*sizeof(u32));
  same=same && rt_same(k->palette,&c->ccb_Width,sizeof(k->palette));
  rt68_keys[2]++;
#ifdef RT67_VERIFY
  if(same) {
    rt68_keys[3]++;
    if(!rt_same(k->colors,c->ccb_PLUTPtr,sizeof(k->colors))) {
      rt68_keys[4]++;rt_fatal("background palette revision mismatch");
    }
  }
#endif
  return same;
#else
  return k->words[0]==(c->ccb_Flags&~CCB_LAST) && k->words[1]==(u32)c->ccb_SourcePtr &&
    rt_same(&k->words[2],&c->ccb_XPos,11*sizeof(u32)) &&
    rt_same(k->colors,c->ccb_PLUTPtr,sizeof(k->colors));
#endif
}
static void bg67_render(CCB **stage,int count,u32 color)
{
  Item keep=cur_bitmap;int i;GrafCon gc;Rect rc;
  cel_flush();
  /* The source cache cannot be rewritten while an ahead-of-time copy reads it. */
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cur_bitmap=bg67_item;
  SetFGPen(&gc,color&0xffff);rc.rect_XLeft=rc.rect_YTop=0;
  rc.rect_XRight=320;rc.rect_YBottom=240;
  FillRect(bg67_item,&gc,&rc);
  for(i=0;i<count;i++) {
    CCB *c=stage[i];c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
    if(blast)blast->ccb_NextPtr=c;else bfirst=c;blast=c;
  }
  cel_flush();cur_bitmap=keep;
}
static int bg67_copy(void)
{
  before_draw();
  if(cur_bitmap!=sc.sc_BitmapItems[sc.sc_curScreen] ||
     sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer==bg67_buffer) {
    rt67_bg[15]++;rt_fatal("background cache buffer ownership");
  }
  if(bg67_prepared[sc.sc_curScreen]!=bg67_generation)return 0;
  bg67_prepared[sc.sc_curScreen]=0;
  frame_cleared=1;last_clear_pix=bg67_color;
  rt67_bg[16]++;return 1;
}
/* Three active buffers: the old shown buffer has left the display and is
   not yet the drawing buffer. Copy during its spare field, then consume
   the result only if its exact cache generation still matches. */
static int bg67_prefetch3(int target)
{
  bg67_prepared[target]=0;
  if(!bg67_valid || bg67_item<0)return 0;
  if(target==scr_shown || target==sc.sc_curScreen){rt67_bg[15]++;return 0;}
  if(CopyVRAMPagesDefer(clear_io,sc.sc_Bitmaps[target]->bm_Buffer,
       bg67_buffer,sc.sc_NumBitmapPages,~0)<0) {rt67_bg[9]++;return 0;}
  bg67_prepared[target]=bg67_generation;
  rt67_bg[17]++;rt67_bg[7]+=sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM);
  return 1;
}
/* Return prefix length only after the cached image is in the safe drawing
   buffer. Foreground/HUD/animated objects remain in their original order. */
static int bg67_prepare(void **ord,int no)
{
  CCB *stage[BG67_MAX];int k,n=0,i,clear=0,same;
  u32 color=0;
  if(rt65_fatal || bg67_item<0) {bg67_valid=bg67_still=0;rt67_bg[5]++;return 0;}
  for(k=0;k<no;k++) {
    void *p=ord[k];
    if((u32)p&1u) {
      CCB *c=(CCB*)((u32)p&~1u);
      if(!clear || !bg67_is_stage(c) || !c->ccb_PLUTPtr)break;
      if(n==BG67_MAX){bg67_still=0;rt67_bg[5]++;return 0;}
      stage[n++]=c;
    }
    else {
      int t=prim_type(p);
      if(t==T_MODE)continue;
      if(t==T_BLK && !n) {
        PrimHead *ph=(PrimHead*)p;
        color=MakeRGB15(ph->r0>>3,ph->g0>>3,ph->b0>>3);color|=color<<16;
        clear=1;continue;
      }
      break;
    }
  }
  if(!clear || !n) {bg67_still=0;rt67_bg[5]++;return 0;}
  rt67_bg[1]++;rt67_bg[8]=sizeof(bg67_keys);
  if((u32)n>rt67_bg[11])rt67_bg[11]=n;
  same=n==bg67_count && color==bg67_color;
  /* Every cached CEL must belong to the persistent stage pool. Cold/fallback
     commands render live; they are never covered by a revision-only key. */
  for(i=0;i<n;i++)if(!rt127_owns(stage[i]) && ((u32)stage[i]<(u32)stage72_cels || (u32)stage[i]>=(u32)(stage72_cels+32))) {
    bg67_valid=bg67_still=0;rt67_bg[5]++;return 0;
  }
  rt75_stats[4]++;
  same=same && stage75_revision==S75_REVISION && rt_same(stage75_pointers,stage,n*sizeof(CCB*));
  if(same)rt75_stats[5]++;
#ifdef RT67_VERIFY
  if(same)for(i=0;i<n;i++)if(!bg67_same(stage[i],&bg67_keys[i])) {
    rt75_stats[6]++;rt_fatal("Graveyard persistent background key mismatch");
  }
#endif
  if(bg67_valid && !same)rt67_bg[13]++;
  if(bg67_valid && same) {
    if(!bg67_copy()){rt67_bg[4]++;return 0;}
    rt67_bg[2]++;rt67_bg[6]+=n;
#ifdef RT67_VERIFY
    if((rt67_bg[2]&15)==0) {
      cel_flush(); /* materialize the cached background before the exact check */
      bg67_render(stage,n,color);
      if(memcmp(sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer,bg67_buffer,
                sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM))) {
        rt67_bg[10]++;rt_fatal("cached background differs from live rendering");
      }
      rt67_bg[12]++;
    }
#endif
    return k;
  }
  if(same && bg67_frame+1==frame_no)bg67_still++;
  else {
    bg67_still=0;bg67_valid=0;
    #ifdef RT67_VERIFY
    for(i=0;i<n;i++)bg67_key(stage[i],&bg67_keys[i]);
#endif
    S75_SNAPSHOT();
    bg67_color=color;bg67_count=n;
  }
  bg67_frame=frame_no;
  if(bg67_still<2){rt67_bg[4]++;return 0;}
  before_draw();bg67_render(stage,n,color);
  #ifdef RT67_VERIFY
    for(i=0;i<n;i++)bg67_key(stage[i],&bg67_keys[i]);
#endif
    S75_SNAPSHOT();
  bg67_color=color;bg67_count=n;bg67_valid=1;bg67_generation++;rt67_bg[3]++;
  /* The newly rendered cache will be copied into safe buffers ahead of
     future frames. Draw the current frame live rather than stall a field. */
  rt67_bg[18]=sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM);
  rt67_bg[19]=3;
  return 0;
}
#endif
