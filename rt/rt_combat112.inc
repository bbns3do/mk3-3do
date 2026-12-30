volatile u32 rt112[24]={0x53313243};
void rt112_prepare(int fighter,int table,int anim)
{
  int i,j;char file[64];long bytes;const u8 *p;
#ifdef RT225_ROSTER
  if(fighter==17)fighter=0;   /* v226: Noob Saibot draws from Kano's bank */
#endif
  if(!((fighter==4 && table==1 && anim==3) || (table==0 && anim==64)))return;
  if(!cset[fighter] || !cset[fighter]->hdr)return;
  rt112[1]++;
  for(i=0;i<(int)(sizeof(combat112_specs)/sizeof(combat112_specs[0]));i++)if(combat112_specs[i].set==fighter) {
    for(j=0;j<combat112_specs[i].count;j++)if(!cset[fighter]->chunk[32+j]) {
      sprintf(file,"%s/%s.C%02d",combat112_specs[i].dir,combat112_specs[i].name,32+j);
      /* This runs at animation selection before rendering, not in cel_get.
         LoadFile does not overwrite the shared decompression scratch. */
      p=rt_load_disc_file(file,&bytes);if(!p)rt_fatal("finisher cel load failed");
      cset[fighter]->chunk[32+j]=p;cset[fighter]->csize[32+j]=bytes;
      rt112[2]++;rt112[3]+=(u32)bytes;rt112[7]+=(u32)bytes;
      if(rt112[7]>rt112[8])rt112[8]=rt112[7];
    }
  }
  rt109_memory();
}
#ifdef RT245_KAHN
#define RT245_KEEP && s!=16   /* his death's pictures */
#else
#define RT245_KEEP
#endif
void rt112_begin_round(void)
{
  int s,j;
  /* Previous DrawCels calls are synchronous. Finish pending clear I/O and
     any native submission before releasing pointers referenced by a draw. */
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cel_flush();rt112[4]++;
  for(s=0;s<NCSET;s++)if(cset[s] RT245_KEEP)for(j=32;j<NCCH;j++)if(cset[s]->chunk[j]) {
    FreeMem((void*)cset[s]->chunk[j],-1);cset[s]->chunk[j]=0;
    rt112[5]++;rt112[6]+=(u32)cset[s]->csize[j];rt112[7]-=(u32)cset[s]->csize[j];cset[s]->csize[j]=0;
  }
  rt109_memory();
}
