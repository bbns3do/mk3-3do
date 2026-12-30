#ifdef RT138_MIXED_ONLY
volatile u32 rt138_mixed[16]={0x5331384d};
void rt138_mixed_step(unsigned long tick)
{
  Clut saved[GRAVE127_PALS],*cl[GRAVE127_PALS];int levels[GRAVE127_PALS];
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  int i,j,plane,pattern,first=-1,pass;u32 k,*a,*b;Item keep;GrafCon gc;Rect rc;Grave135Prim p;
  if(tick<200 || rt138_mixed[1]==99 || rt138_mixed[1]==100)return;
  rt138_mixed[1]=1;plane=rt138_mixed[2]%5+1;pattern=rt138_mixed[2]/5;
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==plane){first=cells[i].palette;break;}
  for(i=0;i<GRAVE127_PALS;i++){
    levels[i]=pattern==1?4:pattern==5?128:pattern==6?0:64;
    if(i==first && pattern>=2 && pattern<=4)levels[i]=pattern==2?4:pattern==3?128:0;
    cl[i]=find_clut(grave127_palette[i].id);if(!cl[i])rt_fatal("mixed oracle palette");saved[i]=*cl[i];
    cl[i]->fsrc=grave127_pal_sources[i]+2;cl[i]->flevel=levels[i];cl[i]->ver=++clut_ver;grave127_palette[i].valid=0;
  }
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==plane)for(j=0;j<32;j++)grave131_merged_pluts[i][j]=grave131_color(cells[i].palette,cells[i].rep[j],levels[cells[i].palette]);
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}cel_flush();keep=cur_bitmap;bg67_valid=bg67_still=0;memset(bg67_prepared,0,sizeof(bg67_prepared));
  SetFGPen(&gc,0x14a5);rc.rect_XLeft=rc.rect_YTop=0;rc.rect_XRight=320;rc.rect_YBottom=240;
  for(pass=0;pass<2;pass++){
    cur_bitmap=pass?sc.sc_BitmapItems[sc.sc_curScreen]:bg67_item;FillRect(cur_bitmap,&gc,&rc);npool=0;
    if(!pass){for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].plane==plane){
      const Grave127Cell *r=&cells[i];CCB *c=cel_new(CEL_FLAGS,(void*)(t8_blob+r->offset),grave131_merged_pluts[i],((u32)(r->h-1)<<6)|(r->bpp==4?PRE0_BPP_4:PRE0_BPP_6),(r->w-1)|PRE1_TLLSB_PDC0,0x1f001f00u);
      grave131_place(c,r->x+grave127_x[plane-1]-160,r->y+grave127_y[plane-1],r->w,r->h,0);
    }}else{p.plane=plane;p.worldx=160;p.worldy=0;rt135_draw(&p);}
    cel_flush();
  }
  for(i=0;i<GRAVE127_PALS;i++){*cl[i]=saved[i];grave127_palette[i].valid=0;}
  cur_bitmap=keep;buffer_cleared=frame_cleared=clear_pix_ok=0;scr_clear=-1;
  a=(u32*)bg67_buffer;b=(u32*)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  for(k=0;k<320*240/2;k++)if(a[k]!=b[k]){
    u16 ah=(u16)(a[k]>>16),al=(u16)a[k],bh=(u16)(b[k]>>16),bl=(u16)b[k];
    if((ah==bh || (ah==1 && bh==0x400)) && (al==bl || (al==1 && bl==0x400))){rt138_mixed[12]+=(ah!=bh)+(al!=bl);continue;}
    if(!rt138_mixed[7]){rt138_mixed[8]=k;rt138_mixed[9]=a[k];rt138_mixed[10]=b[k];}rt138_mixed[7]++;
  }
  rt138_mixed[3]=plane;rt138_mixed[4]=pattern;
  if(rt138_mixed[7]){rt138_mixed[1]=99;return;}rt138_mixed[2]++;if(rt138_mixed[2]==35)rt138_mixed[1]=100;
}
#endif
