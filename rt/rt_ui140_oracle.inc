#ifdef RT131_ORACLE
/* Diagnostic-only storage keeps independent references safe from gameplay's
   decompression scratch. Native CELs use normal token-backed pages. */
volatile u32 rt140_oracle[16]={0x5331344f};
void rt140_ui_step(unsigned long tick)
{
  static u8 reference_buffer[32768];
  static int loaded=-1;static long source_bytes;static u16 colors[256],plut[32];
  static const int lev[3]={128,64,0};
  int code,asset,level,flip,semi,blend,bank,u,v,w,h,rb,x,y,W,H,i,j,pass,pi;
#ifdef RT164_MONO_TEXT
  int mono;
#endif
  u8 *src=reference_buffer,*rgb;
  Item keep;GrafCon gc;Rect rc;CCB *c;VEnt e;u32 k,*a,*b;u_short clut=GetClut(0,510);
  if(rt138_oracle[1]!=100 || rt140_oracle[1]==99 || rt140_oracle[1]==100)return;
  code=rt140_oracle[2];asset=code%34;code/=34;level=lev[code%3];code/=3;flip=code%2;code/=2;blend=code%3;semi=blend!=0;
  bank=asset<31?0:1;
  if(bank!=loaded){
    source_bytes=rt_read_disc_file(bank?"BKGDS/LOADING.BIN":"BKGDS/CONTROLP.BIN",src,32768);
    if(source_bytes<=0)rt_fatal("UI source reference read");loaded=bank;
  }
  if(asset<31){const Hud45Asset *r=&hud45_assets[asset<28?asset+1:asset+19];u=r->u;v=r->v;w=r->w;h=r->h;}
  else if(asset<33){const Loading59Asset *r=&loading59_assets[asset-31];u=r->u;v=r->v;w=r->w;h=r->h;}
  else{u=v=0;w=78;h=70;}
  rb=(w*2+7)&~7;rgb=src+((source_bytes+2047)&~2047);
  if(rgb+rb*h>src+32768)rt_fatal("UI reference scratch extent");
  colors[0]=0;for(i=1;i<256;i++){u16 base=(u16)(0x8000|((i&31)<<10)|(((i*3)&31)<<5)|((i*7)&31));colors[i]=fade1(base,level,i);if(blend==2 && !(i&1))colors[i]&=0x7fff;}
  LoadMk3Palette(colors,256,0,510);
#ifdef RT164_MONO_TEXT
  /* 1-bit labels: an independent face image and shadow image from the original
     page indices, using the group's lit set, both as 16-bit CELs. */
  mono=asset>=28 && asset<30 && HUD164_MONO(asset+19)?hud164_mask(asset+19):-1;
  if(mono>=0 && rgb+2*rb*h>src+32768)rt_fatal("UI reference scratch extent");
#endif
  memset(rgb,0,rb*h);
  for(y=0;y<h;y++)for(x=0;x<w;x++){
    int ix;if(!bank){int row=((u16*)(src+4))[v+y];ix=row==65535?0:src[516+row*256+u+x];}else ix=src[(v+y)*256+u+x];
#ifdef RT164_MONO_TEXT
    if(mono>=0){
      const Text164Group *g=&text164_groups[text164_masks[mono].group];
      int pass_;for(pass_=0;pass_<2;pass_++){
        u16 pc=text164_expect(mono,ix)?colors[pass_?g->shadow:g->face]:0,val;
#ifdef RT187_AA_TEXT
        if(pc && !pass_ && TEXT187_BPP2(&text164_masks[mono])){
          /* v187: the level whose source colour is nearest (make_text187's rule) */
          int k,best=0,bd=1<<30,lvi[3];lvi[0]=g->lv[0];lvi[1]=g->lv[1];lvi[2]=g->face;
          for(k=0;k<3;k++){u16 a=colors[ix],b=colors[lvi[k]];int dr=(a&31)-(b&31),dg=((a>>5)&31)-((b>>5)&31),db=((a>>10)&31)-((b>>10)&31),d=dr*dr+dg*dg+db*db;if(d<bd){bd=d;best=k;}}
          pc=colors[lvi[best]];
        }
#endif
        val=psx2rgb(pc)&0x7fff;
        if(pass_ && !g->shadow)pc=0;
        if(pc && !val)val=1;if(semi)val|=pc&0x8000;((u16*)(rgb+pass_*rb*h+y*rb))[x]=pc?val:0;
      }
      continue;
    }
#endif
#ifdef HUD164_FOUR_BIT
    if(asset<31)ix=HUD164_Q(asset<28?asset+1:asset+19,ix);
#endif
    {u16 pc=colors[ix],val=psx2rgb(pc)&0x7fff;if(pc && !val)val=1;if(semi)val|=pc&0x8000;((u16*)(rgb+y*rb))[x]=val;}
  }
  x=12;y=20;W=flip?w*3/2:w;H=flip?h*3/2:h;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;bg67_valid=bg67_still=0;memset(bg67_prepared,0,sizeof(bg67_prepared));
  SetFGPen(&gc,0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++){
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
#ifdef RT164_MONO_TEXT
    if(mono>=0){
      /* shadow first, face second, in both passes */
      const Text164Mask *m=&text164_masks[mono];const Text164Group *g=&text164_groups[m->group];
      static u16 mplut[2][8];int part;
      for(part=g->shadow?1:0;part>=0;part--){
        if(!pass){
          c=cel_new(CEL_FLAGS&~(CCB_PACKED|CCB_LDPLUT),rgb+part*rb*h,0,PRE0_LINEAR|PRE0_BPP_16|((u32)(h-1)<<6),((u32)(rb/4-2)<<16)|(w-1)|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
          place_ccb(c,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H),w,h);
          if(part){c->ccb_XPos+=(c->ccb_HDX>>4)+c->ccb_VDX;c->ccb_YPos+=(c->ccb_HDY>>4)+c->ccb_VDY;}
        }else{
          u16 pc=colors[part?g->shadow:g->face],val=psx2rgb(pc)&0x7fff;
          if(pc && !val)val=1;if(semi)val|=pc&0x8000;
          memset(mplut[part],0,sizeof(mplut[part]));
          if(part) TEXT187_SHADE(mplut[part],m,pc?val:0);
          else {
#define O187C(i) (colors[(i)]?((psx2rgb(colors[(i)])&0x7fff)?((psx2rgb(colors[(i)])&0x7fff)|(semi?colors[(i)]&0x8000:0)):(1|(semi?colors[(i)]&0x8000:0))):0)
            TEXT187_FACE(mplut[part],m,g,O187C);
#undef O187C
          }
          c=cel_new(TEXT164_FLAGS,(void*)(text164_words+m->offset),mplut[part],TEXT187_PRE0(m),
            ((u32)(m->wpr-2)<<PRE1_WOFFSET8_SHIFT)|(m->w-1)|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
          text164_place(c,m,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H),w,h,part);
        }
      }
    }else
#endif
    if(!pass){
      c=cel_new(CEL_FLAGS&~(CCB_PACKED|CCB_LDPLUT),rgb,0,PRE0_LINEAR|PRE0_BPP_16|((u32)(h-1)<<6),((u32)(rb/4-2)<<16)|(w-1)|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
      place_ccb(c,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H),w,h);
    }else if(asset<31){
      const Hud45Asset *r=&hud45_assets[asset<28?asset+1:asset+19];
      for(j=0;j<32;j++){u16 pc=j && r->rep[j]?colors[r->rep[j]]:0,val=psx2rgb(pc)&0x7fff;plut[j]=pc?(val?val:1):0;if(semi)plut[j]|=pc&0x8000;}
      {u16 masked[2][32];int part,parts;u32 mode=coded143_pmode(plut,semi,r->bpp);
        parts=mode==0xffffffffu?2:1;if(parts==2)coded143_masks(masked,plut);
        for(part=0;part<parts;part++){
          c=cel_new(CEL_FLAGS|(parts==2?(part?PMODE_ONE:PMODE_ZERO):mode),(void*)((const u8*)hud45_words+r->offset),parts==2?masked[part]:plut,
            (r->bpp==4?PRE0_BPP_4:PRE0_BPP_6)|((u32)(h-1)<<6),(w-1)|PRE1_TLLSB_PDC0,semi?PIXC_STP_AVG:PIXC_OPAQUE);
          place_ccb(c,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H),w,h);
        }cel_flush();
      }
    }else{
      memset(&e,0,sizeof(e));e.kind=V_UI140;e.id=3;e.w=128;e.h=70;e.src=loading59_source;
      pi=asset==33?toasty60_texture(&e,u,v,w,h,clut,semi,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H)):
        loading59_draw(&e,u,v,w,h,clut,semi,x,y+(flip?H:0),x+W,y+(flip?H:0),x,y+(flip?0:H));
      if(!pi)rt_fatal("native UI dispatch failed");
    }
    cel_flush();
  }
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for(k=0;k<320*240/2;k++)if(a[k]!=b[k]){if(!rt140_oracle[7]){rt140_oracle[8]=k;rt140_oracle[9]=a[k];rt140_oracle[10]=b[k];}rt140_oracle[7]++;}
  rt140_oracle[3]=asset;rt140_oracle[4]=level;rt140_oracle[5]=flip;
  if(rt140_oracle[7]){rt140_oracle[1]=99;return;}
  rt140_oracle[2]++;if(rt140_oracle[2]==612)rt140_oracle[1]=100;
}
#endif
