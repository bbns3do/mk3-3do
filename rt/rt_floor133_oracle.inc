#ifdef RT131_ORACLE
volatile u32 rt133[16]={0x53313346};
void rt133_step(unsigned long tick)
{
  static const long oc[12]={-340*65536L,-320*65536L,-300*65536L,-128*65536L,-32768,0,32768,128*65536L,280*65536L,300*65536L,320*65536L,340*65536L};
  static const long dx[7]={-163840,-81920,-32768,0,32768,81920,163840};
  static const int ypos[3]={-12,194,225};
  extern unsigned short skew_constpal;
  FloorPrim f;const T8Floor *asset;const u8 *pixels;u16 *palette;
  int code,i,n,start,end,t,pass,cels;u32 k,*a,*b;Item keep;GrafCon gc;Rect rc;
  if(tick<200 || rt131[1]!=100 || rt133[1]==99 || rt133[1]==100)return;
  asset=floor8();if(!asset || bg67_item<0)rt_fatal("floor oracle not initialized");
  pixels=t8_blob+(((u32)asset->o_hi<<16)|asset->o_lo);palette=t8_plut(T8MAX,asset->rep,skew_constpal);
  memset(&f,0,sizeof(f));f.clut=skew_constpal;f.base=320;f.n=48;f.h=47;
  code=(int)rt133[2];f.oc=oc[code%12];code/=12;f.dx=dx[code%7];code/=7;f.y0=ypos[code%3];
  rt133[3]=(u32)f.oc;rt133[4]=(u32)f.dx;rt133[5]=(u32)f.y0;
  n=f.h<f.n?f.h:f.n;start=f.y0<0?-f.y0:0;end=240-f.y0;if(n>end)n=end;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;bg67_valid=bg67_still=0;memset(bg67_prepared,0,sizeof(bg67_prepared));
  SetFGPen(&gc,0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++) {
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
    if(!pass)for(i=start;i<n;i++) {
      t=floor56_t(&f,i);floor56_cel(pixels,palette,t/flr_rowt,t%flr_rowt,320,1,f.y0+i);
    }
    if(pass) {
      cels=(int)rt56_floor[3];floor56_draw(&f);cels=(int)rt56_floor[3]-cels;
      if((u32)cels>rt133[6])rt133[6]=cels;
    }
    cel_flush();
  }
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for(k=0;k<320*240/2;k++)if(a[k]!=b[k]) {
    if(!rt133[7]){rt133[8]=(k%160)*2;rt133[9]=k/160;rt133[10]=a[k];rt133[11]=b[k];}
    rt133[7]++;
  }
  if(rt133[7]){rt133[1]=99;return;}
  rt133[2]++;if(rt133[2]==252)rt133[1]=100;
}
#endif
