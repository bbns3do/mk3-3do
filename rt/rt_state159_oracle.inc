#if defined(RT156_CHECK) && defined(RT131_ORACLE)
/* Force the original limits after the graphics fixtures, while retaining
   active metadata and all already allocated command/palette addresses. */
static void state159_selftest(void)
{
  VEnt *copy,*last;CCB *first,*node,keep;CelSet *sets[NCSET];
  u16 saved_a,saved_b;int i,j,bytes=nvram*sizeof(VEnt);
  if(rt159[10])return;
  copy=(VEnt*)rt156_alloc(bytes?bytes:4);
  if(bytes)memcpy(copy,vram,bytes);
  vram159_reserve(NVENT);
  if(vram_capacity!=NVENT || (bytes && memcmp(copy,vram,bytes)))rt_fatal("grown VRAM map changed active entries");
  FreeMem(copy,bytes?bytes:4);
  last=&vram[NVENT-1];
  {VEnt saved=*last;last->sum1=0x15915915u;if(last->sum1!=0x15915915u)rt_fatal("VRAM map endpoint");*last=saved;}
  first=pool159_at(0);keep=*first;
  for(i=0;i<POOLN;i++){
    node=pool159_at(i);
    for(j=0;j<i;j++)if(node==pool159_at(j))rt_fatal("generic command addresses overlap");
  }
  if(first!=pool159_at(0) || memcmp(first,&keep,sizeof(keep)) || rt159[5]!=POOLN/POOL159_BLOCK)rt_fatal("command block lifetime/capacity");
  node=pool159_at(POOLN-1);keep=*node;node->ccb_Width=159;
  if(node->ccb_Width!=159)rt_fatal("command endpoint");*node=keep;
  for(i=0;i<NCSET;i++){
    sets[i]=cset[i];cset159_get(i);
    for(j=0;j<i;j++)if(cset[i]==cset[j])rt_fatal("fighter set aliases");
  }
  for(i=0;i<NCSET;i++)if(sets[i] && sets[i]!=cset[i])rt_fatal("fighter set lifetime");
  text159_reserve();saved_a=text42_pluts[0][0];saved_b=text42_pluts[NOBJC-1][15];
  text42_pluts[0][0]=0x159;text42_pluts[NOBJC-1][15]=0x591;
  if(((u32)text42_pluts&3) || text42_pluts[0][0]!=0x159 || text42_pluts[NOBJC-1][15]!=0x591)rt_fatal("text palette capacity/alignment");
  text42_pluts[0][0]=saved_a;text42_pluts[NOBJC-1][15]=saved_b;
  rt159[11]=POOLN;rt159[12]=nvram;rt159[10]=1;
}
#endif
