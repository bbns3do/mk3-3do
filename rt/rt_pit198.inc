/* v198: the Pit fatality's fall, native.

   The fighting bank (ARTPIT.BIN) holds the bridge, the far planes and the top of
   the shaft. The fall adds two files, read while the screen holds still:

   - PITFALL.BIN at the white flash: the rest of the shaft as shared block cells
     (a block image placed many times is stored once; mirrored blocks are drawn
     flipped) and the saws and the slab as stage tiles (their records are in the
     fighting bank, their pixels here: t8_pixels). Its pixels are ordered so the
     ones seen only on the way down come last, from a 2 KB boundary;
   - PITGORE.BIN at the pause before the mulch, after that tail is freed: the
     body parts and blood bursts the mulch shows. Each pit65_fixups slot (an image
     offset from pit_anims) is pointed at its copy and restored afterwards.

   Both are freed when the next round starts (rt198_fall_release). */
volatile u32 rt198[16]={0x50313938};
/* [1] fall loads [2] trims [3] gore loads [4] releases [5] fall-file bytes held
   [6] cells drawn last frame [7] most cells in a frame [8] cells skipped (freed)
   [9] free memory after the fall load [10] after the gore load [11] load ms */
typedef struct {u16 palette,slot;s16 x,y;u16 w,h;u32 offset,bpp;} Pit198Cell;
typedef struct {u16 palette,pad;u8 rep[32];u16 colors[32];u32 ver;} Pit198Slot;
static long rt198_alloc;            /* bytes of the fall pieces still held */
static u32 rt198_saved[PIT198_GORE_SLOTS];
static Grave135Prim rt198_prims[2];
extern unsigned long *pit65_fixups[],*pit65_fixups_end[];
extern void *pit_anims[];   /* as RT168_ANIMS declares it */
static u32 rt198_free(void){MemInfo d,v;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);return (u32)(d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree);}
static u8 *rt198_read(const char *name,long want,long *alloc)
{
  long a=(want+2047)&~2047L,got;u8 *m;
  if(rt_disc_file_size(name)!=want)rt_fatal("v198 Pit fall file size");
  m=(u8*)AllocMem(a,MEMTYPE_ANY);
  if(!m){mem_report("v198 fall");rt_fatal("v198 Pit fall file memory");}
  got=rt_read_disc_file(name,m,a);
  if(got!=want)rt_fatal("v198 Pit fall file read");
  rt44_file(name,m,(u32)got);rt57_file(name,m,(u32)got);
  *alloc=a;return m;
}
/* The pixels of planes 1 and 2 (the bridge and the wall behind it), in pieces read at the
   stage start and kept. Once the fall has left them behind they are lent: the gore is
   read into the first piece, which is read again when the round ends. Nothing is
   allocated or freed for them after the stage start, so a fatality leaves no holes. */
void rt198_tail_load(void)
{
  long a;int k;char name[32];
  for(k=0;k<STAGE198_TAIL_FILES;k++)if(!rt198_tail[k]){
    sprintf(name,"BKGDS\\ARTPIT%d.BIN",k+2);
    rt198_tail[k]=rt198_read(name,stage198_tail_bytes[k],&a);rt198[12]++;
  }
  bg150_invalidate();
}
static long rt198_band_alloc;
static u8 *rt198_gore_own;   /* v220: the gore in its own block, the tail planes kept (none lent: no black band at the bottom) */
#define RT220_GORE_ROOM ((PIT198_GORE_BYTES+2047)&~2047L)
/* v220: the early release (the camera past y 320) only when memory is short: a strip of planes 1
   and 2 is still on screen at the bottom (it was drawn black) */
