#ifdef RT131_ORACLE
extern volatile u32 rt133[];
volatile u32 rt138_oracle[16]={0x5331384f};
static const u8 *grave138_ref;
void rt138_shadow_step(unsigned long tick)
{
  static const int xs[3]={96,-24,290},ys[3]={194,-8,230};
  static u16 mask_plut[32];
  int code,index,flip,pos,bg,pass;const u32 *r;u32 stub[2],*a,*b,k;CCB *c;Item keep;GrafCon gc;Rect rc;long bytes;
  if(rt133[1]!=100 || rt138_oracle[1]==99 || rt138_oracle[1]==100)return;
  if(!grave138_ref){grave138_ref=rt_load_disc_file("SHDW138.BIN",&bytes);if(!grave138_ref || ((u32*)grave138_ref)[0]!=0x53313338)rt_fatal("shadow oracle file");mask_plut[1]=1;rt138_oracle[1]=1;}
  code=(int)rt138_oracle[2];index=code%32;code/=32;flip=code%4;code/=4;pos=code%3;code/=3;bg=code%2;
  r=(const u32*)(grave138_ref+16+16*index);stub[0]=0x4d4b3343u;stub[1]=r[0];rt138_oracle[3]=r[0];rt138_oracle[4]=flip;rt138_oracle[5]=pos;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;bg67_valid=bg67_still=0;memset(bg67_prepared,0,sizeof(bg67_prepared));
  SetFGPen(&gc,bg?0x7fff:0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++){
    int x=xs[pos],y=ys[pos],w=(int)r[1],h=(int)r[2],sh=h>>2;
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
    if(!pass){
      c=cel_new(CEL_FLAGS,(void*)(grave138_ref+r[3]),mask_plut,((u32)(h-1)<<6)|PRE0_BPP_1,(w-1)|PRE1_TLLSB_PDC0,0x9f019f01u);
      place_ccb(c,(flip&1)?x+w:x,(flip&2)?y+sh:y,(flip&1)?x:x+w,(flip&2)?y+sh:y,(flip&1)?x+w:x,(flip&2)?y:y+sh,w,h);cel_flush();
    }else{
      c=grave138_make_shadow(stub,x,y,w,h,flip,0);
      if(c){c->ccb_Flags|=CCB_LAST;DrawCels(cur_bitmap,c);}
    }
  }
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for(k=0;k<320*240/2;k++)if(a[k]!=b[k]){if(!rt138_oracle[7]){rt138_oracle[8]=k;rt138_oracle[9]=a[k];rt138_oracle[10]=b[k];}rt138_oracle[7]++;}
  if(rt138_oracle[7]){rt138_oracle[1]=99;return;}
  rt138_oracle[2]++;if(rt138_oracle[2]==768)rt138_oracle[1]=100;
}
#endif
