#if defined(RT156_POOLS) && defined(RT156_CHECK) && defined(RT131_ORACLE)
void rt156_hud_selftest(void)
{
  static int done;static u_long a[4],b[4];static u16 colors[256];
  Hud156Fallback *arena;CCB keep;u16 palette[32];OTab tables[4];
  int i,old_notabs,old_objc,start,slot;u_short id=GetClut(0,510);
  if(done || rt151_oracle[1]!=100)return;done=1;
  if(hud45_owned)rt_fatal("HUD pool fixture found live owner");
  for(i=1;i<256;i++)colors[i]=(u16)(0x8000|i);LoadMk3Palette(colors,256,0,510);
  old_notabs=notabs;old_objc=nobjc_frame;memcpy(tables,otabs,sizeof(tables));
  start=hud45_cursor;
  for(i=0;i<32;i++)rt_hud45_draw(a+1,27,0,id,10,20,60,7,0,0);
  arena=hud156_fallback;slot=(start+32)&63;
  for(i=0;i<32;i++)rt_hud45_draw(b+1,28,0,id,80,20,30,3,0,0);
  if(hud45_owned!=64 || !arena || arena!=hud156_fallback)rt_fatal("HUD fallback capacity");
  keep=arena->nodes[slot];memcpy(palette,arena->palettes[slot],sizeof(palette));
  ClearOTag(a+1,1);
  if(hud156_fallback!=arena || hud45_owned!=32 || memcmp(&keep,&arena->nodes[slot],sizeof(keep)) || memcmp(palette,arena->palettes[slot],sizeof(palette)))rt_fatal("HUD fallback sibling lifetime");
  ClearOTag(b+1,1);
  if(hud156_fallback || hud45_owned)rt_fatal("HUD fallback pool not collected");
  memcpy(otabs,tables,sizeof(tables));notabs=old_notabs;nobjc_frame=old_objc;rt156[15]++;
#ifdef RT157_SCRATCH
  {extern void rt157_scratch_selftest(void),rt157_io_selftest(void);rt157_scratch_selftest();rt157_io_selftest();}
#endif
  state159_selftest();
#ifdef RT161_GAMEPLAY
{extern void process161_selftest(void);process161_selftest();}
#endif
#ifdef RT160_COLD
  {extern void rt160_cold_selftest(void);rt160_cold_selftest();}
#endif
}
#endif