/* v221: the gore read at the fatality's start (with the shaft), into its own block if there is one */
void rt221_gore_preload(void)
{
  if(rt198_gore_own || rt198_tail_lent)return;
  if((rt198_gore_own=(u8*)AllocMem(RT220_GORE_ROOM,MEMTYPE_ANY))!=0)
    if(rt_read_disc_file("BKGDS\\PITGORE.BIN",rt198_gore_own,RT220_GORE_ROOM)!=PIT198_GORE_BYTES)rt_fatal("v198 Pit gore file read");
}
void rt198_tail_free(void);
void rt220_tail_free_early(void)
{
  if(rt198_free()>=(u32)RT220_GORE_ROOM+32768u)return;
  rt198_tail_free();
}
void rt198_tail_free(void)
{
  if(rt198_tail_lent)return;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cel_flush();bg150_invalidate();
  memset(grave143_cels,0,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);   /* no CEL keeps a pointer into them */
  rt198_tail_lent=1;rt198[13]++;
}
static void rt198_tail_restore(void)
{
  if(!rt198_tail_lent)return;
  if(rt_read_disc_file("BKGDS\\ARTPIT2.BIN",rt198_tail[0],(stage198_tail_bytes[0]+2047)&~2047L)!=stage198_tail_bytes[0])rt_fatal("v198 Pit plane file read");
  rt198_tail_lent=0;bg150_invalidate();rt198[14]++;
}
void rt198_fall_load(void)
{
  const u32 *h;u32 start=rt_msec();
  int k;char name[32];
  if(rt198_fall_mem)return;
  cel_flush();
#ifdef RT201_FALL_TRIM
  {extern void process161_trim(void);process161_trim();}   /* v201 test: blocks the fight's process pool grew by */
#endif
  /* in 16 KB pieces: after a fatality the free memory may be in several places */
  for(k=0;k<PIT198_FALL_FILES;k++){
    long a,want=k+1<PIT198_FALL_FILES?PIT198_FALL_CHUNK:PIT198_FALL_BYTES-k*PIT198_FALL_CHUNK;
    sprintf(name,"BKGDS\\PITFL%d.BIN",k);rt198_fallp[k]=rt198_read(name,want,&a);rt198_alloc+=a;
  }
  rt198_fall_mem=rt198_fallp[0];
#ifdef RT220_BAND_BYTES
  if(!rt198_band){long a;rt198_band=rt198_read("BKGDS\\ARTPITB.BIN",RT220_BAND_BYTES,&a);rt198_band_alloc=a;bg150_invalidate();}   /* v220 */
#endif
  h=(const u32*)rt198_fall_mem;
  if(h[0]!=0x50313938 || h[1]!=PIT198_FALL_BYTES || h[2]!=PIT198_FALL_CELLS || h[4]!=PIT198_FALL_KEEP || h[5]!=PIT198_FALL_SLOTS)
    rt_fatal("v198 Pit fall file header");
  tmemo_drop_all();
  rt198[1]++;rt198[5]=(u32)rt198_alloc;rt198[9]=rt198_free();rt198[11]=rt_msec()-start;
}
/* At the bottom: the cells seen only on the way down are let go, then the gore comes in. */
void rt198_fall_bottom(void)
{
  const u32 *h;u32 i,n;unsigned long **slot;
  if(!rt198_fall_mem || rt198_gore)return;
  cel_flush();
  /* v220: the gore in a block of its own if there is one: the planes and the shaft cells stay */
  if(rt198_gore_own)rt198_gore=rt198_gore_own;   /* v221: read at the start */
  else if(!rt198_tail_lent && (rt198_gore_own=(u8*)AllocMem(RT220_GORE_ROOM,MEMTYPE_ANY))!=0){
    if(rt_read_disc_file("BKGDS\\PITGORE.BIN",rt198_gore_own,RT220_GORE_ROOM)!=PIT198_GORE_BYTES)rt_fatal("v198 Pit gore file read");
    rt198_gore=rt198_gore_own;
  }else{
  /* the shaft cells seen only on the way down are let go: room for the mulch's own needs */
  {int k;for(k=PIT198_FALL_KEEP/PIT198_FALL_CHUNK;k<PIT198_FALL_FILES;k++)if(rt198_fallp[k]){
     long a=((k+1<PIT198_FALL_FILES?PIT198_FALL_CHUNK:PIT198_FALL_BYTES-k*PIT198_FALL_CHUNK)+2047)&~2047L;
     FreeMem(rt198_fallp[k],a);rt198_fallp[k]=0;rt198_alloc-=a;}
   rt198[2]++;rt198[5]=(u32)rt198_alloc;}
  rt198_tail_free();       /* (already, unless the camera stopped high) */
  cel_flush();
  if(PIT198_GORE_BYTES>stage198_tail_bytes[0])rt_fatal("v198 Pit gore larger than its room");
  if(rt_read_disc_file("BKGDS\\PITGORE.BIN",rt198_tail[0],(stage198_tail_bytes[0]+2047)&~2047L)!=PIT198_GORE_BYTES)rt_fatal("v198 Pit gore file read");
  rt198_gore=rt198_tail[0];
  }
  h=(const u32*)rt198_gore;n=(u32)(pit65_fixups_end-pit65_fixups);
  if(h[0]!=0x47313938 || h[1]!=PIT198_GORE_BYTES || h[2]!=PIT198_GORE_SLOTS || n!=PIT198_GORE_SLOTS)rt_fatal("v198 Pit gore file header");
  for(i=0,slot=pit65_fixups;i<n;i++,slot++){rt198_saved[i]=(u32)**slot;**slot=(unsigned long)(rt198_gore+h[3+i])-(unsigned long)pit_anims;}
  tmemo_drop_all();
  rt198[3]++;rt198[10]=rt198_free();
}
void rt198_fall_release(void)
{
  u32 i;unsigned long **slot;
  if(!rt198_fall_mem && !rt198_gore && !rt198_tail_lent)return;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cel_flush();
  if(rt198_gore){
    for(i=0,slot=pit65_fixups;slot<pit65_fixups_end;i++,slot++)**slot=rt198_saved[i];
    rt198_gore=0;
    if(rt198_gore_own){FreeMem(rt198_gore_own,RT220_GORE_ROOM);rt198_gore_own=0;}
  }
  {int k;for(k=0;k<PIT198_FALL_FILES;k++)if(rt198_fallp[k]){
     FreeMem(rt198_fallp[k],((k+1<PIT198_FALL_FILES?PIT198_FALL_CHUNK:PIT198_FALL_BYTES-k*PIT198_FALL_CHUNK)+2047)&~2047L);rt198_fallp[k]=0;}
   rt198_fall_mem=0;rt198_alloc=0;}
  if(rt198_band){FreeMem(rt198_band,rt198_band_alloc);rt198_band=0;}   /* v220 */
  rt198_tail_restore();
  /* the mulch runs about 35 processes (a fight 18): the process pool grew by five blocks
     (24 KB). Give back the blocks that are all free again, so the next fall finds its room. */
  {extern void process161_trim(void);process161_trim();}
  tmemo_drop_all();tile168_forget();
  rt198[4]++;rt198[5]=0;rt198[15]=rt198_free();
}
/* the shaft cells follow plane 1's own cells in the display list */
int rt198_layer(u_long *ot,int worldx,int worldy)
{
  Grave135Prim *p;
  if(!rt198_fall_mem)return 0;
  p=&rt198_prims[frame_no&1];
  p->r0=p->g0=p->b0=0;p->code=0xf5;p->plane=1;p->worldx=worldx;p->worldy=worldy;p->stamp=frame_no;
  AddPrim(ot,p);return 1;
}
/* an image of the mulch: its slot points at a (page, u, v) record in the gore file, a stage tile */
int rt198_gore_img(const void *img)
{return rt198_gore && (u32)img-(u32)rt198_gore<(u32)PIT198_GORE_BYTES && rt168_known(img);}
/* a gore record's colours, in the gore file's scratch (one 32-colour table and a key per record) */
static u16 *rt198_gore_plut(const T8Tile *t,u_short clutid)
{
  int r=((const u8*)t-(rt198_gore+PIT198_GORE_RECS_AT))/48;
  u8 *s=rt198_gore+PIT198_GORE_SCRATCH_AT+68*r;Clut *cl=find_clut(clutid);
  u32 key=((u32)clutid<<16)^(cl?cl->ver:0)^0x80000000u;
  if(*(u32*)(s+64)!=key){
    if(*(u32*)(s+64))cel_flush();      /* a cel queued this frame may read the old colours */
    build_plut((u16*)s,t->rep,cl,1);*(u32*)(s+64)=key;
  }
  return (u16*)s;
}
static int rt198_is_prim(const void *p){return (u32)p>=(u32)rt198_prims && (u32)p<(u32)(rt198_prims+2);}
static void rt198_draw(const void *vp)
{
  const Grave135Prim *p=(const Grave135Prim*)vp;
  const u32 *h=(const u32*)rt198_fall_mem;
  const Pit198Cell *cell;Pit198Slot *slots;
  int i,j,n=0,x,y;
  if(!h)return;
  cell=(const Pit198Cell*)(rt198_fall_mem+h[3]);slots=(Pit198Slot*)(rt198_fall_mem+h[6]);
  x=grave127_x[0]-p->worldx;y=grave127_y[0]-p->worldy;
  for(i=0;i<PIT198_FALL_CELLS;i++,cell++){
    const Pit198Cell *r=cell;Grave127Palette *pal;Clut *cl;Pit198Slot *s;CCB *c;
    int cx=x+r->x,cy=y+r->y;
    if(cx>=320 || cy>=240 || cx+r->w<=0 || cy+r->h<=0)continue;
    if(!rt198_fallp[r->offset/PIT198_FALL_CHUNK])continue;     /* let go: seen only on the way down */
    if(nobjc_frame>=NOBJC)break;
    pal=&grave127_palette[r->palette];
    cl=find_clut(pal->id);if(!cl || !cl->used)rt_fatal("v198 shaft palette");
    if(!pal->valid || pal->ver!=cl->ver)grave127_pal_update(pal,r->palette,cl);
    s=&slots[r->slot];
    if(s->ver!=pal->colorsver+1){
      cel_flush();       /* a cel queued this frame may read the old colours */
      for(j=0;j<32;j++)s->colors[j]=s->rep[j]?pal->colors[s->rep[j]]:0;
      s->ver=pal->colorsver+1;
    }
    c=&objc[nobjc];BG67_MARK(c,1);
    nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
    memset(c,0,sizeof(*c));
    c->ccb_Flags=CEL_FLAGS;c->ccb_SourcePtr=(CelData*)RT198_FALLP(r->offset);c->ccb_PLUTPtr=s->colors;
    c->ccb_PRE0=((u32)(r->h-1)<<6)|((r->bpp&0xff)==4?PRE0_BPP_4:PRE0_BPP_6);c->ccb_PRE1=(r->w-1)|PRE1_TLLSB_PDC0;
    grave135_place(c,cx,cy);
    if(r->bpp&0x100){c->ccb_XPos=(cx+r->w)*65536;c->ccb_HDX=-(1<<20);}
    c->ccb_PIXC=pal->fastlevel>0?grave138_pixc(pal->fastlevel):0x1f001f00u;
    c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
    if(blast)blast->ccb_NextPtr=c;else bfirst=c;blast=c;
    n++;
  }
  rt198[6]=(u32)n;if((u32)n>rt198[7])rt198[7]=(u32)n;
}
