/* v166: cheaper Graveyard scenery palettes during fades.
   A scenery palette is rebuilt every tick while it fades. Only the colour
   indices some cell actually draws are read (cell PLUT fill and far PLUT
   fill), so only those are computed, and a fading colour is computed with a
   32-entry component table for the fade level instead of fade1() plus
   psx2rgb() per entry. The result is identical to the generic loop. */
#ifdef RT166_PALETTES
volatile u32 rt166[12]={0x43313636};   /* magic, palette builds, faded builds, entries built, chain refreshes, refresh fallbacks, check mismatches */
static u32 grave166_mask[GRAVE127_PALS][2];
static const u8 *grave166_mask_bank;
static int grave166_level=-1;
static u8 grave166_table[32];
static void grave166_masks(void)
{
  const Grave127Cell *cells=(const Grave127Cell*)(t8_blob+GRAVE127_OFFSET+16);
  int i,j;
  memset(grave166_mask,0,sizeof(grave166_mask));
  for(i=0;i<GRAVE127_GROUPS;i++)for(j=0;j<32;j++){
    int k=cells[i].rep[j];
    if(k && cells[i].palette<GRAVE127_PALS)grave166_mask[cells[i].palette][k>>5]|=1u<<(k&31);
  }
#ifdef RT198_PIT
  /* v198: and the colours of the Pit fall's shaft cells (rt_pit198.inc) */
  for(i=0;i<GRAVE127_PALS;i++){grave166_mask[i][0]|=pit198_fall_masks[i][0];grave166_mask[i][1]|=pit198_fall_masks[i][1];}
#endif
#ifdef RT193_MIXED
  /* v193: a mixed-palette cell's colours (codes palette<<6|index just before its pixels) */
  for(i=0;i<GRAVE127_GROUPS;i++)if(cells[i].palette&0x8000){
    const u16 *codes=(const u16*)(t8_blob+cells[i].offset-64);
    for(j=1;j<32;j++)if(codes[j]!=0xffff){int pi=codes[j]>>6,k=codes[j]&63;if(pi<GRAVE127_PALS)grave166_mask[pi][k>>5]|=1u<<(k&31);}
  }
#endif
#ifdef GRAVE139_OFFSET
#ifdef GRAVE139_CELLS
#define GRAVE166_FARCELLS GRAVE139_CELLS
#else
#define GRAVE166_FARCELLS 3
#endif
  {
    /* far cells: 84-byte records, 16-bit codes (palette*64+index+1) at +20 */
    const u32 *h=(const u32*)(t8_blob+GRAVE139_OFFSET);
    if(h[0]==0x47313339)for(i=0;i<(int)h[2] && i<GRAVE166_FARCELLS;i++){
      const u16 *rep=(const u16*)(t8_blob+h[7]+84*i+20);
      for(j=0;j<32;j++)if(rep[j]){
        int code=rep[j]-1,pi=code>>6,k=code&63;
        if(pi<GRAVE127_PALS)grave166_mask[pi][k>>5]|=1u<<(k&31);
      }
    }
  }
#endif
  grave166_mask_bank=t8_blob;
}
/* pal->colors[j] = the generic loop's value for every used j:
   pc = j<n ? CLUT_C(cl,j) : 0;  c = psx2rgb(pc)&0x7fff;  pc ? (c?c:1) : 0 */
static void grave166_colors(Grave127Palette *pal,int index,Clut *cl)
{
  const u32 *m;int w,n=cl->n;
  if(grave166_mask_bank!=t8_blob)grave166_masks();
  m=grave166_mask[index];rt166[1]++;
  if(cl->fsrc && cl->flevel>=0){
    const u16 *src=cl->fsrc;int lvl=cl->flevel;
    if(lvl!=grave166_level){
      int v;for(v=0;v<32;v++){int f=(v*lvl)>>7;grave166_table[v]=(u8)(f>31?31:f);}
      grave166_level=lvl;
    }
    rt166[2]++;
    for(w=0;w<2;w++){
      u32 bits=m[w];int j=w*32;
      for(;bits;bits>>=1,j++)if(bits&1){
        u16 col;
        if(j>=n)col=0;
        else {
          u32 s=src[j];
          col=(u16)(((u32)grave166_table[s&31]<<10)|((u32)grave166_table[(s>>5)&31]<<5)|grave166_table[(s>>10)&31]);
          if(!col && j)col=1;               /* faded entries but the first carry STP: never transparent */
        }
        pal->colors[j]=col;rt166[3]++;
      }
    }
  }else{
    for(w=0;w<2;w++){
      u32 bits=m[w];int j=w*32;
      for(;bits;bits>>=1,j++)if(bits&1){
        u16 pc=j<n?CLUT_C(cl,j):0,c=psx2rgb(pc)&0x7fff;
        pal->colors[j]=pc?(c?c:1):0;rt166[3]++;
      }
    }
  }
#ifdef RT166_CHECK
  {
    int j;
    for(j=0;j<64;j++)if((m[j>>5]>>(j&31))&1){
      u16 pc=j<n?CLUT_C(cl,j):0,c=psx2rgb(pc)&0x7fff;
      if(pal->colors[j]!=(pc?(c?c:1):0)){rt166[6]++;rt_fatal("v166 scenery palette mismatch");}
    }
  }
#endif
}
#endif
