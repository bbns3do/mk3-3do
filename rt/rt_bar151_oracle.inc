#ifdef RT131_ORACLE
/* Independent original full-size packed source versus the one-texel source.
   Sweep every normal fill width, both horizontal directions, transparency,
   opaque black and colored palettes against a nonblack destination. */
volatile u32 rt151_oracle[16]={0x42313531};
#ifdef HUD164_FOUR_BIT
#define BAR151_FULL27 HUD164_BAR27_FULL
#define BAR151_FULL28 HUD164_BAR28_FULL
#else
#define BAR151_FULL27 4648
#define BAR151_FULL28 4704
#endif
void rt151_bar_step(void)
{
  static const u16 testcolor[4]={0,1,0x7fff,0x03e0};
  static u16 plut[32];
  int code,asset,sw,sh,W,flip,color,pass;u32 k,*a,*b;
  Item keep;GrafCon gc;Rect rc;CCB *c;
  const Hud45Asset *source;
  if(rt140_oracle[1]!=100 || rt151_oracle[1]==99 || rt151_oracle[1]==100)return;
  code=rt151_oracle[2];W=code%172;code/=172;flip=code%2;color=code/2;
  if(W<133){asset=27;sw=132;sh=7;}else{asset=28;W-=133;sw=38;sh=3;}
  source=&hud45_assets[asset];plut[1]=testcolor[color];
  rt151_oracle[3]=asset;rt151_oracle[4]=W;rt151_oracle[5]=flip;rt151_oracle[6]=color;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;
  SetFGPen(&gc,0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++){
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
    if(W){
      c=cel_new(CEL_FLAGS,(void*)((const u8*)hud45_words+(pass?source->offset:(asset==27?BAR151_FULL27:BAR151_FULL28))),plut,
        PRE0_BPP_4|((u32)((pass?source->h:sh)-1)<<6),((pass?source->w:sw)-1)|PRE1_TLLSB_PDC0,PIXC_OPAQUE);
      if(pass)hud151_place(c,asset,12,32,W,sh,flip);
      else place_ccb(c,12+(flip?W:0),32,12+(flip?0:W),32,12+(flip?W:0),32+sh,sw,sh);
      cel_flush();
    }
  }
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for(k=0;k<320*240/2;k++)if(a[k]!=b[k]){if(!rt151_oracle[7]){rt151_oracle[8]=k;rt151_oracle[9]=a[k];rt151_oracle[10]=b[k];}rt151_oracle[7]++;}
  if(rt151_oracle[7]){rt151_oracle[1]=99;return;}
  rt151_oracle[2]++;if(rt151_oracle[2]==1376)rt151_oracle[1]=100;
}
#endif
