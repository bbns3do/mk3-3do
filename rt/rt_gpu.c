/* MK3 3DO port: native CEL submission with compatibility adapters.

   RT163 links native CCB runs during collection and submits those runs in
   ascending layer order, newest first within each layer. Native CELs do
   not pass through the compatibility primitive decoder. AddPrim retains
   interleaved floor, scene and HUD commands and rare primitive adapters.

   Native fighter, scenery, blood and UI pixels are prepared off-line.
   Existing LoadImage/LoadTPage interfaces record upload regions rather
   than maintaining an emulated VRAM bitmap. The compatibility control
   captures individual submissions, orders them at DrawOTag and replays
   them; RT163 bypasses that flatten/order/replay path in production.

   Palette identities and versions still arrive through LoadMk3Palette.
   Deferred assets retain their original load/release boundaries.
   Reference fixtures retain their independent flattened ordering view. */
#include "rt_s255.h"
#include <stddef.h>
#ifdef RT216_RBSTAT
volatile unsigned long rt216r[16]={0x52423136,0};
#endif
#include "types.h"
#ifdef RT214_SPCHECK
extern void rt214_sp(int);
#endif
#include "mem.h"
#include "graphics.h"
#include "celutils.h"
#include "event.h"
#include "controlpad.h"
#include "operror.h"
#include "stdio.h"
#include "string.h"
#include "stdarg.h"
#ifdef RT66_CHECK
static void rt66_bounds_check(void);
#endif
#define LoadImage LoadImage_3do
#include "displayutils.h"
#include "blockfile.h"
#include "parse3do.h"
#include "timerutils.h"
#include "io.h"
#include "time.h"
#ifdef RT205_DIAG
#include "msgport.h"
#endif
#undef LoadImage
#ifdef RT255_ALOG   /* v255 check build: the live allocations, for a memory map (tools: work/map255.py) */
volatile u32 rt255_alog[4+3*300]={0x414c4f47};
void *alog_get(long n,u32 f,int line)
{
  void *p=AllocMem(n,f);int i;
  if(p)for(i=0;i<300;i++){volatile u32 *e=&rt255_alog[4+3*i];if(!e[0]){e[0]=(u32)p;e[1]=n;e[2]=line;rt255_alog[1]++;break;}}
  return p;
}
void alog_put(void *p,long n)
{
  int i;for(i=0;i<300;i++){volatile u32 *e=&rt255_alog[4+3*i];if(e[0]==(u32)p){e[0]=0;break;}}
  FreeMem(p,n);
}
#define ALOG_FILE 0
#include "rt_alog.h"
#endif
#include "../compat/psxlib.h"
#include "../compat/rt_asset_audit.h"
#include "../compat/rt_fallback57.h"
#include "../compat/rt_native_effect44.h"
#include "../compat/rt_native_hud45.h"
#include "../compat/rt_native_frame47.h"
#include "../compat/rt_native_combo48.h"
#include "../compat/rt_native_announce52.h"
#ifdef RT45_NATIVE_HUD
extern u_short control_floor_tpage;
#endif
#include "rt.h"
#ifndef RT63_BENCH
#define printf 1?0:printf     /* v256: notes for the bench only: nothing of them in the discs' programs */
#endif
#ifdef RT182_MEMLOG
/* v182 debug: live heap allocations, to find what holds the knock-through slot's lent tail */
volatile u32 rt182_mem[3*96+4];static u32 rt182_seq;
static void *rt182_alloc_log(s32 n,u32 t,int line)
{
  void *p=AllocMem(n,t);int i;
  rt182_seq++;
  if(p && n>2500 && !(line>4100 && line<4200))for(i=0;i<96;i++)if(!rt182_mem[4+3*i]){rt182_mem[4+3*i]=(u32)p;rt182_mem[5+3*i]=(u32)n;rt182_mem[6+3*i]=(u32)line|(rt182_seq<<16);break;}
  return p;
}
static void rt182_free_log(void *p,s32 n)
{
  int i;
  for(i=0;i<96;i++)if(rt182_mem[4+3*i]==(u32)p){rt182_mem[4+3*i]=0;break;}
  FreeMem(p,n);
}
#undef AllocMem
#undef FreeMem
#define AllocMem(n,t) rt182_alloc_log((s32)(n),(u32)(t),__LINE__)
#define FreeMem(p,n) rt182_free_log((void*)(p),(s32)(n))
#endif
extern void rt_conv8to16(u32 *dst, const u8 *src, int n, const u32 *lut);   /* rt_mem.s */

/* ------------------------------------------------------------ display */

volatile u32 rt159[24]={0x53313539,1};
volatile u32 rt109[64]={0x53313039,RT109_P1,RT109_P2};
static void rt109_memory_values(const MemInfo *d,const MemInfo *v)
{
  u32 df,vf;
  df=(u32)d->minfo_SysFree+d->minfo_TaskFree;
  vf=(u32)v->minfo_SysFree+v->minfo_TaskFree;
  rt109[9]=df;rt109[10]=vf;
  rt109[20]=(u32)d->minfo_SysLargest;rt109[21]=(u32)d->minfo_TaskLargest;
  rt109[22]=(u32)v->minfo_SysLargest;rt109[23]=(u32)v->minfo_TaskLargest;
  if(!rt109[8] || df+vf<rt109[8]){rt109[8]=df+vf;
#ifdef RT184_MINAT
    {extern volatile unsigned long rt63_bench[];extern unsigned short curback,gstate;extern int rt184_nproc(void);extern volatile unsigned long rt156[24];
     rt109[40]=rt63_bench[2];rt109[41]=curback;rt109[42]=gstate;rt109[43]=rt184_nproc();rt109[44]=rt156[6];}
#endif
  }
  if(!rt109[11] || df<rt109[11])rt109[11]=df;
  if(!rt109[12] || vf<rt109[12])rt109[12]=vf;
}
static void rt109_memory(void)
{
  MemInfo d,v;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
  rt109_memory_values(&d,&v);
}

#ifdef RT167_AUDIO_PROBE
#include "rt_audio167.inc"
#endif
#ifdef RT160_AUDIO_BUDGET
extern volatile u32 rt160[24];
static u8 *audio160_budget;
static void audio160_check(int presents)
{
  u32 bytes=360448;
  if(presents<600)return;
  if(!audio160_budget){
    audio160_budget=(u8*)AllocMem(bytes,MEMTYPE_AUDIO|MEMTYPE_TRACKSIZE|MEMTYPE_FILL);
    if(!audio160_budget){rt160[8]++;rt_fatal("audio data budget does not fit");}
    rt160[12]=1;rt160[13]=bytes;rt160[14]=GetMemType(audio160_budget);rt160[16]=(u32)audio160_budget;
    if(!(rt160[14]&MEMTYPE_AUDIO)){rt160[8]++;rt_fatal("audio budget memory type");}
    audio160_budget[0]=0xc7;audio160_budget[bytes-1]=0x3d;
  }
  if(audio160_budget[0]!=0xc7 || audio160_budget[bytes-1]!=0x3d){rt160[8]++;rt_fatal("audio data arena changed");}
  rt160[15]++;
}
#endif
#ifdef RT110_CHECK
static void row110_oracle(void);
#endif
#ifdef RT112_FIXTURE
static void rt112_fixture(void);
#endif
extern volatile u32 rt114[8];
static ScreenContext sc;
static Item vbl_ioreq = -1;
static Item cur_bitmap;
static int platform_up;
#ifdef RT68_KEY
static u32 bg68_last_ver;
volatile u32 rt68_keys[16]={0x5636384b,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#endif
#ifdef RT68_LINECLIP
volatile u32 rt68_clip[16]={0x56363843,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#endif
#ifdef RT67_CACHE
static Item bg67_item=-1;
static u8 *bg67_buffer;
static u32 bg67_prepared[3];
static int bg67_prefetch3(int);
static void bg67_allocate(void);
#endif
#if defined(RT59_NATIVE) || defined(RT59_FIXTURE)
static const u8 *loading59_source;
extern u_short load_tpage;
#endif
/* Stable asset identities replace raw copies of prebuilt native UI art. */
void rt_fatal(const char *);
#ifdef RT122_GRAVE
static void bg150_invalidate(void);
#endif
volatile u32 rt140[24]={0x53313430};
static const u32 ui140_ids[3]={0x55313431,0x55313432,0x55313433};
static int ui140_id(const void *p)
{
  int i;for(i=0;i<3;i++)if(p==&ui140_ids[i])return i+1;return 0;
}
const unsigned char *rt_native_file140(int id)
{
  if(id<1 || id>3)rt_fatal("native UI identity");
  rt140[id]++;rt140[4]=61488;
  if(id==3)loading59_source=(const u8*)&ui140_ids[2];
  return (const u8*)&ui140_ids[id-1];
}
/* screen clears by SPORT: when a frame began with a full-screen black clear,
   the buffer drawn next is cleared during the vertical blank that takes it
   off screen (queued at the flip), and the next clear only waits for it */
static Item clear_io = -1;
/* the buffer just taken off the display is still scanned out until the next
   vertical blank: nothing is drawn into it before then (flip_io) */
static Item flip_io = -1;
static int flip_pending;
static u32 st_flipwait;
static int clear_queued, frame_cleared, buffer_cleared, want_sport;
/* background by SPORT (see bg_prefix): rows above the floor only.  On by
   default: smoother on real hardware (the emulator's model says otherwise);
   build with -DRT_NO_BGCOPY to leave it out */
#ifdef RT_BGCOPY_ON
#define RT_BGCOPY 1
#endif
/* three screens: the one shown, the one queued to be shown, and the one
   being drawn; the buffer that leaves the display is cleared by SPORT in
   the next vertical blank, long before it is drawn into again */
#if !defined(RT_DOUBLE) && !defined(RT67_FRAME)
#define NSCR 3
#else
#define NSCR 2
#endif
#ifdef RT213_RANGE
/* v213 test: per plane 1..7 the lowest and highest screen x of its canvas (grave127_x - worldx) plus 1000,
   [14] plane prims whose worldy differs from the frame's first plane, [15] prims seen */
volatile u32 rt213r[16]={0xffffffff,0,0xffffffff,0,0xffffffff,0,0xffffffff,0,0xffffffff,0,0xffffffff,0,0xffffffff,0,0,0};
#endif
#ifdef RT214_QSTAT
volatile u32 rt214[16]={0x51323134,0};
#endif
#ifdef RT214_ODD
volatile unsigned long rt214o[8]={0x4f444431,0};   /* v214 test: [1] images at an odd address, [2] the last, [3] its size, [4] the rest */
#endif
#ifdef RT214_BBOX
/* v214 test: the last 32 events (process switches, frame phases, image and CEL calls), so a
   launcher with L201_DIAG can show where a program the console killed was */
volatile u32 bb214[34]={0x42423134,0};
void bb214_mark(u32 v){bb214[2+(bb214[1]++&31)]=v;}
#define BB214(v) bb214_mark((u32)(v))
#else
#define BB214(v)
#endif
/* v211 (test builds, RT211_WAITSTAT): how often each blocking wait really blocks. [k] waits that
   blocked, [8+k] fields spent blocked (vertical-blank count before and after). 1 flip in present,
   2/3 clear in poll_flip3, 4/5 clear before drawing */
#ifdef RT211_WAITSTAT
volatile u32 rt211[16]={0x57323131,0};
#define RT211_W(k,io) { u32 v211_=GrafBase->gf_VBLNumber; int b211_=!CheckIO(io); int k211_=(k);
#define RT211_E(k) if(b211_){rt211[k211_]++;rt211[8+k211_]+=GrafBase->gf_VBLNumber-v211_;} }
#else
#define RT211_W(k,io)
#define RT211_E(k)
#endif
/* v151: tiny solid fills and an independently selectable MK2-style base copy. */
volatile u32 rt151[12]={0x56313531,
#ifdef RT151_TINY_BARS
1,
#else
0,
#endif
#ifdef RT151_SPORT_BASE
1,
#else
0,
#endif
0,0,0,0,0,0,0,0,0};
static int scr_shown, scr_clear = -1, clear_pix_ok;
static u32 clear_pix, last_clear_pix;
static u32 scr_clear_pix, buffer_pix;   /* v225: the colour SPORT really put in scr_clear, and in the buffer being drawn */
#define BG_ROWS 176              /* above the floor (the floor changes almost every frame: drawn live) */
static s32 bg_pages;
static Item bg_item = -1;
static u8 *bg_buf;
static u32 bg_baked, bg_last;
static int bg_still;             /* frames the background fingerprint has not changed */
static int frame_bg, want_bgcopy, buffer_bgcopied, baking;
#ifdef RT196_BGLOCK
/* v196: the locked back layer (STAGE168_MERGE_PLANE) baked into a VRAM
   picture of the top BG196_ROWS rows and put into each buffer by SPORT as it
   leaves the display (in place of the clear); the rows below are cleared by
   SPORT as before. A buffer that got the picture skips drawing the layer
   while its key (screen y, palette versions) still matches. */
#ifndef BG196_ROWS
#define BG196_ROWS 176
#endif
static u8 *bg196_buf;
static Item bg196_item = -1, clear2_io = -1;
static s32 bg196_pages;
static u32 bg196_baked, bg196_last, bg196_bufkey[NSCR], bg196_cur;
static int bg196_still, clear2_queued, bg196_bake;
volatile u32 rt196b[16]={0x42313936};   /* [1] copies [2] plain clears [3] layer skipped [4] stale picture erased [5] bakes [6] pages [7] buffer */
#endif
static u32 st_bgskip, st_bake;


static char dbg_lines[8][48];
static int dbg_n;
#ifdef RT205_DIAG
/* v205 hardware diagnostic: every rt_debug line goes on screen at once (over the bottom of
   every buffer, then the current one is shown), so a console that stops shows how far it got */
static int rt205_disp, rt205_lines;
static void rt205_flash(void);
#endif

void rt_debug(const char *fmt, ...)
{
  va_list ap;
  char *l = dbg_lines[dbg_n++ & 7];
  va_start(ap, fmt);
  vsprintf(l, fmt, ap);
  va_end(ap);
  l[47] = 0;
  printf("%s\n", l);
#ifdef RT205_DIAG
  if(rt205_disp){rt205_flash();if(vbl_ioreq>=0)WaitVBL(vbl_ioreq,12);}   /* slow enough to read on the TV */
  rt205_lines++;
#endif
}
#ifdef RT205_DIAG
/* diag 10: a marker that only lands in the black box (no screen, no wait) */
void rt205_mark(const char *s, int a)
{
  char *l = dbg_lines[dbg_n & 7];
  sprintf(l, "%s %x", s, a); l[47] = 0;
  dbg_n++;
}
#endif

static void draw_debug(void)
{
  GrafCon gc;
  int i, n = dbg_n < 8 ? dbg_n : 8;
  for(i = 0; i < n; i++)
    {
      SetFGPen(&gc, MakeRGB15(31, 31, 0));
      MoveTo(&gc, 4, 200 - 9 * (n - 1 - i));
      DrawText8(&gc, cur_bitmap, (u8*)dbg_lines[(dbg_n - n + i) & 7]);
    }
}

#ifdef RT205_DIAG
static void rt205_flash(void)
{
  GrafCon gc;Rect r;int k,i,n=dbg_n<8?dbg_n:8;
  for(k=0;k<NSCR;k++){
    SetFGPen(&gc,MakeRGB15(0,0,8));r.rect_XLeft=0;r.rect_XRight=319;r.rect_YTop=128;r.rect_YBottom=206;
    FillRect(sc.sc_BitmapItems[k],&gc,&r);
    for(i=0;i<n;i++){
      SetFGPen(&gc,MakeRGB15(31,31,0));MoveTo(&gc,4,200-9*(n-1-i));
      DrawText8(&gc,sc.sc_BitmapItems[k],(u8*)dbg_lines[(dbg_n-n+i)&7]);
    }
  }
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen],0);
}
/* a second thread counts on screen while the program starts: if the count keeps going when the
   lines stop, the program is waiting for something; if it stops too, the console has stopped */
static volatile int rt205_hb_on, rt205_hb_n;
static int present_count;
static void rt205_box(int row,int pos,int old,u16 colour)
{
  int k,x,y;
  for(k=0;k<NSCR;k++){
    u16 *b=(u16*)sc.sc_Bitmaps[k]->bm_Buffer;
    for(y=row;y<row+8;y++)for(x=0;x<8;x++){
      if(old>=0)b[((y>>1)*320+old+x)*2+(y&1)]=0;
      b[((y>>1)*320+pos+x)*2+(y&1)]=colour;
    }
  }
}
static void rt205_hb(void)
{
  /* draws straight into the frame buffers (no items: a thread may not use the task's).
     Top row, white: this thread runs. Second row, red: frames are being shown (it steps
     once per frame the game presents), so a black screen can still tell what is going on */
  Item v=CreateVBLIOReq();int old=-1,oldf=-1;
  while(rt205_hb_on){
    int pos=(rt205_hb_n++%38)*8+8,f=(present_count%38)*8+8;
    rt205_box(0,pos,old,0x7fff);old=pos;
    rt205_box(12,f,f==oldf?-1:oldf,0x7c00);oldf=f;
    WaitVBL(v,6);
  }
  DeleteItem(v);
}
void rt205_hb_stop(void){rt205_hb_on=0;}
int rt205_alive(void){return rt205_hb_n;}
u32 rt205_free(int vram)
{
  MemInfo m;AvailMem(&m,vram?MEMTYPE_VRAM:MEMTYPE_DRAM);return (u32)(m.minfo_SysFree+m.minfo_TaskFree);
}
#endif

void rt_fatal(const char *msg)
{
  rt109[14]=1;rt109_memory();
  rt_debug("FATAL: %s", msg);
  draw_debug();
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0);
  for(;;) WaitVBL(vbl_ioreq, 1);
}

static void mem_report(const char *tag);
static int cel_ready(void);
#ifdef RT201_FIGHT
#include "msgport.h"
#include "event.h"
/* v243: a fight of the one-player game loads behind the ladder, as in the original. The ladder program (launch/ladder241.c
   leave) is still there with its finished picture, "NOW LOADING" on it: the picture is copied into the first buffer and shown,
   the ladder program is told to go, and no frame of this program is shown until the round is ready (mkmain.c play_1_round). */
int rt243_hold;
static void rt243_take(void)
{
  Item port=FindMsgPort("MK3LADR"),rp,msg;Message *m;MemInfo v;u32 was;int i;void *src;
  if(port<0)return;
  rp=CreateMsgPort(0,0,0);msg=rp>=0?CreateSmallMsg(0,0,rp):-1;
  if(msg<0 || SendSmallMsg(port,msg,0,0x50494354)<0)return;
  WaitPort(rp,msg);m=(Message*)LookupItem(msg);src=m?m->msg_DataPtr:0;
  if(src && CopyVRAMPages(clear_io,sc.sc_Bitmaps[0]->bm_Buffer,src,sc.sc_NumBitmapPages,~0)>=0){
    DisplayScreen(sc.sc_Screens[0],0);WaitVBL(vbl_ioreq,2);
    scr_shown=0;sc.sc_curScreen=1;cur_bitmap=sc.sc_BitmapItems[1];rt243_hold=1;
  }
  AvailMem(&v,MEMTYPE_VRAM);was=v.minfo_SysFree;
  if(SendSmallMsg(port,msg,0,0x474F4E45)<0)return;
  WaitPort(rp,msg);
  for(i=0;i<60;i++){AvailMem(&v,MEMTYPE_VRAM);if(v.minfo_SysFree>=was+140*1024)break;WaitVBL(vbl_ioreq,1);}   /* its memory is back */
  DeleteItem(msg);DeleteItem(rp);
  /* the pad's events go to one program at a time: this one asked while the ladder's still had them, and got none. Ask again */
  WaitVBL(vbl_ioreq,2);KillEventUtility();InitControlPad(2);
}
#endif
#ifdef RT43_QUEUE_CHECK
static void rt43_selftest(void);
#endif
#ifdef RT166_HUD
void hud166_alloc(void);
#endif
void rt_platform_init(void)
{
  if(platform_up) return;
  platform_up = 1;
#ifdef RT157_SCRATCH
  {extern void rt157_need_image_buffer(void);rt157_need_image_buffer();}   /* v184: the small decode buffer, before memory fragments */
  {extern void rt184_legacy_prealloc(void);rt184_legacy_prealloc();}   /* v184: and the kept cold polygon pool */
#endif
#ifdef RT156_POOLS
  {extern void hud184_prealloc(void);hud184_prealloc();}   /* v184: and the HUD's spare CCB pool */
  {extern void rt271_ring(void);rt271_ring();}             /* v271: and the ring of palettes */
#endif
#ifdef RT166_HUD
  hud166_alloc();
#endif
#ifdef RT244_HEAP
  {extern void heap244_alloc(void);heap244_alloc();}
#endif
  InitControlPad(2);
#if defined(RT67_FRAME) || defined(RT151_SPORT_BASE)
  CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 3); /* two active screens + existing third as cache */
#else
  CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, NSCR);
#endif
#ifdef RT205_DIAG
#ifndef RT206_QUIET   /* quiet: the black box only, nothing on screen, no alive thread */
  rt205_disp=1;
  rt205_hb_on=1;
  {Item th=CreateThread("mk3alive",(u8)CURRENTTASK->t.n_Priority,rt205_hb,4096);if(th<0){rt205_hb_on=0;rt_debug("alive thread failed %x",(int)th);}}
#endif
  /* v205 diag 9: tell the launcher where our last debug lines are, so it can show them if we die */
  {static u32 bb[4];Item port=FindMsgPort("MK3V201"),rp,msg;
   bb[0]=0x42424F58;bb[1]=(u32)&dbg_n;bb[2]=(u32)&dbg_lines[0][0];
#ifdef RT214_BBOX
   bb[3]=(u32)bb214;
#endif
   if(port>=0){rp=CreateMsgPort(0,0,0);msg=rp>=0?CreateSmallMsg(0,0,rp):-1;
     if(msg>=0&&SendSmallMsg(port,msg,(u32)bb,0x42424F58)>=0)WaitPort(rp,msg);}}
#ifdef RT201_SELPROG
  rt_debug("MK3SEL display up; free D %d V %d",(int)rt205_free(0),(int)rt205_free(1));
#else
  rt_debug("MK3FIGHT display up; free D %d V %d",(int)rt205_free(0),(int)rt205_free(1));
#ifdef RT206_CLOCKTEST
  {u32 a=SampleSystemTime();WaitVBL(vbl_ioreq,60);rt_debug("clock %x after 60 fields %x",(int)a,(int)SampleSystemTime());}
#endif
#endif
#endif
#ifdef RT67_CACHE
  bg67_allocate();
#ifdef RT68_LINECLIP
  {int i;for(i=0;i<NSCR;i++) {
    if(SetCEControl(sc.sc_BitmapItems[i],ASCALL,ASCALL)<0)rt68_clip[2]++;
    else rt68_clip[1]++;
  }}
#endif
#endif
#ifdef RT151_SPORT_BASE
  {Item request=GetVRAMIOReq();
   if(request<0 || SetVRAMPages(request,sc.sc_Bitmaps[2]->bm_Buffer,0,sc.sc_NumBitmapPages,~0)<0)
     {rt151[4]++;rt_fatal("SPORT base initialization failed");}
   DeleteItem(request);
   rt151[5]=(u32)sc.sc_Bitmaps[2]->bm_Buffer;
   rt151[7]=sc.sc_NumBitmapPages*GetPageSize(MEMTYPE_VRAM);
  }
#endif
  sc.sc_curScreen = 0;
  cur_bitmap = sc.sc_BitmapItems[0];
  vbl_ioreq = CreateVBLIOReq();
  clear_io = GetVRAMIOReq();
#ifdef RT201_FIGHT
  rt243_take();
#endif
#ifdef RT196_BGLOCK
  {
    s32 ps = GetPageSize(MEMTYPE_VRAM);
    TagArg ta[4];
    bg196_pages = (BG196_ROWS / 2) * 1280 / ps;
    bg196_buf = (u8*)AllocMem(bg196_pages * ps, MEMTYPE_VRAM | MEMTYPE_STARTPAGE | GetBankBits(sc.sc_Bitmaps[0]->bm_Buffer));
    if(bg196_buf)
      {
        ta[0].ta_Tag = CBM_TAG_WIDTH;  ta[0].ta_Arg = (void*)320;
        ta[1].ta_Tag = CBM_TAG_HEIGHT; ta[1].ta_Arg = (void*)BG196_ROWS;
        ta[2].ta_Tag = CBM_TAG_BUFFER; ta[2].ta_Arg = (void*)bg196_buf;
        ta[3].ta_Tag = CBM_TAG_DONE;   ta[3].ta_Arg = 0;
        bg196_item = CreateBitmap(ta);
        if(bg196_item < 0) { FreeMem(bg196_buf, bg196_pages * ps); bg196_buf = 0; }
      }
    clear2_io = GetVRAMIOReq();
    if(clear2_io < 0 && bg196_buf) { DeleteItem(bg196_item); FreeMem(bg196_buf, bg196_pages * ps); bg196_buf = 0; bg196_item = -1; }
    rt196b[6] = (u32)bg196_pages; rt196b[7] = (u32)bg196_buf;
  }
#endif
#ifdef RT_BGCOPY
  {
    /* the baked background: the screen above the floor (176 rows = 55 VRAM
       pages, in the frame buffers' bank so SPORT can copy it).  Off by
       default: on the emulator it costs more than it saves (bake, fingerprint) */
    s32 ps = GetPageSize(MEMTYPE_VRAM);
    TagArg ta[4];
    bg_pages = (BG_ROWS / 2) * 1280 / ps;
    bg_buf = (u8*)AllocMem(bg_pages * ps, MEMTYPE_VRAM | MEMTYPE_STARTPAGE | GetBankBits(sc.sc_Bitmaps[0]->bm_Buffer));
    if(bg_buf)
      {
        ta[0].ta_Tag = CBM_TAG_WIDTH;  ta[0].ta_Arg = (void*)320;
        ta[1].ta_Tag = CBM_TAG_HEIGHT; ta[1].ta_Arg = (void*)BG_ROWS;
        ta[2].ta_Tag = CBM_TAG_BUFFER; ta[2].ta_Arg = (void*)bg_buf;
        ta[3].ta_Tag = CBM_TAG_DONE;   ta[3].ta_Arg = 0;
        bg_item = CreateBitmap(ta);
        if(bg_item < 0) { FreeMem(bg_buf, bg_pages * ps); bg_buf = 0; bg_item = -1; }
      }
    printf("rt: background buffer %p (%d pages), bitmap %d\n", bg_buf, (int)bg_pages, (int)bg_item);
  }
#endif
  flip_io = CreateVBLIOReq();
#ifdef RT57_AUDIT
  {
    extern const u8 DANGER[],TOASTY[],damage_s[],hit_s[];
    /* Linked MKNAMES records: 16-byte image descriptor plus 8-byte UV view.
       These are diagnostic names, not additional disc files. */
    rt57_file("LINKED\\DANGER.BIN",DANGER,24);rt57_file("LINKED\\TOASTY.BIN",TOASTY,24);
    rt57_file("LINKED\\DAMAGE.BIN",damage_s,24);rt57_file("LINKED\\HITS.BIN",hit_s,24);
  }
#endif
#ifdef RT66_CHECK
  rt66_bounds_check();
#endif
#ifdef RT110_CHECK
  row110_oracle();
#endif
#ifdef RT120_RESERVE
  {void *p=AllocMem(RT120_RESERVE,MEMTYPE_ANY);if(!p)rt_fatal("arena capacity reservation failed");}
#endif
  mem_report("init");
  printf("rt: rt_platform_init at %p phase at %p\n", (void*)rt_platform_init, (void*)&rt_phase);
  if((u32)rt_platform_init < 0x60000 + 0x10000) rt_fatal("program loaded below RT_ADDR_MIN");
#ifdef RT43_QUEUE_CHECK
  rt43_selftest();
#endif
#if defined(RT57_AUDIT) && (defined(RT57_PROBE_VRAM) || defined(RT57_PROBE_STUB) || defined(RT57_PROBE_TEXT))
  rt57_probe();
#endif
}

/* v202: on a disc with every arena, a fight program's files are in its arena's folder; v228: the fighters' files
   and their sounds, the same in every arena, are on the disc once, in F (tools/make_disc228.py). Every file name
   goes through rt228_path (path: 48 bytes); rt228_where finds out at the start how the two are reached: a program
   started as FOLDER/PROGRAM was seen to begin in its own folder, so F is next to it ("^" is the parent folder) */
static char rt228_dir[16];         /* before the arena's own files: usually nothing */
static const char *rt228_f="";     /* before the shared ones: "": this disc has them with the arena's */
static int rt228_is(const char *a,const char *b)
{
  char t[48];char *d=t;while(*a)*d++=*a++;while(*b)*d++=*b++;*d=0;return GetFileSize(t)>0;
}
void rt228_where(const char *program)
{
  static const char *const pre[3]={"^/F/","F/","/cd-rom/F/"};int i,n=0;
  for(i=0;program[i] && i<31;i++)if(program[i]=='/')n=i+1;
  if(n>0 && n<15 && !rt228_is("","BKGDS/LOADING.BIN")){for(i=0;i<n;i++)rt228_dir[i]=program[i];rt228_dir[n]=0;}
  if(!rt228_is(rt228_dir,"SUBZERO/SUBZERO.BIN"))for(i=0;i<3;i++)if(rt228_is(pre[i],"SUBZERO/SUBZERO.BIN")){rt228_f=pre[i];break;}
}
void rt228_path(const char *dosname, char *path)
{
  int i,n=0,common=0;const char *q=dosname,*d;
  if(rt228_f[0]) {
    for(i=0;q[i] && q[i]!='\\' && q[i]!='/';i++);
    if(i==5 && !strncmp(q,"SOUND",5)) {q+=6;common=strncmp(q,"SND",3) && strncmp(q,"EV",2) && strncmp(q,"MUS",3);}
    else common=q[i] && strncmp(q,"BKGDS",5) && strncmp(q,"COLD",4);
  }
  for(d=common?rt228_f:rt228_dir;*d;)path[n++]=*d++;
  for(i=0;dosname[i] && n<47;i++)path[n++]=dosname[i]=='\\'?'/':dosname[i];
  path[n]=0;
}
/* texture binaries live on the disc as BKGDS/<NAME>.BIN */
const unsigned char *rt_load_disc_file(const char *dosname, long *size)
{
  char path[64]; s32 n = 0; void *p;
  rt228_path(dosname, path);
#ifdef RT205_DIAG
  rt_debug("load %s ...",path);
#endif
  p = LoadFile(path, &n, MEMTYPE_ANY);
#ifdef RT205_DIAG
  rt_debug("  %d bytes, free D %d",(int)n,(int)rt205_free(0));
#endif
  printf("rt: file %s -> %p (%d bytes)\n", path, p, (int)n);
  if(!p) mem_report("load failed");
#ifdef RT255_ALOG
  if(p){int i;for(i=0;i<300;i++){volatile u32 *e=&rt255_alog[4+3*i];if(!e[0]){e[0]=(u32)p;e[1]=n;e[2]=9000000;break;}}}
#endif
#if defined(RT59_NATIVE) || defined(RT59_FIXTURE)
  if(p && !strncmp(dosname,"BKGDS",5) && !strcmp(dosname+6,"LOADING.BIN"))loading59_source=(const u8*)p;
#endif
  *size = n;
  if(p && n>0) {rt44_file(dosname,p,(u32)n);rt57_file(dosname,p,(u32)n);}
  return (const unsigned char*)p;
}

static void dos2path(const char *dosname, char *path)
{
  rt228_path(dosname, path);
#ifdef RT216_FATALTEST
  {extern volatile unsigned long rt216ft[],rt63_bench[];static volatile unsigned long dl[2+5*24]={0x44495343};
   if(rt216ft[4] && rt63_bench[2]>rt216ft[4]+5 && dl[1]<24){int k;volatile unsigned long *e=&dl[2+5*dl[1]];e[0]=rt63_bench[2];for(k=0;k<16;k++)((volatile char*)&e[1])[k]=path[k];dl[1]++;}}
#endif
}

#ifdef RT201_SELPROG
/* v238: the select screen's fighter files (SELECT\\PSEL*.*) are one file, SELECT/PSEL.PAK (tools/make_selpak238.py), in the
   order they are read: a real drive reads it in one go, where some 70 files were each looked up and opened. The
   victory poses come with it, so that a pick reads nothing: on an FZ-1 that read outlasted the music's 0.74 s */
static BlockFile pak238;static u32 *pak238_dir;static int pak238_on;   /* 0 not tried, 1 open, 2 none */
volatile u32 rt238_pak[4]={0x50414b38};   /* [1] files read from it [2] bytes */
static const u32 *pak238_find(const char *dosname)
{
  char path[64];u32 i;Item rq;
  if(strncmp(dosname,"SELECT\\",7))return 0;
  if(!pak238_on){
    pak238_on=2;dos2path("SELECT\\PSEL.PAK",path);
    if(OpenBlockFile(path,&pak238)>=0){
      pak238_dir=(u32*)AllocMem(2048,MEMTYPE_ANY);rq=CreateBlockFileIOReq(pak238.fDevice,0);
      if(pak238_dir && rq>=0 && AsynchReadBlockFile(&pak238,rq,pak238_dir,2048,0)>=0 && WaitReadDoneBlockFile(rq)>=0 && pak238_dir[0]==0x50414b38u)pak238_on=1;
      if(rq>=0)DeleteIOReq(rq);
      if(pak238_on!=1)CloseBlockFile(&pak238);
    }
  }
  if(pak238_on!=1)return 0;
  for(i=0;i<pak238_dir[1];i++)if(!strcmp(dosname+7,(const char*)&pak238_dir[2+6*i]))return &pak238_dir[2+6*i+4];   /* offset, bytes */
  return 0;
}
#endif
long rt_read_disc_file(const char *dosname, void *dest, long max)
{
  char path[64]; s32 n = 0; void *p;
#ifdef RT201_SELPROG
  {const u32 *e=pak238_find(dosname);long k=e?(long)((e[1]+2047)&~2047u):0;Item rq;
   if(e){
     if(k>max || (rq=CreateBlockFileIOReq(pak238.fDevice,0))<0)return -1;
     if(AsynchReadBlockFile(&pak238,rq,dest,k,(long)e[0])<0 || WaitReadDoneBlockFile(rq)<0)k=0;
     DeleteIOReq(rq);rt238_pak[1]++;rt238_pak[2]+=e[1];
     return k?(long)e[1]:-1;}}
#endif
  dos2path(dosname, path);
#ifdef RT205_DIAG
  rt_debug("read %s ...",path);
#endif
  p = LoadFileHere(path, &n, dest, (s32)max);
#ifdef RT205_DIAG
  rt_debug("  %d bytes, free D %d",(int)n,(int)rt205_free(0));
#endif
  printf("rt: read %s -> %p (%d bytes)\n", path, p, (int)n);
  if(p && n>0) {rt44_file(dosname,dest,(u32)n);rt57_file(dosname,dest,(u32)n);}
  return p ? (long)n : -1;
}

long rt_disc_file_size(const char *dosname)
{
  char path[64];
#ifdef RT201_SELPROG
  {const u32 *e=pak238_find(dosname);if(e)return (long)e[1];if(pak238_on==1 && !strncmp(dosname,"SELECT\\",7))return -1;}
#endif
  dos2path(dosname, path);
  return (long)GetFileSize(path);
}

/* the game's player heap (p1/p2 character data); allocated, not static, so it
   can sit outside the program's DRAM block */
/* Cold fallback storage keeps original maximum capacities. */
volatile u32 rt156[24]={0x50313536,
#ifdef RT156_POOLS
1,96,235
#else
0,235,235
#endif
};
#ifdef RT184_ALLOCLOG
/* v184 probe: per request size, the tightest margin (largest free block - size) */
volatile u32 rt184_alog[33]={0x41313834};
volatile unsigned long rt184_dec[8]={0x44313834};   /* [1] largest decode extent, [2] its source, [3] decodes, [4] most legacy polygons in a frame */
static void rt184_note(unsigned long bytes)
{
  MemInfo d,v;u32 lg;int i;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
  lg=d.minfo_SysLargest;if(d.minfo_TaskLargest>lg)lg=d.minfo_TaskLargest;if(v.minfo_SysLargest>lg)lg=v.minfo_SysLargest;if(v.minfo_TaskLargest>lg)lg=v.minfo_TaskLargest;
  for(i=0;i<8;i++){volatile u32 *e=&rt184_alog[1+4*i];
    if(e[0]==bytes || !e[0]){if(!e[0]){e[0]=bytes;e[1]=0x7fffffff;}e[2]++;if((s32)(lg-bytes)<(s32)e[1]){e[1]=lg-bytes;e[3]=d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree;}break;}}
}
#endif
void *rt184_try_alloc(unsigned long bytes){return AllocMem((s32)bytes,MEMTYPE_ANY|MEMTYPE_FILL);}
void *rt156_alloc(unsigned long bytes)
{
  void *p;
#ifdef RT184_ALLOCLOG
  rt184_note(bytes);
#endif
  p=AllocMem((s32)bytes,MEMTYPE_ANY|MEMTYPE_FILL);
  if(!p){char m[48];MemInfo d,v;rt156[8]++;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
    /* v184: the size, free and largest block on screen, so a screenshot names the caller */
    sprintf(m,"POOL %lu F %lu+%lu L %lu",bytes,(unsigned long)(d.minfo_SysFree+d.minfo_TaskFree),(unsigned long)(v.minfo_SysFree+v.minfo_TaskFree),
      (unsigned long)(d.minfo_SysLargest>d.minfo_TaskLargest?d.minfo_SysLargest:d.minfo_TaskLargest));
    rt_fatal(m);}
  return p;
}
void rt_free(void *p, long size) { if(p) FreeMem(p, size); }
int rt255_page(void) { return (int)GetPageSize(MEMTYPE_DRAM); }
long rt255_free(void) { MemInfo d,v; AvailMem(&d,MEMTYPE_DRAM); AvailMem(&v,MEMTYPE_VRAM); return d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree; }   /* v255 */
unsigned char *rt_player_heap(unsigned long size)
{
  unsigned char *p = (unsigned char*)AllocMem((s32)size, MEMTYPE_ANY | MEMTYPE_FILL);
  printf("rt: player heap %p (%lu bytes)\n", p, size);
  if(!p) rt_fatal("no memory for player heap");
  return p;
}

#ifdef RT61_MEMORY
volatile unsigned long memory60[20] = {0x4d363050};
static void memory60_sample(void)
{
  MemInfo d,v; int i; unsigned long *dp=(unsigned long*)&d,*vp=(unsigned long*)&v;
  AvailMem(&d,MEMTYPE_DRAM); AvailMem(&v,MEMTYPE_VRAM);
  for(i=0;i<4;i++) {memory60[2+i]=dp[i]; memory60[6+i]=vp[i];}
  if(!memory60[1]) for(i=0;i<8;i++) memory60[10+i]=memory60[2+i];
  ++memory60[1];
#ifdef RT163_NATIVE_SUBMIT
  /* Publish both counters from the same fresh pair of memory queries. */
  rt109_memory_values(&d,&v);
#endif
}

#endif
static void mem_report(const char *tag)
{
#ifdef RT61_MEMORY
  memory60_sample();
#endif
#ifdef RT63_BENCH
  {MemInfo mi;
  AvailMem(&mi, MEMTYPE_DRAM);
  printf("rt: %s DRAM free %d", tag, (int)mi.minfo_SysFree + (int)mi.minfo_TaskFree);
  AvailMem(&mi, MEMTYPE_VRAM);
  printf(" VRAM free %d\n", (int)mi.minfo_SysFree + (int)mi.minfo_TaskFree);}
#endif
}

#if defined(RT205_DIAG) && !defined(RT206_QUIET)
static int show_debug = 1;   /* v205 diagnostic: the lines stay on every frame */
#else
static int show_debug = 0;   /* on-screen copy of rt_debug lines */
#endif

#ifdef RT63_BENCH
volatile unsigned long rt63_bench[8]={0x56363342,0,0,0,0,0,0,0};
#endif
static u32 frame_no;
static u32 px_p6, px_raw, px_flr, px_t16;
static u32 st_direct, st_directmiss, st_cel, st_pack6, st_pack6px, st_floor6;
static u32 pk_built, pk_draws, pk_fallback, pk_fail, pk_rows, st_drawcels, st_plut8, st_plutpk, st_fills, st_fillpx, st_sport;
static int st_sport_ok = 1;   /* SPORT clears are queued only after the flip's vblank (poll_flip) */   /* fighter cels (stats) */           /* texels drawn (stats) */
static int fc_bytes, fc_hits, fc_miss;      /* decoded-frame cache */
volatile unsigned long rt_phase;   /* 1 dispatch 2 bars/palettes/scroll 3 floor 4 display lists 5 sort 6 pacing 7 draw 8 present */
static int vbl_waits;   /* present_count: declared above (v205 diagnostic) */
#ifndef RT205_DIAG
static int present_count;
#endif
#ifdef RT206_FPSCLOCK
/* v206: frames shown per second over the last second (or more), for the round clock */
#ifdef RT206_FPSDBG
volatile u32 rt206_dbg[4]={0x46505344};
#endif
int rt206_fps(void)
{
  static u32 v0, p0; static int f;
  u32 v = GrafBase->gf_VBLNumber;
#ifdef RT206_FPSDBG
  {extern volatile u32 rt206_dbg[4];rt206_dbg[1]=v;rt206_dbg[2]=present_count;}
#endif
  if(v - v0 >= 60){ f = (int)((present_count - p0) * 60u / (v - v0)); v0 = v; p0 = present_count; }
#ifdef RT206_FPSDBG
  {extern volatile u32 rt206_dbg[4];if((u32)f>rt206_dbg[3])rt206_dbg[3]=f;}
#endif
  return f;
}
#endif
#ifdef RT147_SNAPSHOT
volatile u32 rt147_snap[8]={0x46313437};
#endif
static u32 st_miss_why[10];
static void clut_stats(void);
static u32 st_tmhit, st_tmmiss;   /* image lookups remembered / done (tm_get) */
static u32 hud36_hit,hud36_build,hud36_fail;
static void tmemo_drop_rect(int x, int y, int w, int h);
static void tmemo_drop_src(const unsigned char *src);
static void tmemo_drop_all(void);
static u32 st_floor1;   /* floors drawn as one sheared cel */
static u32 st_vimg, st_imgdec;   /* images registered / decoded (rt_vimg) */
static u32 st_lists, st_draws, st_nq, st_nn;   /* display lists built / drawn (stats) */
static u32 st_c8hit, st_c8conv, st_c8wide;   /* 8-bit image cels (c8_get) */
static int c8_bytes;
static int st_up, st_upbytes, st_same;
static u32 draw_ms;
static u32 vbl_seen;
static u32 GetVBLCount(void);
/* magic, adds, clears, draws, items, order time/worst, checks/failures,
   compactions, drops, CPU preparation time/worst phase */
volatile u32 rt43_stats[13] = { 0x56343353,0,0,0,0,0,0,0,0,0,0,0,0 };

unsigned long rt29_n,rt29_f,rt29_e,rt29_s,rt29_a,rt29_k;
static int text32_w,text32_h,text32_stride,text32_bytes;
/* ---- phase timing for the budget meter (RT_FPS builds) */
#ifdef RT_FPS
static u32 m_last, m_acc[10], m_cel, m_wait, m_idle, m_tick0, m_tickidle, m_worst, m_ticks;
static int m_cur;
static u32 m_cels, m_font, m_order, m_bake, m_merge, m_text_hit;
/* the meter's clock. Up to v205 this was fields x 263 + the current scanline from the CLIO
   vertical counter (0x03400034), which emulators allow but a real 3DO stops the program for.
   v206: fields only (SampleSystemTime() gave a constant on this OS), so the per-phase times on
   the meter's second line are coarse averages; frames and ticks per second are exact. */
static u32 m_now(void)
{
#ifdef RT206_OLDCLOCK   /* test of the emulator's hardware-access log only: crashes a real 3DO */
  return *(volatile u32*)0x03400034;
#elif defined(RT206_USEC)   /* the timer device in microseconds: exact, at the cost of an I/O call each */
  static Item tio = -1; u32 sec, usec;
  if(tio < 0) tio = GetTimerIOReq();
  GetUSecTime(tio, &sec, &usec);
  return sec * 1000000u + usec;
#else
  return GrafBase->gf_VBLNumber * 263;
#endif
}
#define M_CEL_BEGIN  u32 m_t0 = m_now();
#define M_CEL_END    m_cel += m_now() - m_t0;
#define M_WAIT_BEGIN u32 m_w0 = m_now();
#define M_WAIT_END   m_wait += m_now() - m_w0;
#else
#define M_CEL_BEGIN
#define M_CEL_END
#define M_WAIT_BEGIN
#define M_WAIT_END
#endif

#ifdef RT57_AUDIT
#include "rt_fallback57.inc"
#endif
#ifdef RT44_AUDIT
#define RT44_LIMIT 128
/* version, record count/overflow, file count, function address, last ID/op,
   five operation totals, record/file pointers, file-registry overflow */
volatile u32 rt44_audit[16] = { 0x56343441,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
static u32 rt44_records[RT44_LIMIT][20];
static struct { char name[32]; const u8 *base; u32 size; } rt44_files[16];

unsigned long rt44_clock(void) { return m_now(); }

void rt44_file(const char *name,const void *src,unsigned long size)
{
  int i,j,n=(int)strlen(name);
  if(n<4 || (strcmp(name+n-4,".BIN") && strcmp(name+n-4,".bin"))) return;
  for(i=0;i<(int)rt44_audit[4];i++)
    if(!strcmp(rt44_files[i].name,name)) break;
  if(i==16) { rt44_audit[15]++; return; }
  if(i==(int)rt44_audit[4])
    {
      strncpy(rt44_files[i].name,name,31);
      rt44_files[i].name[31]=0;
      rt44_audit[4]++;
    }
  for(j=0;j<(int)rt44_audit[4];j++)
    if(j!=i && (u32)src<(u32)rt44_files[j].base+rt44_files[j].size &&
       (u32)rt44_files[j].base<(u32)src+size) rt44_files[j].size=0;
  rt44_files[i].base=(const u8*)src; rt44_files[i].size=size;
}

void rt44_event(unsigned long op,const void *src,int stride,int u,int v,
                int w,int h,int kind,int clut,unsigned long start,unsigned long bytes)
{
  u32 elapsed=start ? m_now()-start : 0, file=0,offset=0,*row;
  int i;
  if(op<1 || op>6 || !src) return;
  rt44_audit[5]=(u32)rt_platform_init;
  rt44_audit[13]=(u32)rt44_records;
  rt44_audit[14]=(u32)rt44_files;
  rt44_audit[7]=op;
  if(op<=5) rt44_audit[7+op]++;
  for(i=0;i<(int)rt44_audit[4];i++)
    if((u32)src-(u32)rt44_files[i].base<rt44_files[i].size)
      { file=(u32)i+1; offset=(u32)src-(u32)rt44_files[i].base; break; }
  for(i=0;i<(int)rt44_audit[2];i++)
    {
      row=rt44_records[i];
      if(row[0]==op && row[1]==(u32)src && row[2]==file && row[3]==offset &&
         row[4]==(u32)stride && row[5]==(u32)u && row[6]==(u32)v &&
         row[7]==(u32)w && row[8]==(u32)h && row[9]==(u32)kind && row[10]==(u32)clut) break;
    }
  if(i==RT44_LIMIT) { rt44_audit[3]++; return; }
  row=rt44_records[i];
  if(i==(int)rt44_audit[2])
    {
      row[0]=op; row[1]=(u32)src; row[2]=file; row[3]=offset;
      row[4]=(u32)stride; row[5]=(u32)u; row[6]=(u32)v;
      row[7]=(u32)w; row[8]=(u32)h; row[9]=(u32)kind; row[10]=(u32)clut;
      row[14]=frame_no;
      if(op==1)
        {
          const u8 *p=(const u8*)src;
          u32 length=(u32)p[0] | ((u32)p[1]<<8) | ((u32)p[2]<<16);
          row[17]=((u32)p[0]<<24) | ((u32)p[1]<<16) | ((u32)p[2]<<8) | p[3];
          if(length>=8) row[18]=((u32)p[4]<<24) | ((u32)p[5]<<16) | ((u32)p[6]<<8) | p[7];
        }
      if(op==6) { const u8 *q=(const u8*)src; row[17]=0x4d4b3343; row[18]=((u32)q[4]<<24)|((u32)q[5]<<16)|((u32)q[6]<<8)|q[7]; }
      rt44_audit[2]++;
    }
  row[11]++; row[12]+=elapsed;
  if(elapsed>row[13]) row[13]=elapsed;
  row[15]=frame_no; row[16]+=bytes;
  rt44_audit[6]=(u32)i+1;
}
#endif

void rt_phase_mark(int n0)
{
  int n = n0 & 0xff;   /* (RT_PHPROF: the frame number rides above the phase) */
#ifdef RT214_BBOX
  int bb214p=(bb214_mark(0x20000000u|(u32)n0),0);
#endif
#ifdef RT_FPS
  u32 now = m_now();
  static u32 pt[10], s0[6];
#ifdef RT43_TIMING
  if(m_cur>=1 && m_cur<=5)
    {
      u32 elapsed=now-m_last;
      rt43_stats[11]+=elapsed;
      if(elapsed>rt43_stats[12]) rt43_stats[12]=elapsed;
    }
#endif
  m_acc[m_cur] += now - m_last;
  pt[m_cur] += now - m_last;
  if(n == 1 && m_cur != 1)
    {
      /* a new game tick: the last one's busy time (idle waiting excluded) */
      u32 el = now - m_tick0, busy = el > m_tickidle ? el - m_tickidle : 0;
      u32 sn[6]; int k;
      sn[0] = st_c8conv; sn[1] = st_imgdec; sn[2] = st_vimg; sn[3] = st_plut8 + st_plutpk; sn[4] = st_up; sn[5] = st_drawcels;
      if(m_tick0 && busy > m_worst) m_worst = busy;
      { static int nspk; if(m_tick0 && busy > pt[8] + 262 && nspk++ < 0)   /* a tick over ~18 ms: where it went (lines of 63.5 us) */
          printf("rt: spike %d lines: ph1 %d ph2 %d ph3 %d ph4 %d ph5 %d ph7 %d ph8 %d idle %d | c8conv %d imgdec %d placed %d pluts %d uploads %d drawcels %d\n",
                 (int)busy, (int)pt[1], (int)pt[2], (int)pt[3], (int)pt[4], (int)pt[5], (int)pt[7], (int)pt[8], (int)m_tickidle,
                 (int)(sn[0] - s0[0]), (int)(sn[1] - s0[1]), (int)(sn[2] - s0[2]), (int)(sn[3] - s0[3]), (int)(sn[4] - s0[4]), (int)(sn[5] - s0[5])); }
      for(k = 0; k < 10; k++) pt[k] = 0;
      for(k = 0; k < 6; k++) s0[k] = sn[k];
      m_tick0 = now; m_tickidle = 0; m_ticks++;
    }
  m_last = now; m_cur = n & 7 ? n : n;
  if(m_cur > 9) m_cur = 9;
#endif
  { extern void rt_rec_tick(void); static int prev; if(n == 1 && prev != 1) rt_rec_tick(); prev = n; }
#ifdef RT_PHPROF
  rt_phase = (unsigned long)(n & 0xff) | ((unsigned long)present_count << 8);   /* profiler: phase + frame number */
#else
  rt_phase = (unsigned long)n;
#endif
}

#if defined(RT_FPS) && !defined(RT45_NO_METER)
/* test builds: frames drawn and game ticks per second, top left (a small
   5x7 font drawn by the CPU into a coded 1-bit cel once a second) */
static const char fps_chars[] = "0123456789FPST MAXLDCGWI.HBRUKNEY-";
static const char *fps_glyph[] = {
 "01110100011001110101110011000101110","00100011000010000100001000010001110","01110100010000100110010001000011111",
 "11111000100010000010000011000101110","00010001100101010010111110001000010","11111100001111000001000011000101110",
 "00110010001000011110100011000101110","11111000010001000100010000100001000","01110100011000101110100011000101110",
 "01110100011000101111000010001001100","11111100001000011110100001000010000","11110100011000111110100001000010000",
 "01111100001000001110000010000111110","11111001000010000100001000010000100","00000000000000000000000000000000000",
 "10001110111010110101100011000110001","01110100011000111111100011000110001","10001100010101000100010101000110001",
 "10000100001000010000100001000011111","11100100101000110001100011001011100","01110100011000010000100001000101110",
 "01110100011000010111100011000101111","10001100011000110101101011101110001","01110001000010000100001000010001110",
 "00000000000000000000000000110001100",
 "10001100011000111111100011000110001",
 "11110100011000111110100011000111110",
 "11110100011000111110101001001010001",
 "10001100011000110001100011000101110",
 "10001100101010011000101001001010001",
 "10001110011010110011100011000110001",
 "11111100001000011110100001000011111",
 "10001100010101000100001000010000100",
 "00000000000000011111000000000000000" };
#ifdef RT74_SMALL
#define FW 96
#define FH 9
#else
#define FW 192
#define FH 72
#endif
#ifdef RT61_CODED_METER
#define FPS_WORDS (FW / 32)
static u32 fps_pix[FPS_WORDS * FH];
static u16 fps_plut[8] = {0x0421,0x7fe0,0,0,0,0,0,0};
#else
static u16 fps_pix[FW * FH];
#endif
static CCB fps_ccb;
static void fps_line(const char *t, int y0)
{
  int x = 1, gx, gy;
  for(; *t && x + 6 < FW; t++, x += 6)
    {
      const char *c = strchr(fps_chars, *t);
      if(!c) continue;
      for(gy = 0; gy < 7; gy++)
        for(gx = 0; gx < 5; gx++)
          if(fps_glyph[c - fps_chars][gy * 5 + gx] == '1')
#ifdef RT61_CODED_METER
            fps_pix[(y0+gy+1)*FPS_WORDS+((x+gx)>>5)] |= 1u << (31-((x+gx)&31));
#else
            fps_pix[(y0 + gy + 1) * FW + x + gx] = (31 << 10) | (31 << 5);
#endif
    }
}
static void fps_text2(const char *a, const char *b)
{
#ifdef RT61_CODED_METER
  memset(fps_pix,0,sizeof(fps_pix));
#else
  int i;
  for(i = 0; i < FW * FH; i++) fps_pix[i] = (1 << 10) | (1 << 5) | 1;    /* near-black box */
#endif
  fps_line(a, 0); fps_line(b, 9);
}
static void fps_text(const char *t) { fps_text2(t, ""); }
#ifndef RT74_SMALL
static void fps_draw(void)
{
#ifdef RT61_METER_FIXTURE
  fps_text2("0123456789FPST MAXLDCGWI.HBRUKNEY-","999 FPS 60 T MAX 999.9");
  fps_line("L1.2 D3.4 C5.6 G7.8 W9.0 I1.2",18);
  fps_line("B1941 H0 R0 U0",27); fps_line("F0 D0.6 M0 K0",36);
  fps_line("N1 F0 E0",45); fps_line("H0 B0 F0",54);
  fps_line("R0 B0 0123456789 .- MAX",63);
#else
  extern volatile unsigned short tick;
  static u32 t_last, n_frames; static unsigned short tick_last;
  u32 now = GetVBLCount();
  n_frames++;
  if(!t_last) { t_last = now; tick_last = tick; fps_text("FPS"); }
  if(now - t_last >= 1000)
    {
      static u32 sys_last;
      char b[40], c[48], d[48];
      static u32 h0, r0, u0;
      int ticks = (unsigned short)(tick - tick_last), k;
      u32 sys = m_now(), dsys = sys - sys_last, nt = m_ticks ? m_ticks : 1;
      /* system clock units -> tenths of ms per tick */
      u32 upm = dsys / (now - t_last);          /* system clock units per millisecond */
#define TMS(v) (int)(upm ? (v) * 10 / nt / upm : 0)
      u32 L = m_acc[1] + m_acc[2] + m_acc[3], D = m_acc[4] + m_acc[5], G = m_cel, W = m_wait;
      u32 C = m_acc[7] + m_acc[8]; C = C > G + W ? C - G - W : 0;
      sprintf(b, "%d FPS %d T MAX %d.%d", (int)((n_frames * 1000 + (now - t_last) / 2) / (now - t_last)),
              (int)((ticks * 1000 + (now - t_last) / 2) / (now - t_last)),
              (int)(upm ? m_worst / upm : 0), (int)(upm ? m_worst * 10 / upm : 0) % 10);
      sprintf(c, "L%d.%d D%d.%d C%d.%d G%d.%d W%d.%d I%d.%d",
              TMS(L) / 10, TMS(L) % 10, TMS(D) / 10, TMS(D) % 10, TMS(C) / 10, TMS(C) % 10,
              TMS(G) / 10, TMS(G) % 10, TMS(W) / 10, TMS(W) % 10, TMS(m_idle) / 10, TMS(m_idle) % 10);
      fps_text2(b, c);
      sprintf(d, "B%d H%d R%d U%d", (int)m_cels, (int)(st_c8hit-h0), (int)(st_c8conv-r0), (int)(st_imgdec-u0));
      fps_line(d, 18);
      sprintf(d, "F%d D%d.%d M%d K%d", (int)m_font, TMS(m_order)/10, TMS(m_order)%10, (int)m_merge, (int)m_text_hit);
      fps_line(d, 27);
      sprintf(d,"N%d F%d E%d",(int)rt29_n,(int)rt29_f,(int)rt29_e); fps_line(d,36);
#ifdef RT44_AUDIT
      sprintf(d,"D%lu C%lu R%lu P%lu",rt44_audit[8],rt44_audit[9],rt44_audit[10],rt44_audit[11]); fps_line(d,45);
      if(rt44_audit[6])
        {
          const u32 *record=rt44_records[rt44_audit[6]-1];
          const char *name=0,*tail;
          sprintf(d,"S%lu O%lu %lux%lu X%lu",rt44_audit[6],record[0],record[7],record[8],rt44_audit[3]); fps_line(d,54);
          if(record[2]) name=rt44_files[record[2]-1].name;
          if(name)
            {
              tail=strrchr(name,'\\'); if(tail) name=tail+1;
              sprintf(d,"%.20s+%lx",name,record[3]);
            }
          else sprintf(d,"IMAGE %08lx",record[1]);
          fps_line(d,63);
        }
#else
      sprintf(d,"A%d K%d S%d",(int)rt29_a,(int)rt29_k,(int)rt29_s); fps_line(d,45);
      sprintf(d,"H%d B%d F%d",(int)hud36_hit,(int)hud36_build,(int)hud36_fail); fps_line(d,54);
      sprintf(d,"R%d B%d",text32_stride,text32_bytes); fps_line(d,63);
#endif
      m_font = m_order = m_bake = m_merge = m_text_hit = 0;
      h0=st_c8hit; r0=st_c8conv; u0=st_imgdec; m_cels=0;
      for(k = 0; k < 10; k++) m_acc[k] = 0;
      m_cel = m_wait = m_idle = m_worst = m_ticks = 0;
      sys_last = sys;
      t_last = now; tick_last = tick; n_frames = 0;
    }
#endif /* fixed fixture / live meter */
#ifdef RT61_CODED_METER
  if(!fps_ccb.ccb_SourcePtr) {
#endif
  memset(&fps_ccb, 0, sizeof(fps_ccb));
  fps_ccb.ccb_Flags = CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP |
                      CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_LAST;
  fps_ccb.ccb_SourcePtr = (CelData*)fps_pix;
#ifdef RT61_CODED_METER
  fps_ccb.ccb_Flags |= CCB_LDPLUT;
  fps_ccb.ccb_PLUTPtr = fps_plut;
  fps_ccb.ccb_PRE0 = ((u32)(FH-1)<<6) | PRE0_BPP_1;
  fps_ccb.ccb_PRE1 = ((FPS_WORDS-2)<<PRE1_WOFFSET8_SHIFT) | (FW-1) | PRE1_TLLSB_PDC0;
#else
  fps_ccb.ccb_PRE0 = ((u32)(FH - 1) << 6) | PRE0_LINEAR | PRE0_BPP_16;
  fps_ccb.ccb_PRE1 = ((u32)(FW * 2 / 4 - 2) << 16) | (FW - 1) | PRE1_TLLSB_PDC0;
#endif
  fps_ccb.ccb_XPos = 4 << 16; fps_ccb.ccb_YPos = 4 << 16;
  fps_ccb.ccb_HDX = 1 << 20; fps_ccb.ccb_VDY = 1 << 16;
  fps_ccb.ccb_PIXC = 0x1F001F00;
#ifdef RT61_CODED_METER
  }
#endif
  DrawCels(cur_bitmap, &fps_ccb);
}
#else
static void fps_draw(void)
{
  static u32 last,frames;u32 now=GrafBase->gf_VBLNumber;
  frames++;
  if(!last){last=now;fps_text("FPS");}
  if(now-last>=60) {
    char text[24];sprintf(text,"%lu FPS",(frames*60+(now-last)/2)/(now-last));
    fps_text(text);frames=0;last=now;
  }
  if(!fps_ccb.ccb_SourcePtr) {
    memset(&fps_ccb,0,sizeof(fps_ccb));
    fps_ccb.ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_LAST;
    fps_ccb.ccb_SourcePtr=(CelData*)fps_pix;fps_ccb.ccb_PLUTPtr=fps_plut;
    fps_ccb.ccb_PRE0=((FH-1)<<6)|PRE0_BPP_1;
    fps_ccb.ccb_PRE1=((FPS_WORDS-2)<<24)|(FW-1)|PRE1_TLLSB_PDC0;
    fps_ccb.ccb_XPos=fps_ccb.ccb_YPos=4<<16;
    fps_ccb.ccb_HDX=1<<20;fps_ccb.ccb_VDY=1<<16;fps_ccb.ccb_PIXC=0x1f001f00u;
  }
  DrawCels(cur_bitmap,&fps_ccb);
}
#endif

#endif

#ifdef RT166_VDL
static int vdl166_level,vdl166_drawn=128;   /* drawn: the level the frame being drawn was built with */
static void vdl166_present(Item,int);
#endif
static void poll_flip3(void);
#include "rt_set248.inc"   /* v248: the settings and the pause menu (in place of v209's switches and v217's button setup) */
void rt_present(void)
{
  unsigned long ph = rt_phase;
  rt_phase_mark(8);
#ifdef RT147_SNAPSHOT
  {extern volatile u32 rt63_bench[8];rt147_snap[1]++;rt147_snap[2]=rt63_bench[2];rt147_snap[3]=(u32)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;rt147_snap[4]=frame_no;
#ifdef RT166_VDL
  rt147_snap[5]=(u32)vdl166_drawn;
#endif
  rt147_snap[1]++;}
#endif
  ++present_count;
#ifdef RT205_DIAG
  if(present_count<=3)rt_debug("frame %d shown",present_count);
#endif
#ifdef RT63_BENCH
  rt63_bench[1]=present_count;
#endif
#ifdef RT61_MEMORY
#ifdef RT160_AUDIO_BUDGET
  audio160_check(present_count);
#endif
#ifdef RT167_AUDIO_PROBE
  audio167_tick(present_count);
#endif
#ifdef RT167_SOUND
  {extern void rt167_sound_tick(void);rt167_sound_tick();}
#endif
#if defined(RT164_MEMORY_SAMPLE) && RT164_MEMORY_SAMPLE > 1
  /* v164: two AvailMem queries per presentation cost about 0.3 ms; sample every Nth */
  if(present_count % RT164_MEMORY_SAMPLE == 1)
#endif
  memory60_sample();
#ifndef RT163_NATIVE_SUBMIT
  rt109_memory();
#endif
#endif
#ifdef RT_STATS
  if((present_count % 60) == 0)
    {
      static u32 last_field; u32 now = GetVBLCount();
      { extern volatile unsigned short tick; printf("rt: present %d draws %d tick %d ms/60 presents %d (drawing %d ms)\n", present_count, (int)frame_no, (int)tick, (int)(now - last_field), (int)draw_ms); draw_ms = 0;
        printf("rt:   uploads %d (%d KB), unchanged %d; texels/frame: 6-bit %d (floor %d) 16-bit %d; frame cache hits %d misses %d (%d KB)\n", st_up, st_upbytes >> 10, st_same,
               (int)((px_p6 + px_t16) / 60), (int)(px_flr / 60), (int)(px_raw / 60), fc_hits, fc_miss, fc_bytes >> 10); fc_hits = fc_miss = 0; st_up = st_upbytes = st_same = 0; px_p6 = px_flr = px_raw = px_t16 = 0; }
      last_field = now;
      printf("rt:   converted fighter cels drawn %d; pack6 %d calls %d texels; floor6 %d\n", (int)st_cel, (int)st_pack6, (int)st_pack6px, (int)st_floor6); st_cel = st_pack6 = st_pack6px = st_floor6 = 0;
      printf("rt:   fighter cels built %d drawn %d region misses %d failed %d rows %d\n", (int)pk_built, (int)pk_draws, (int)pk_fallback, (int)pk_fail, (int)pk_rows); pk_built = pk_draws = pk_fallback = pk_fail = pk_rows = 0;
      printf("rt:   per 60 presents: DrawCels %d, stage palette rebuilds %d, fighter palette rebuilds %d, direct objects %d (missed %d), fills %d (%d px/frame), SPORT clears %d, waits for flip %d (normal clear then), background copied %d baked %d\n", (int)st_drawcels, (int)st_plut8, (int)st_plutpk, (int)st_direct, (int)st_directmiss, (int)st_fills, (int)(st_fillpx / 60), (int)st_sport, (int)st_flipwait, (int)st_bgskip, (int)st_bake); st_direct = st_directmiss = 0; st_drawcels = st_plut8 = st_plutpk = st_fills = st_fillpx = st_sport = st_flipwait = st_bgskip = st_bake = 0;
      { extern u32 rt_dcomp_peak; static u32 allpeak; if(rt_dcomp_peak > allpeak) allpeak = rt_dcomp_peak; printf("rt:   decompression buffer peak %d bytes (all-time %d)\n", (int)rt_dcomp_peak, (int)allpeak); rt_dcomp_peak = 0; }
      printf("rt:   images placed %d decoded %d\n", (int)st_vimg, (int)st_imgdec); st_vimg = st_imgdec = 0;
      printf("rt:   floor as one cel %d\n", (int)st_floor1); st_floor1 = 0;
      printf("rt:   image lookups remembered %d looked up %d\n", (int)st_tmhit, (int)st_tmmiss); st_tmhit = st_tmmiss = 0;
      clut_stats();
      { extern int rt_stack_used(void); extern int rt_proc_max; printf("rt:   deepest process stack %d words, most processes %d\n", rt_stack_used(), rt_proc_max); }
      printf("rt:   display lists built %d drawn %d; queued per draw: primitives %d cels %d\n", (int)st_lists, (int)st_draws, (int)(st_draws ? st_nq / st_draws : 0), (int)(st_draws ? st_nn / st_draws : 0)); st_lists = st_draws = st_nq = st_nn = 0;
      printf("rt:   8-bit image cels: hits %d converted %d too many colours %d (%d KB)\n", (int)st_c8hit, (int)st_c8conv, (int)st_c8wide, c8_bytes >> 10); st_c8hit = st_c8conv = st_c8wide = 0;
      printf("rt:   object misses: cel %d tile %d fc %d vram kind0-3 %d %d %d %d none %d scaled %d mode %d\n", (int)st_miss_why[0], (int)st_miss_why[1], (int)st_miss_why[2], (int)st_miss_why[3], (int)st_miss_why[4], (int)st_miss_why[5], (int)st_miss_why[6], (int)st_miss_why[7], (int)st_miss_why[8], (int)st_miss_why[9]); memset(st_miss_why, 0, sizeof(st_miss_why));
      mem_report("fight");
    }
#endif
  if(show_debug) draw_debug();
#ifdef RT201_FIGHT
  { extern short f_pause; if(f_pause>=3) rt248_overlay(); }   /* v248: the pause menu */
#endif
#if defined(RT_FPS) && !defined(RT45_NO_METER) && !defined(RT74_OFF)
  fps_draw();
#endif
#if defined(RT57_AUDIT) && defined(RT57_PANEL)
  rt57_panel();
#endif
#ifdef RT201_FIGHT
  if(rt243_hold){   /* v243: the ladder's picture stays: this frame is not shown */
    frame_bg=frame_cleared=buffer_cleared=0;clear_pix_ok=0;rt_phase_mark((int)ph);return;}
#endif
#if NSCR == 3
  if(flip_pending) { RT211_W(1,flip_io) M_WAIT_BEGIN st_flipwait++; WaitIO(flip_io); M_WAIT_END RT211_E(1) flip_pending = 0; poll_flip3(); }   /* one flip in flight at most */
#ifdef RT166_VDL
  vdl166_present(sc.sc_Screens[sc.sc_curScreen],sc.sc_curScreen);
#endif
#ifdef RT211_WAITSTAT
  { u32 v211=GrafBase->gf_VBLNumber; DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0); rt211[13]++; if(GrafBase->gf_VBLNumber!=v211){rt211[12]++;rt211[15]+=GrafBase->gf_VBLNumber-v211;} }
#else
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0);
#endif
  sc.sc_curScreen = sc.sc_curScreen == NSCR - 1 ? 0 : sc.sc_curScreen + 1;
  cur_bitmap = sc.sc_BitmapItems[sc.sc_curScreen];
  if(flip_io >= 0 && WaitVBLDefer(flip_io, 1) >= 0) flip_pending = 1;
  clear_pix_ok = frame_cleared;                 /* the next frames will likely clear the same way */
  clear_pix = last_clear_pix;
  buffer_cleared = scr_clear == sc.sc_curScreen;
  buffer_pix = scr_clear_pix;
#ifdef RT196_BGLOCK
  bg196_cur = buffer_cleared ? bg196_bufkey[sc.sc_curScreen] : 0;
#endif
#ifdef RT67_CACHE
  /* A copied background is not a solid clear. A changed key must erase it. */
  if(bg67_prepared[sc.sc_curScreen])buffer_cleared=0;
#endif
  frame_bg = 0;
  frame_cleared = 0;
#else
#ifdef RT151_SPORT_BASE
  /* CopyVRAMPages/DoIO waits for SPORT's safe VBL transfer. Do not add an
     extra WaitVBL: the third bitmap is the immutable black base, never shown. */
#ifdef RT166_VDL
  vdl166_present(sc.sc_Screens[sc.sc_curScreen],sc.sc_curScreen);
#endif
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen],0);
  sc.sc_curScreen^=1;
  cur_bitmap=sc.sc_BitmapItems[sc.sc_curScreen];
  rt151[6]=(u32)sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer;
  if(CopyVRAMPages(clear_io,sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer,
        sc.sc_Bitmaps[2]->bm_Buffer,sc.sc_NumBitmapPages,~0)<0)
    {rt151[4]++;rt_fatal("SPORT base copy failed");}
  rt151[3]++;buffer_cleared=1;frame_bg=frame_cleared=0;
#else
#ifdef RT166_VDL
  vdl166_present(sc.sc_Screens[sc.sc_curScreen],sc.sc_curScreen);
#endif
  DisplayScreen(sc.sc_Screens[sc.sc_curScreen], 0);
  sc.sc_curScreen ^= 1;
  cur_bitmap = sc.sc_BitmapItems[sc.sc_curScreen];
  if(flip_io >= 0 && WaitVBLDefer(flip_io, 1) >= 0) flip_pending = 1;

#ifdef RT67_FRAME
  want_bgcopy=want_sport=0; /* synchronous copy/clear only after safe-buffer wait */
#else
  want_bgcopy = frame_bg && bg_buf;              /* copy the baked background into the next buffer */
  want_sport = frame_cleared && st_sport_ok && !want_bgcopy;   /* else clear it by SPORT once it is off screen */
#endif
  frame_bg = 0;
  buffer_cleared = 0;
  frame_cleared = 0;
#endif
#endif
  rt_phase_mark((int)ph);
#ifdef RT112_FIXTURE
  rt112_fixture();
#endif
}

/* vertical blank count from the timer device: WaitVBL returns the field
   number in io_Info.ioi_Offset */
#if NSCR == 3
/* the flip is in: the screen shown before it has left the display; clear it
   by SPORT in the next vertical blank (it is drawn into after the next present) */
static void poll_flip3(void)
{
  int prev = scr_shown;
  scr_shown = sc.sc_curScreen == 0 ? NSCR - 1 : sc.sc_curScreen - 1;   /* the last presented */
  if(clear_queued) { RT211_W(2,clear_io) WaitIO(clear_io); RT211_E(2) clear_queued = 0; }
#ifdef RT196_BGLOCK
  if(clear2_queued) { RT211_W(3,clear2_io) WaitIO(clear2_io); RT211_E(3) clear2_queued = 0; }
  if(prev >= 0 && prev < NSCR) bg196_bufkey[prev] = 0;
#endif
  scr_clear = -1;scr_clear_pix = clear_pix;
  if(prev != scr_shown && prev != sc.sc_curScreen && clear_pix_ok) {
#ifdef RT67_CACHE
    if(bg67_prefetch3(prev)){clear_queued=1;scr_clear=prev;return;}
#endif
#ifdef RT196_BGLOCK
    /* the last frame's layer key is the baked one: copy the picture, clear the rest */
    if(bg196_buf && bg196_baked && bg196_last == bg196_baked) {
      s32 ps = GetPageSize(MEMTYPE_VRAM);
      if(CopyVRAMPagesDefer(clear_io, sc.sc_Bitmaps[prev]->bm_Buffer, bg196_buf, bg196_pages, ~0) >= 0) {
        clear_queued = 1; scr_clear = prev; bg196_bufkey[prev] = bg196_baked; rt196b[1]++;
        if(SetVRAMPagesDefer(clear2_io, (u8*)sc.sc_Bitmaps[prev]->bm_Buffer + bg196_pages * ps, clear_pix,
                             sc.sc_NumBitmapPages - bg196_pages, ~0) >= 0) clear2_queued = 1;
        else { bg196_bufkey[prev] = 0; scr_clear = -1; }   /* the rows below stay dirty: no SPORT clear for this buffer */
        return;
      }
    }
    rt196b[2]++;
#endif
    if(SetVRAMPagesDefer(clear_io, sc.sc_Bitmaps[prev]->bm_Buffer, clear_pix, sc.sc_NumBitmapPages, ~0)>=0)
      {clear_queued=1;scr_clear=prev;}
  }
}
#endif
static void poll_flip(void)
{
#if NSCR == 3
  if(!flip_pending || !CheckIO(flip_io)) return;
  WaitIO(flip_io); flip_pending = 0;
  poll_flip3();
  return;
#endif
  if(!flip_pending || !CheckIO(flip_io)) return;
  WaitIO(flip_io); flip_pending = 0;
  if(want_bgcopy &&
     CopyVRAMPagesDefer(clear_io, sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer, bg_buf, bg_pages, ~0) >= 0)
    clear_queued = buffer_bgcopied = 1;
  else if(want_sport &&
     SetVRAMPagesDefer(clear_io, sc.sc_Bitmaps[sc.sc_curScreen]->bm_Buffer, 0, sc.sc_NumBitmapPages, ~0) >= 0)
    clear_queued = buffer_cleared = 1;
  want_sport = want_bgcopy = 0;
}

/* the game's clock (Win95_timeGetTime): 16 units per vertical blank, so the
   game's 1000/60 = 16 per tick puts exactly one tick on each 60 Hz field
   (the Win95 build ticked at 62.5 Hz on a millisecond clock) */
#ifndef RT_WIN95CLOCK
#define RT_VBLCLOCK 1   /* default: one game tick per 60 Hz field (build with -DRT_WIN95CLOCK for the Win95 62.5 Hz pacing) */
#endif
#ifdef RT_VBLCLOCK
/* the game's clock (Win95_timeGetTime): 16 units per vertical blank, so the
   game's 1000/60 = 16 per tick puts exactly one tick on each 60 Hz field */
long rt_msec(void)
{
#ifdef RT_FPS
  static u32 prev;
  u32 now = m_now();
  if(m_cur == 6 && prev && now - prev < 20000) { m_idle += now - prev; m_tickidle += now - prev; }
  prev = now;
#endif
  poll_flip(); return (long)GrafBase->gf_VBLNumber * 16;
}
#else
long rt_msec(void)   /* the game polls the clock while it waits */
{
#ifdef RT_FPS
  static u32 prev;
  u32 now = m_now();
  if(m_cur == 6 && prev && now - prev < 20000) { m_idle += now - prev; m_tickidle += now - prev; }
  prev = now;
#endif
  poll_flip(); return (long)GetVBLCount();
}
#endif
#ifdef RT167_SOUND
#ifdef RT211_SNDCLOCK
/* v211: the sound code's millisecond clock from the vertical-blank count (60 Hz): GetMSecTime is a
   timer-device DoIO, about 100 us each, and the sound log, fades and announcer timeouts called it
   about twice a frame */
u32 rt167_vbl(void){return (u32)GrafBase->gf_VBLNumber*50u/3u;}
#else
u32 rt167_vbl(void){return GetVBLCount();}
#endif
#endif
static u32 GetVBLCount(void)
{
  static Item tio = -1;
  if(tio < 0) tio = GetTimerIOReq();
  return (u32)GetMSecTime(tio);
}

/* --------------------------------------------------------------- pad */
/* 3DO pad -> PSX pad bit layout used by the Win95 port (mksony.c remap
   table indices): 0 R1, 1 L1, 2 R2, 3 L2, 4 triangle, 5 circle, 6 x,
   7 square, 8 select, 11 start, 12 up, 13 right, 14 down, 15 left.
   With the game's default remap: R1/L1 = run, R2/L2 = block,
   triangle = HK, circle = LK, x = LP, square = HP. */
/* v217: the button layout. Bits 0-17, three bits for each 3DO button A, B, C, L, R, X: 0 high punch,
   1 low punch, 2 high kick, 3 low kick, 4 block, 5 run. Bit 30: one-button finishers (test discs).
   Bit 31: set. It goes to the launcher as a program exits and comes back as an argument "K<n>"
   (launch/launch201.c), so a layout set in a fight stays for the select screen and the next fight. */
#ifdef RT249_ONEBUTTON   /* test discs, the select program too (it passes the word on) */
#define RT217_DEFAULT (0u | 1u<<3 | 2u<<6 | 4u<<9 | 3u<<12 | 5u<<15 | 6u<<18 | 1u<<30 | 1u<<31)
#else
#define RT217_DEFAULT (0u | 1u<<3 | 2u<<6 | 4u<<9 | 3u<<12 | 5u<<15 | 6u<<18 | 1u<<31)
#endif
u32 rt217_cfg = RT217_DEFAULT, rt217_raw;
/* v219: seven buttons A, B, C, L, R, X, P, three bits each: 0 high punch, 1 low punch, 2 high kick,
   3 low kick, 4 block, 5 run, 6 pause (start). An SNES pad on an adapter sends one of its buttons as P */
static const u32 rt219_phys[7] = { ControlA, ControlB, ControlC, ControlLeftShift, ControlRightShift, ControlX, ControlStart };
int rt217_held_start(void)   /* v219: the button that pauses */
{
  int k;
  for(k = 0; k < 7; k++) if(((rt217_cfg >> (3 * k)) & 7) == 6) return (rt217_raw & rt219_phys[k]) != 0;
  return 0;
}
unsigned long rt217_live_pad(void);
unsigned long rt_read_pad(void)
{
#ifdef RT_REC
  { extern unsigned long rt_rec_pad(void); return rt_rec_pad(); }
#endif
  return rt217_live_pad();
}
int rt250_two;         /* v250: a match for two (the launcher's argument A3): player 2's controller counts too */
int rt251_swap;        /* v251: one player, with the second controller (A2) */
#ifdef RT201_SELPROG   /* (each player has his own side there) */
#define RT251_CTL(pl) (pl)
#else
#define RT251_CTL(pl) ((pl) ^ rt251_swap)
#endif
static unsigned long rt250_pad(int pl)   /* a player's controller, with the button layout */
{
  u32 b = 0;
  unsigned long p = 0;
#ifdef RT211_WAITSTAT
  { u32 v211=GrafBase->gf_VBLNumber; DoControlPad(RT251_CTL(pl)+1, &b, ~0); rt211[6]++; if(GrafBase->gf_VBLNumber!=v211){rt211[7]++;rt211[14]+=GrafBase->gf_VBLNumber-v211;} }
#else
  if(DoControlPad(RT251_CTL(pl)+1, &b, ~0) < 0) b = 0;
#endif
  if(b & ControlUp)         p |= 1<<12;
  if(b & ControlRight)      p |= 1<<13;
  if(b & ControlDown)       p |= 1<<14;
  if(b & ControlLeft)       p |= 1<<15;
  /* v217: the six action buttons follow the layout set in the pause menu (rt217_cfg; default
     A high punch, B low punch, C high kick, R low kick, L block, X run) */
  {
    static const u8 psx[7] = { 7, 6, 4, 5, 2, 0, 11 };   /* high punch: square, low punch: x, high kick: triangle,
                                                      low kick: circle, block: R2, run: R1, pause: start */
    int k; u32 act, held = 0;
    if(!pl) rt217_raw = b;
    rt248_dirs[pl] = (u32)(p >> 12 & 1) | (u32)(p >> 13 & 2) | (u32)(p >> 13 & 4) | (u32)(p >> 10 & 8);
    for(k = 0; k < 7; k++) if(b & rt219_phys[k]) held |= 1u << k;
    rt248_buttons[pl] = held;
    act = rt248_act(held, pl);   /* v248: block and run may be on two buttons (rt/rt_set248.inc) */
    for(k = 0; k < 7; k++) if(act >> k & 1) p |= 1ul << psx[k];
  }
  return p;
}
unsigned long rt217_live_pad(void)      /* player 1 in the low half, player 2 in the high */
{
  unsigned long p = rt250_pad(0);
#ifndef RT201_SELPROG                   /* (on the select screen player 2 may join) */
  if(rt250_two)
#endif
  p |= rt250_pad(1) << 16;
#ifndef RT201_SELPROG
  else {   /* v273: one player: the other controller's pause button, every second time: he comes in (mkmain.c start_entry) */
    static int other; u32 b = 0; int c = !rt251_swap, k;
    if(other ^= 1)
    if(DoControlPad(c + 1, &b, ~0) >= 0)
      for(k = 0; k < 7; k++) if((b & rt219_phys[k]) && S248_AT(rt248_set.btn[c], k) == 6) p |= 1ul << 27;
  }
#endif
  return p;
}

void PadInit(int mode) { (void)mode; }

/* mk_vblank_int() stands in for the PSX vblank IRQ and reads the pad first;
   this is where the 3DO port waits for the real vertical blank. */
u_long PadRead(int id)
{
  (void)id;
  /* no vblank wait here: the game loop paces itself on the clock
     (Win95_timeGetTime, mkinit.c) */
  return rt_read_pad();
}

int VSync(int mode) { (void)mode; if(platform_up) { WaitVBL(vbl_ioreq, 1); vbl_waits++; } return 0; }

/* ------------------------------------------------------------ palettes */

#define NCLUT 128      /* the game allocates 64 dynamic palettes + a few fixed CLUTs */
typedef struct { u16 *c; u16 n, cap; u8 used; u8 stp_any; u16 text42_slot; u32 ver; const u16 *fsrc; int flevel; } Clut;   /* text42_slot occupies the previous alignment padding */
static Clut cluts[NCLUT];
static u32 clut_ver;
#ifdef RT89_NORMAL
volatile u32 rt89_fades[8]={0x53383946};
#endif
#ifdef RT87_PROBE
volatile u32 rt87_palette[16]={0x53383750};
#endif

#include "profile47.inc"

static int clut_slot(u_short id) { return (id ^ (id >> 10)) & (NCLUT - 1); }
static u_short clut_ids[NCLUT];

static void clut_stats(void)
{
  int k, u = 0, sn = 0;
  for(k = 0; k < NCLUT; k++) if(cluts[k].used) { u++; sn += cluts[k].n; }
  printf("rt:   palettes in use %d, entries %d\n", u, sn);
}
#if defined(RT216_ASM) && !defined(RT47_PROFILE)
/* v216: rt/rt_asm216.s */
void *const rt216_ptab[2]={cluts,clut_ids};
typedef char rt216_pchk[(sizeof(Clut)==24 && offsetof(Clut,n)==4 && offsetof(Clut,used)==8 && offsetof(Clut,fsrc)==16 && NCLUT==128 && sizeof(clut_ids[0])==2)?1:-1];
extern Clut *rt216_find_clut(u_short id);
#define find_clut rt216_find_clut
#define RT216_NO_C_FIND
#endif
#ifndef RT216_NO_C_FIND
#ifdef RT47_PROFILE
static Clut *r47_base_find_clut(u_short id)
#else
static Clut *find_clut(u_short id)
#endif
{
  static u_short last_id = 0xffff; static Clut *last;   /* slots never move: the last hit is remembered */
  int s = clut_slot(id), k;
  if(id == last_id && last && last->used) return last;
  for(k = 0; k < NCLUT; k++, s = (s + 1) & (NCLUT - 1))
    if(cluts[s].used && clut_ids[s] == id) { last_id = id; return last = &cluts[s]; }
    else if(!cluts[s].used) return 0;
  return 0;
}
#endif
#ifdef RT47_PROFILE
static Clut *find_clut(u_short id)
{
  Clut * result; r47_enter(19); result=r47_base_find_clut(id); r47_leave(); return result;
}
#endif


/* PSX 15-bit BGR (+STP) -> 3DO 15-bit RGB; bit15 carries STP */
static u16 psx2rgb(u16 c)
{
  u16 r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
  return (u16)((r << 10) | (g << 5) | b | (c & 0x8000));
}

/* the game's fade step (mkfade.c fadepal): each 5-bit component times the
   level, clamped, over 128; every entry but the first gets the STP bit */
static u16 fade1(u16 s, int lvl, int k)
{
  long r = (long)(s & 0x001f) * lvl, g = (long)(s & 0x03e0) * lvl, b = (long)(s & 0x7c00) * lvl;
  if(r > (0x001fL << 7)) r = 0x001fL << 7; else r &= 0x001fL << 7;
  if(g > (0x03e0L << 7)) g = 0x03e0L << 7; else g &= 0x03e0L << 7;
  if(b > (0x7c00L << 7)) b = 0x7c00L << 7; else b &= 0x7c00L << 7;
  return (u16)(((r | g | b) >> 7) | (k ? 0x8000 : 0));
}
#define CLUT_C(cl, i) ((i) >= (cl)->n ? 0 : (cl)->fsrc ? fade1((cl)->fsrc[i], (cl)->flevel, (i)) : (cl)->c[i])
#ifdef RT166_PALETTES
volatile u32 rt166_fade[4]={0x46313636};   /* magic, unchanged fade steps skipped, unchanged completed fades skipped */
#endif
/* a fade step (mkpal.c transfer_palettes): the palette is the source palette
   at this level, computed only for the entries the frame's cels use */
#ifdef RT166_PALETTES
/* v166: the ARM60 has no halfword loads or stores, so a 16-bit palette loop
   costs byte operations per entry. These walk a palette two entries per
   32-bit word (the 3DO is big-endian: entry 2k is the high half) when both
   arrays are word aligned. complete(): a finished fade (level 0 or 128). */
#define PAL166_ALIGNED(a,b) ((((u32)(a))|((u32)(b)))&3)==0
static void pal166_complete(u16 *dst,const u16 *src,int n,int level)
{
  int i=0;
  if(PAL166_ALIGNED(dst,src) && n>=2){
    u32 *d=(u32*)dst;const u32 *w=(const u32*)src;int k,pairs=n>>1;
    if(level==128){
      d[0]=(w[0]&0x7fff0000u)|((w[0]&0x7fffu)|0x8000u);   /* entry 0 keeps no STP */
      for(k=1;k<pairs;k++)d[k]=(w[k]&0x7fff7fffu)|0x80008000u;
    }else{
      d[0]=0x00008000u;
      for(k=1;k<pairs;k++)d[k]=0x80008000u;
    }
    i=pairs<<1;
  }
  for(;i<n;i++)dst[i]=(u16)((level==128?(src[i]&0x7fff):0)|(i?0x8000:0));
}
static int pal166_same_complete(const u16 *dst,const u16 *src,int n,int level)
{
  int i=0;
  if(PAL166_ALIGNED(dst,src) && n>=2){
    const u32 *d=(const u32*)dst,*w=(const u32*)src;int k,pairs=n>>1;
    if(level==128){
      if(d[0]!=((w[0]&0x7fff0000u)|((w[0]&0x7fffu)|0x8000u)))return 0;
      for(k=1;k<pairs;k++)if(d[k]!=((w[k]&0x7fff7fffu)|0x80008000u))return 0;
    }else{
      if(d[0]!=0x00008000u)return 0;
      for(k=1;k<pairs;k++)if(d[k]!=0x80008000u)return 0;
    }
    i=pairs<<1;
  }
  for(;i<n;i++)if(dst[i]!=(u16)((level==128?(src[i]&0x7fff):0)|(i?0x8000:0)))return 0;
  return 1;
}
#endif
void rt_fade_palette(const u_short *src, int n, int level, int x, int y)
{
  u_short id = (u_short)getClut(x, y);
  int s = clut_slot(id);
  Clut *c;
  while(cluts[s].used && clut_ids[s] != id) s = (s + 1) & (NCLUT - 1);
  c = &cluts[s];
  if(n > 256) n = 256;
#ifdef RT166_PALETTES
  /* v166: a fade step that leaves the palette exactly as it is (the same
     source at the same level, or a completed fade already materialised with
     these colours) keeps its version, so nothing downstream rebuilds. */
  if(c->used && n >= 0 && c->n == n && c->stp_any == (n > 1)) {
    if(c->fsrc == src && c->flevel == level) { rt166_fade[1]++; return; }
#ifdef RT89_NORMAL
    if(!c->fsrc && c->c && (level == 0 || level == 128) &&
       ((u32)src + (u32)n * 2 <= (u32)c->c || (u32)src >= (u32)c->c + (u32)c->cap * 2)) {
      if(pal166_same_complete(c->c, src, n, level)) { rt166_fade[2]++; return; }
    }
#endif
  }
#endif
  c->used = 1; clut_ids[s] = id;
  c->n = (u16)n; c->stp_any = n > 1;
  c->fsrc = src; c->flevel = level;
#ifdef RT89_NORMAL
  rt89_fades[1]++;
  if((level==0 || level==128) && c->c && n>=0 && c->cap>=n &&
     ((u32)src+(u32)n*2<=(u32)c->c || (u32)src>=(u32)c->c+(u32)c->cap*2)) {
    int i;
#if defined(RT166_PALETTES) && !defined(RT89_CHECK)
    pal166_complete(c->c,src,n,level);(void)i;
#else
    for(i=0;i<n;i++) {
      u16 color=(u16)((level==128?(src[i]&0x7fff):0)|(i?0x8000:0));
#ifdef RT89_CHECK
      if(color!=fade1(src[i],level,i)){rt89_fades[7]++;rt_fatal("completed fade color mismatch");}
      rt89_fades[6]++;
#endif
      c->c[i]=color;
    }
#endif
    c->fsrc=0;rt89_fades[2]++;if(level==128)rt89_fades[3]++;else rt89_fades[4]++;
  } else if(level==0 || level==128)rt89_fades[5]++;
#endif
  c->ver = ++clut_ver;
}

#ifdef RT166_VDL
/* v166: whole-screen fades through the display colour table. While every
   queued palette step of a tick uses the same level, the CLUTs keep their full
   colours and the screen's VDL colour table applies the level instead:
   min(31, c*level>>7) per component, the same arithmetic as fade1. Any other
   tick replays the logical levels in software and resets the table. */
/* magic, fades begun, virtual ticks, aborts, table writes, frames shown faded, palettes tracked, last level */
volatile u32 rt166_vdl[12]={0x56313636};
typedef struct {const u_short *src,*full;int n,x,y,level,fulln;u32 fullver;Clut *cl;} Vdl166Pal;
static Vdl166Pal vdl166_pal[48];
static int vdl166_npal,vdl166_on,vdl166_level=128,vdl166_screen[4]={128,128,128,128},vdl166_cursor;
void rt166_vdl_begin(void){vdl166_on=1;rt166_vdl[1]++;}
int rt166_vdl_active(void){return vdl166_on;}
static void vdl166_off(void){vdl166_on=0;vdl166_npal=0;vdl166_cursor=0;vdl166_level=128;memset(vdl166_pal,0,sizeof(vdl166_pal));}
/* replay every tracked palette at its logical level, then leave the mode */
void rt166_vdl_abort(void)
{
  int i;
  for(i=0;i<vdl166_npal;i++)rt_fade_palette(vdl166_pal[i].src,vdl166_pal[i].n,vdl166_pal[i].level,vdl166_pal[i].x,vdl166_pal[i].y);
  if(vdl166_on)rt166_vdl[3]++;
  vdl166_off();
}
/* one uniform fade step of a palette: keep (or put) its CLUT at full colours */
int rt166_vdl_step(const u_short *src,int n,int level,int x,int y)
{
  int i=vdl166_cursor;
  /* the fade processes step their palettes in the same order every tick */
  if(i>=vdl166_npal || vdl166_pal[i].x!=x || vdl166_pal[i].y!=y)
    for(i=0;i<vdl166_npal;i++)if(vdl166_pal[i].x==x && vdl166_pal[i].y==y)break;
  if(i==vdl166_npal){if(i==48)return 0;vdl166_npal++;rt166_vdl[6]=vdl166_npal;vdl166_pal[i].cl=0;}
  vdl166_cursor=i+1<vdl166_npal?i+1:0;
  vdl166_pal[i].src=src;vdl166_pal[i].n=n;vdl166_pal[i].x=x;vdl166_pal[i].y=y;vdl166_pal[i].level=level;
  /* put the CLUT at full colours once per source; while nothing else touched
     it (same version), later steps of the fade cost nothing here */
  {
    Clut *cl=vdl166_pal[i].cl;   /* CLUT slots never move once used */
    if(vdl166_pal[i].full!=src || vdl166_pal[i].fulln!=n || !cl || cl->ver!=vdl166_pal[i].fullver){
      rt_fade_palette(src,n,128,x,y);
      cl=vdl166_pal[i].cl=find_clut((u_short)getClut(x,y));
      vdl166_pal[i].full=src;vdl166_pal[i].fulln=n;vdl166_pal[i].fullver=cl?cl->ver:0;
    }
  }
  return 1;
}
void rt166_vdl_set(int level)
{
  vdl166_level=level;rt166_vdl[2]++;rt166_vdl[7]=(u32)level;
  if(level>=128)vdl166_off();
}
/* called with the screen about to be displayed */
static void vdl166_present(Item screen,int index)
{
  int level=vdl166_drawn;
  if(index<0 || index>3)return;
  if(level<128)rt166_vdl[5]++;
  if(vdl166_screen[index]==level)return;
  if(level>=128)ResetScreenColors(screen);
  else {
    u32 e[32];int c;
    for(c=0;c<32;c++){int v=(c*level)>>7;if(v>31)v=31;v=(v<<3)|(v>>2);e[c]=MakeCLUTColorEntry(c,v,v,v);}
    SetScreenColors(screen,e,32);
  }
  vdl166_screen[index]=level;rt166_vdl[4]++;
}
#endif

void LoadMk3Palette(u_short *src, int n, int x, int y)
{
  u_short id = (u_short)getClut(x, y);
  int s = clut_slot(id), i;
  Clut *c;
  while(cluts[s].used && clut_ids[s] != id) s = (s + 1) & (NCLUT - 1);
  c = &cluts[s];
  if(n > 256) n = 256;
#ifdef RT87_PROBE
  rt87_palette[1]++;
  if(c->used && !c->fsrc && c->n==n && !memcmp(c->c,src,n*sizeof(u16)))rt87_palette[2]++;
#endif
#ifdef RT87_DEDUP
  if(c->used && !c->fsrc && c->n==n && !memcmp(c->c,src,n*sizeof(u16)))return;
#endif
  c->used = 1; clut_ids[s] = id;
  if(c->cap < n)
    {
      if(c->c) FreeMem(c->c, c->cap * 2);
      c->c = (u16*)AllocMem(n * 2, MEMTYPE_ANY);
      c->cap = c->c ? (u16)n : 0;
      if(!c->c) {rt114[5]++;rt_fatal("native-only palette allocation failed");c->n = 0; c->ver = ++clut_ver; return; }
    }
  c->n = (u16)n; c->stp_any = 0; c->fsrc = 0;
#ifdef RT166_PALETTES
  i = 0;
  if(PAL166_ALIGNED(c->c, src) && n >= 2)
    {
      u32 *d = (u32*)c->c, acc = 0; const u32 *w = (const u32*)src; int k, pairs = n >> 1;
      for(k = 0; k < pairs; k++) { u32 v = w[k]; d[k] = v; acc |= v; }
      if(acc & 0x80008000u) c->stp_any = 1;
      i = pairs << 1;
    }
  for(; i < n; i++)
#else
  for(i = 0; i < n; i++)
#endif
    {
      c->c[i] = src[i];
      if(src[i] & 0x8000) c->stp_any = 1;
    }
  c->ver = ++clut_ver;
}

/* ------------------------------------------------------------ VRAM map */

enum { V_RAW = 0, V_STUB = 1, V_P6 = 2, V_T16 = 3, V_IMG = 4, V_UI140 = 5 };   /* V_IMG: the game's compressed image, decoded when first drawn (rowb: decoded row bytes) */   /* V_P6: 6-bit rows at src, rowb bytes apart */
typedef struct { short x, y, w, h; const u8 *src; int kind; int id; u32 stamp; u8 *snap; int snapb; int rowb; u32 sum1, sum2; int cref; const u16 *rowmap; } VEnt;   /* rowmap: sparse page (only rows with art stored) */
static const u8 zero_row[1024];
/* row r of a VRAM entry's texels (stride: bytes per full row) */
#define VROW(rowmap, src, r, stride) ((rowmap) ? ((rowmap)[r] == 0xffff ? zero_row : (src) + (u32)(rowmap)[r] * (u32)(stride)) : (src) + (r) * (stride))
#define NVENT 192
/* Grow only between uploads. No VEnt address is retained across an upload;
   the spatial grid holds indices, while texture memos retain source pixels. */
static VEnt *vram;
static int vram_capacity;
static void vram159_reserve(int need)
{
  VEnt *next;int cap;
  if(need<=vram_capacity)return;
  cap=(need+15)&~15;if(cap<32)cap=32;if(cap>NVENT)cap=NVENT;   /* v255: 32 from the start: most fights come to that, and the copy needed both lists at once */
  if(need>cap){rt159[8]++;rt_fatal("VRAM map capacity exceeded");}
  next=(VEnt*)rt156_alloc(cap*sizeof(VEnt));
  if(vram){memcpy(next,vram,vram_capacity*sizeof(VEnt));FreeMem(vram,vram_capacity*sizeof(VEnt));}
  vram=next;vram_capacity=cap;rt159[2]=cap;rt159[3]++;rt159[4]=cap*sizeof(VEnt);
}
static int nvram;
static u32 vstamp;
static int grid_dirty = 1;
#define P6_ROW_BYTES 192                    /* 256 texels x 6 bits */
#define P6_PAGE_BYTES (256 * P6_ROW_BYTES)

/* resident texture data (files kept in memory): uploads from here are used
   in place; anything else (decompression buffers, the floor buffers) is
   copied at upload time, as the PSX GPU would */
#define NSTATIC 8
static struct { const u8 *a, *b; } statics[NSTATIC];
static int nstatics;
void rt_static_texture_range(const void *a, const void *b)
{
  if(nstatics < NSTATIC) { statics[nstatics].a = (const u8*)a; statics[nstatics].b = (const u8*)b; nstatics++; }
}
static int is_static(const u8 *p)
{
  int i;
  for(i = 0; i < nstatics; i++) if(p >= statics[i].a && p < statics[i].b) return 1;
  return 0;
}
/* decoded-frame cache: compressed image -> 6-bit cel rows, reused when the
   game shows the same frame again (mksony.c uncompress_image) */
typedef struct { const u8 *key; u8 *blk; int bytes, tw, h, rowb, ref; u32 used;
                 u8 *pk; int pkb; short plu, plv, psw, psh;   /* 8-bit packed cel of a region */
                 u8 rep[32]; u_short pclut; u32 pver; u16 plut[32]; } FCache;
#define NFC 4     /* frame cache: unused since fighters are cels */
#define FC_BUDGET (240 * 1024)
static FCache fc[NFC];
static const u8 *dec_src, *dec_out;

static void vent_free(VEnt *e)
{
  if(e->snap) { tmemo_drop_src(e->snap); FreeMem(e->snap, e->snapb); e->snap = 0; }
  if(e->cref) { fc[e->cref - 1].ref--; e->cref = 0; }
}

static void fc_drop(int i)
{
  FreeMem(fc[i].blk, fc[i].bytes); fc_bytes -= fc[i].bytes;
  if(fc[i].pk) { FreeMem(fc[i].pk, fc[i].pkb); fc_bytes -= fc[i].pkb; fc[i].pk = 0; }
  fc[i].blk = 0; fc[i].key = 0;
}

static int fc_make_room(int need)
{
  while(fc_bytes + need > FC_BUDGET)
    {
      int i, old = -1; u32 best = 0xffffffffu;
      for(i = 0; i < NFC; i++)
        if(fc[i].blk && !fc[i].ref && fc[i].used < best) { best = fc[i].used; old = i; }
      if(old < 0) return 0;
      fc_drop(old);
    }
  return 1;
}

u8 *rt_frame_cached(u8 *src)
{
  int i;
  for(i = 0; i < NFC; i++)
    if(fc[i].blk && fc[i].key == src) { fc[i].used = frame_no; fc_hits++; return fc[i].blk; }
  fc_miss++;
  return 0;
}

u32 rt_dcomp_peak;               /* most of the decompression buffer used in one tick (stats) */
void rt_frame_decoded(u8 *src, u8 *out)
{
  extern long *idcomp_base;
  u32 used;
  dec_src = src; dec_out = out;
  used = (u32)((u8*)out - (u8*)idcomp_base);    /* start of this image; its size is added at upload */
  if(used > rt_dcomp_peak && used < 0x100000) rt_dcomp_peak = used;
  if(used > 45 * 1024 && used < 0x100000) { static int warned; if(!warned++) printf("rt: WARNING decompression buffer at %d of 51200 bytes\n", (int)used); }
}

static void fc_insert(const u8 *key, const u8 *packed, int pbytes, int tw, int h, int rowb)
{
  int i, slot = -1;
  if(!fc_make_room(pbytes + 8)) return;
  for(i = 0; i < NFC; i++) if(!fc[i].blk) { slot = i; break; }
  if(slot < 0) return;
  fc[slot].blk = (u8*)AllocMem(pbytes + 8, MEMTYPE_ANY);
  if(!fc[slot].blk) return;
  fc[slot].blk[0] = 'P'; fc[slot].blk[1] = '6'; fc[slot].blk[2] = 'F'; fc[slot].blk[3] = 'C';
  ((u32*)fc[slot].blk)[1] = (u32)slot;
  memcpy(fc[slot].blk + 8, packed, pbytes);
  fc[slot].key = key; fc[slot].bytes = pbytes + 8; fc[slot].tw = tw; fc[slot].h = h;
  fc[slot].rowb = rowb; fc[slot].ref = 0; fc[slot].used = frame_no;
  fc[slot].pk = 0; fc[slot].pkb = 0; fc[slot].pver = 0; fc[slot].pclut = 0;
  fc_bytes += pbytes + 8;
}

/* 8-bit texels -> 6-bit coded-cel rows (16 texels per 3 words, MSB first);
   returns the OR of all texels (>= 64 means it does not fit) */
extern u32 rt_pack6(u32 *dst, const u8 *src, int groups);   /* rt_mem.s */
static u32 pack6(u32 *dst, int rowb, const u8 *src, int tw, int h)
{
  u32 any = 0;
  int y, x, full = tw >> 4;
  st_pack6++; st_pack6px += tw * h;
  for(y = 0; y < h; y++)
    {
      const u8 *s = src + y * tw;
      u32 *d = (u32*)((u8*)dst + y * rowb);
      if(full) { any |= rt_pack6(d, s, full); d += 3 * full; }
      for(x = full << 4; x < tw; x += 16)
        {
          u32 t[16]; int k;
          for(k = 0; k < 16; k++) { t[k] = x + k < tw ? s[x + k] : 0; any |= t[k]; }
          d[0] = (t[0] << 26) | (t[1] << 20) | (t[2] << 14) | (t[3] << 8) | (t[4] << 2) | (t[5] >> 4);
          d[1] = (t[5] << 28) | (t[6] << 22) | (t[7] << 16) | (t[8] << 10) | (t[9] << 4) | (t[10] >> 2);
          d[2] = (t[10] << 30) | (t[11] << 24) | (t[12] << 18) | (t[13] << 12) | (t[14] << 6) | t[15];
          d += 3;
        }
    }
  return any;
}

/* checksum of an upload (word aligned sources; the floor buffers and
   decompression buffers are) */
extern void rt_sums(const u32 *p, int words, u32 *out2);   /* rt_mem.s */
static void texel_sums(const u8 *p, int bytes, u32 *s1, u32 *s2)
{
  u32 o[2] = { 0, 0 }, a = 0, b = 0;
  while(((u32)p & 3) && bytes > 0) { a += *p; b = ((b << 3) | (b >> 29)) ^ *p++; bytes--; }
  if(bytes >= 4) { rt_sums((const u32*)p, bytes >> 2, o); p += bytes & ~3; bytes &= 3; }
  while(bytes-- > 0) { a += *p; b = ((b << 3) | (b >> 29)) ^ *p++; }
  *s1 = o[0] + a; *s2 = o[1] ^ b;
}

static int words_equal(const u32 *a, const u32 *b, int bytes)
{
  int n = bytes >> 2;
  while(n >= 4) { if(a[0] != b[0] || a[1] != b[1] || a[2] != b[2] || a[3] != b[3]) return 0; a += 4; b += 4; n -= 4; }
  while(n-- > 0) if(*a++ != *b++) return 0;
  return 1;
}

/* ---- Packed coded stage tiles (tools/repack_stage62.py): each region of the stage art is
   one packed coded cel of 32 palette slots; rep[] gives the game palette
   index of each slot, so the cel's palette comes from the game's live
   palette (fades exact).  The floor is unpacked coded rows, same idea. */
typedef struct { u8 page, pad; u16 u, v, w, h; u16 o_hi, o_lo; u8 rep[32]; u16 pad2; } T8Tile;   /* 48 bytes */
typedef struct { u16 rowt, rows; u16 o_hi, o_lo; u8 rep[32]; } T8Floor;                         /* 40 bytes */
#ifdef RT66_CULL
/* magic, candidate objects, culled objects/source area, partial objects,
   surviving source area, left/right/above/below counts, reserved */
#ifdef RT201_SELPROG
volatile u32 rt66_cull[20]={0x53454C50,   /* v201: the select program; test runs look for the fight program's mark */
#else
volatile u32 rt66_cull[20]={0x56363643,
#endif
0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static int rt66_outside(int x,int y,int w,int h)
{
  rt66_cull[1]++;
  /* A flipped CEL can paint its far corner. Keep edge-touching pieces;
     reject only rectangles definitely outside the 320x240 framebuffer. */
  if(x+w<0 || x>319 || y+h<0 || y>239) {
    rt66_cull[2]++;rt66_cull[3]+=(u32)w*h;
    if(x+w<0)rt66_cull[6]++;if(x>319)rt66_cull[7]++;
    if(y+h<0)rt66_cull[8]++;if(y>239)rt66_cull[9]++;
    return 1;
  }
  if(x<0 || y<0 || x+w>320 || y+h>240)rt66_cull[4]++;
  rt66_cull[5]+=(u32)w*h;
  return 0;
}
#ifdef RT66_CHECK
static void rt66_bounds_check(void)
{
  static const short cases[][5]={
    {-20,10,20,8,0},{-21,10,20,8,1},{319,10,1,8,0},{320,10,1,8,1},
    {10,-8,8,8,0},{10,-9,8,8,1},{10,239,8,1,0},{10,240,8,1,1},
    {-1,10,8,8,0},{-400,10,800,8,0},{10,-400,8,800,0},{0,0,320,240,0}};
  unsigned int i;int bad=0;
  for(i=0;i<sizeof(cases)/sizeof(cases[0]);i++)
    if(rt66_outside(cases[i][0],cases[i][1],cases[i][2],cases[i][3])!=cases[i][4])bad++;
  for(i=1;i<20;i++)rt66_cull[i]=0;
  rt66_cull[10]=sizeof(cases)/sizeof(cases[0]);rt66_cull[11]=bad;
  if(bad)rt_fatal("CEL culling boundary check failed");
}
#endif
#endif
static const u8 *t8_blob;
static u32 stage62_bpp = PRE0_BPP_8;
#ifdef RT216_TILE4
#define T216_BPP(t) ((t)->pad2==4?PRE0_BPP_4:stage62_bpp)   /* v216i: a 4-bit stage tile (the Bell Tower's tower picture) */
#else
#define T216_BPP(t) stage62_bpp
#endif
static const T8Tile *t8_tile;
/* T8IDX(t) without a division (48-byte records; a few dozen tiles) */
#define T8IDX(t) ((int)(((((u32)((const u8*)(t) - (const u8*)t8_tile)) >> 4) * 0x5556u) >> 16))
static const T8Floor *t8_floor;
static int t8_ntile, t8_nfloor;
#ifdef RT122_GRAVE
#if defined(RT172_KNOCK) || defined(RT201_PSEL)
/* v172: the Soul build with the knock-through switches between the Soul and
   Balcony banks at runtime, so the bank constants come from a descriptor.
   v201: so does a build with the character select screen (its bank, then the arena's). */
typedef struct {u16 tiles,groups,pals;u32 g127,g135,crop;u16 floor_w,floor_h;s16 merge_plane,merge_x;short x[7],y[7];} Stage172Desc;
#ifdef RT172_KNOCK
#include "knock179.h"
#include KNOCK_DESC_A_H
#include KNOCK_DESC_B_H
#define RT201_ARENA_DESC KNOCK_DESC_A
#else
#include STAGE201_DESC_H                 /* the arena's descriptor (tools/build_windows.py) */
#define RT201_ARENA_DESC STAGE201_DESC
#endif
#ifdef RT201_PSEL
#include "psel201_desc.h"
#endif
static const Stage172Desc *rt172_stg=&RT201_ARENA_DESC;
#define GRAVE122_TILES (rt172_stg->tiles)
#define GRAVE123_FAR(k) 0
#define GRAVE127_GROUPS (rt172_stg->groups)
#ifdef RT172_KNOCK
#define GRAVE206_PSCAP KNOCK_PALSETS_CAP   /* v206: colour sets of the larger of the two banks */
#elif defined(STAGE201_PALSETS_CAP)
#define GRAVE206_PSCAP STAGE201_PALSETS_CAP
#endif
#ifdef RT182_KNOCK
#define GRAVE127_GROUPS_CAP KNOCK_GROUPS_CAP   /* v206: from the two banks' descriptors (tools/build_windows.py); v205: 52 */
#define GRAVE127_PALS 24                 /* Subway 21 palettes */
#elif !defined(RT172_KNOCK)
#define GRAVE127_GROUPS_CAP STAGE201_GROUPS_CAP   /* v201: the larger of the arena's and the select screen's */
#define GRAVE127_PALS STAGE201_PALS_CAP
#else
#define GRAVE127_GROUPS_CAP KNOCK_GROUPS_CAP   /* v206: from the two banks' descriptors; v205: 32 (Soul 23, Balcony 25) */
#define GRAVE127_PALS 16                 /* capacity; the bank's own count is rt172_stg->pals */
#endif
#define GRAVE127_OFFSET (rt172_stg->g127)
#define grave127_x (rt172_stg->x)
#define grave127_y (rt172_stg->y)
#define GRAVE135_OFFSET (rt172_stg->g135)
#define GRAVE135_RGB_PLANES 0
#define STAGE168_CROP_OFFSET (rt172_stg->crop)
#define STAGE168_FLOOR_W (rt172_stg->floor_w)
#define STAGE168_FLOOR_H (rt172_stg->floor_h)
#define STAGE168_MERGE_PLANE (rt172_stg->merge_plane)
#define STAGE168_MERGE_X (rt172_stg->merge_x)
#elif defined(RT182_SUBWAY)
#include "subw182_bank.h"
#elif defined(RT182_STREET)
#include "strt182_bank.h"
#elif defined(RT179_BANK)
#include "bank179_bank.h"
#elif defined(RT179_ROOF) && defined(RT179_LOCK)
#include "roof179l_bank.h"
#elif defined(RT179_ROOF)
#include "roof179_bank.h"
#elif defined(RT199_PORTAL)
#include "port199_bank.h"
#elif defined(RT245_KAHN)
#include "mock245_bank.h"
#elif defined(RT198_PIT) && defined(RT201_PIT4)
#include "pit201_bank.h"   /* v201 (visual change, --pit4): the wall and far background at 15 colours, 4-bit */
#include "pit201_fall.h"
#include "pit201_gore.h"
#elif defined(RT198_PIT)
#include "pit198_bank.h"
#include "pit198_fall.h"   /* v198: the fatality fall file */
#include "pit198_gore.h"   /* v198: and its gore file */
#elif defined(RT193_TEMPLE) && defined(RT177_LOCK3)
#include "temp195l3_bank.h"
#elif defined(RT193_TEMPLE) && defined(RT171_LOCK)
#include "temp194l_bank.h"
#elif defined(RT193_TEMPLE)
#include "temp193_bank.h"
#elif defined(RT176_BELL) && defined(RT177_LOCKF)
#include "bell177f_bank.h"
#elif defined(RT176_BELL) && defined(RT177_LOCK3)
#include "bell177l3_bank.h"
#elif defined(RT176_BELL) && defined(RT171_LOCK)
#include "bell177l_bank.h"
#elif defined(RT176_BELL)
#include "bell176_bank.h"
#elif defined(RT200_NOWALL)
#include "nowl200_bank.h"
#elif defined(RT172_TOWER)
#include "balc172_bank.h"
#elif defined(RT170_SOUL) && defined(RT171_LOCK)
#include "soul171l_bank.h"
#elif defined(RT170_SOUL)
#include "soul170_bank.h"
#elif defined(RT168_BRIDGE)
#include "bridge168_bank.h"
#elif defined(RT216_GTILE4)
#include "grave216t_bank.h"   /* v216k: the Graveyard bank with its stage tiles 4-bit (tools/tiles4_216.py) */
#elif defined(RT164_FLOOR4)
#include "grave164_bank.h"
#ifndef RT56_FIXED_FLOOR
#error "--floor-4bit needs the fixed floor renderer (RT56_FIXED_FLOOR)"
#endif
#else
#include "grave122_bank.h"
#endif
/* v168: stage plane roles. The Graveyard merges layers 6 and 7 into one far
   composite; the Bridge's three planes are all ordinary composed cells. */
#ifdef RT172_KNOCK
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD (rt172_stg==&KNOCK_DESC_B?KNOCK_MOD_B:KNOCK_MOD_A)
#elif defined(RT182_SUBWAY) || defined(RT182_STREET)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#ifdef RT182_SUBWAY
#define STAGE168_MOD BKGD_SUBWAY_MOD
#else
#define STAGE168_MOD BKGD_STREET_MOD
#endif
#elif defined(RT179_BANK) || defined(RT179_ROOF)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#ifdef RT179_BANK
#define STAGE168_MOD BKGD_BANK_MOD
#else
#define STAGE168_MOD BKGD_ROOF_MOD
#endif
#elif defined(RT198_PIT)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_PIT_MOD
#elif defined(RT199_PORTAL)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_HIDDEN_MOD
#elif defined(RT245_KAHN)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_MOCKPIT_MOD
#elif defined(RT193_TEMPLE)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_TEMPLE_MOD
#elif defined(RT176_BELL)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_BELL_MOD
#elif defined(RT172_TOWER)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#ifdef RT200_NOWALL
#define STAGE168_MOD BKGD_NOWALL_MOD
#else
#define STAGE168_MOD BKGD_TOWER_MOD
#endif
#elif defined(RT170_SOUL)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_SOUL_MOD
#elif defined(RT168_BRIDGE)
#define STAGE168_FAR_PLANE 0
#define STAGE168_SKIP_PLANE 0
#define STAGE168_MOD BKGD_BRIDGE_MOD
#else
#define STAGE168_FAR_PLANE 6
#define STAGE168_SKIP_PLANE 7
#endif
#include "rt_pit65.h"
#ifdef RT172_KNOCK
#define T8MAX KNOCK_TILE_CAP
#elif defined(RT201_PSEL)
#define T8MAX_STATIC STAGE201_TILES_CAP   /* v201: room for the larger bank */
#define T8MAX t8_ntile                    /* the floor's entry follows the loaded bank's tiles */
#else
#define T8MAX GRAVE122_TILES
#endif
volatile u32 rt122[24]={0x53313247};
#elif defined(RT64_PIT)
#include "pit64_bank.h"
#include "rt_pit65.h"
#define T8MAX PIT64_TILES
volatile u32 rt64_pit[12]={0x56363450,0,0,0,0,0,0,0,0,0,0,0};
#else
#define T8MAX 64
#endif
typedef struct { u_short clut; u32 ver; u32 used; u16 plut[32]; } T8Pl;
#ifdef RT172_KNOCK
static T8Pl *t8_pl;   /* v172: on the heap, sized per bank (the Soul has 15 tiles, the Balcony 50) */
static int t8_pl_n;static long t8_pl_bytes;
#define T8MAX_CAP KNOCK_TILE_CAP
#undef T8MAX
#define T8MAX (t8_pl_n - 1)   /* the floor's entry */
#elif defined(T8MAX_STATIC)
static T8Pl t8_pl[T8MAX_STATIC + 1];   /* v201: the floor's entry is t8_pl[t8_ntile] */
#define T8PL_BYTES sizeof(t8_pl)
#else
static T8Pl t8_pl[T8MAX + 1];   /* last: the floor */
#define T8PL_BYTES sizeof(t8_pl)
#endif

#ifdef RT65_DEFER_PIT
#include "pit65_bank.h"
static struct { T8Tile *tile;u32 offset; } pit65_external[PIT65_DEFERRED_TILES];
static int pit65_external_count;
static void pit65_pointer(T8Tile *t,u32 address)
{
  t->o_hi=(u16)(address>>16);t->o_lo=(u16)address;
}
static void pit65_prepare_tiles(void)
{
  int i;pit65_external_count=0;
  for(i=0;i<t8_ntile;i++) {
    T8Tile *t=(T8Tile*)&t8_tile[i];u32 o=((u32)t->o_hi<<16)|t->o_lo;
    if(o&0x80000000u) {
      o&=0x7fffffffu;
      if(pit65_external_count==PIT65_DEFERRED_TILES || o<PIT65_CEL_BEGIN || o>=PIT65_GEOMETRY_BEGIN)rt_fatal("Pit deferred CEL descriptor");
      pit65_external[pit65_external_count].tile=t;
      pit65_external[pit65_external_count++].offset=o;pit65_pointer(t,0);
    }
    else pit65_pointer(t,(u32)(t8_blob+o));
  }
  if(pit65_external_count!=PIT65_DEFERRED_TILES)rt_fatal("Pit deferred CEL count");
}
/* Resolve addresses once on load; no deferred-bank branch per fighting CEL. */
void rt_pit65_bind(const void *p)
{
  int i;
  if(pit65_external_count!=PIT65_DEFERRED_TILES)rt_fatal("Pit stage not prepared");
  for(i=0;i<PIT65_DEFERRED_TILES;i++)pit65_pointer(pit65_external[i].tile,p?(u32)p+pit65_external[i].offset:0);
}
#endif

static void t8_init(const u8 *b)
{
  const u32 *h = (const u32*)b;
  tmemo_drop_all();
  if(t8_blob == b) return;
#ifdef RT122_GRAVE
  bg150_invalidate();
#endif
  t8_blob = b;
  stage62_bpp = b[1]=='6' ? PRE0_BPP_6 : PRE0_BPP_8;
  t8_ntile = (int)h[1]; t8_nfloor = (int)h[2];
#ifdef RT122_GRAVE
  rt122[1]++;rt122[2]=t8_ntile;rt122[3]=t8_nfloor;
  if(t8_ntile!=GRAVE122_TILES || t8_nfloor!=1)rt_fatal("Graveyard bank header mismatch");
#endif
#ifdef RT64_PIT
  rt64_pit[1]++;rt64_pit[2]=t8_ntile;rt64_pit[3]=t8_nfloor;rt64_pit[4]=b[1]=='6'?6:8;
  if(t8_ntile!=PIT64_TILES || t8_nfloor)rt_fatal("Pit bank header mismatch");
#endif
  t8_tile = (const T8Tile*)(b + 16);
  t8_floor = (const T8Floor*)(t8_tile + t8_ntile);
#ifdef RT65_DEFER_PIT
  pit65_prepare_tiles();
#endif
#ifdef RT172_KNOCK
  /* sized for this bank's tiles (+1: the floor); the floor's entry is the last */
  if(t8_ntile>T8MAX_CAP)rt_fatal("v172 tile count");
  if(t8_pl)FreeMem(t8_pl,t8_pl_bytes);
  t8_pl_n=t8_ntile+1;t8_pl_bytes=(long)(sizeof(T8Pl)*t8_pl_n);
  if(!(t8_pl=(T8Pl*)AllocMem(t8_pl_bytes,MEMTYPE_ANY)))rt_fatal("v172 tile palettes");
  memset(t8_pl, 0, t8_pl_bytes);
#else
  memset(t8_pl, 0, T8PL_BYTES);
#endif
  printf("rt: stage art: %d tiles (%d-bit packed), %d floor\n", t8_ntile, b[1]=='6'?6:8, t8_nfloor);
}

/* Deferred builds resolve file offsets once at stage/fatality load time. */
#ifdef RT198_PIT
static const u8 *rt198_fall_mem;   /* v198: the Pit fall file's first piece while the fatality runs (rt_pit198.inc) */
static u8 *rt198_fallp[PIT198_FALL_FILES];   /* its pieces (0 once let go) */
#define RT198_FALLP(off) (rt198_fallp[(off)/PIT198_FALL_CHUNK]?rt198_fallp[(off)/PIT198_FALL_CHUNK]+(off)%PIT198_FALL_CHUNK:0)
static u8 *rt198_gore;             /* v198: and its gore file, from the bottom of the fall */
static u8 *rt198_tail[STAGE198_TAIL_FILES];   /* v198: the pixels of planes 1 and 2 (ARTPITn.BIN) */
static int rt198_tail_lent;                   /* v198: the fall has left them behind: the first piece holds the gore */
static u8 *rt198_band;                        /* v220: the fall band (ARTPITB.BIN): what planes 1, 2 hide of the far planes; cells marked 0x7f */
#endif
static const u8 *t8_pixels(const T8Tile *t)
{
  u32 offset=((u32)t->o_hi<<16)|t->o_lo;
#ifdef RT65_DEFER_PIT
  return (const u8*)offset;
#else
#ifdef RT198_PIT
  if(offset&0x80000000u)return rt198_fall_mem?RT198_FALLP(offset&0x7fffffffu):0;
  if(rt198_gore && (u32)t-(u32)rt198_gore<(u32)PIT198_GORE_BYTES)return rt198_gore+offset;   /* a gore record */
#endif
  return t8_blob+offset;
#endif
}

static void cel_flush(void);
static int npool;
/* palettes are built when an object is queued and read when the frame is
   drawn: a cached palette already used this frame is never rebuilt in place;
   a second palette for the same art that frame comes from a small ring */
/* v271: 64 of them, on the heap. With 16, the ring came round within one frame of Sindel's hair fatality (28 pieces
   of the victim flying): blood and fighter were drawn in the pieces' colours */
#ifndef NPLA
#define NPLA 64
#endif
static u16 (*pl_arena)[32];
static int npla;
#ifdef RT271_COUNT
volatile u32 rt271[8]={0x52323731};static u32 rt271_at[NPLA];   /* taken, taken this frame, most a frame, overwritten too early */
#endif
extern void *rt156_alloc(unsigned long);
/* and cel_plut's table, behind it. PLUTs are consumed by word-addressed hardware; keep them 32-bit aligned. */
#define FPL_N 16
typedef struct { const void *rec; u32 ver, used; u_short clut,pad; u16 plut[32]; } Fpl;
static Fpl *fpl;
void rt271_ring(void){if(!fpl){fpl=(Fpl*)rt156_alloc(FPL_N*sizeof(Fpl)+NPLA*32*sizeof(u16));pl_arena=(u16(*)[32])(fpl+FPL_N);}}
static u16 *pl_take(void)
{
  u16 *pl;
#ifdef RT271_COUNT
  {static u32 f;u32 now=present_count+1;rt271[1]++;if(f!=now){f=now;rt271[2]=0;}if(++rt271[2]>rt271[3])rt271[3]=rt271[2];
   if(rt271_at[npla]&&now-rt271_at[npla]<=1)rt271[4]++;rt271_at[npla]=now;}
#endif
  pl = pl_arena[npla]; npla = (npla + 1) & (NPLA - 1);
  return pl;
}
#ifdef RT216_ASM
extern void rt216_build_plut(u16 *, const u8 *, Clut *, int);
void build_plut_c(u16 *pl, const u8 *rep, Clut *cl, int zero_rep0);
#define build_plut rt216_build_plut
void build_plut_c(u16 *pl, const u8 *rep, Clut *cl, int zero_rep0)
#else
static void build_plut(u16 *pl, const u8 *rep, Clut *cl, int zero_rep0)
#endif
{
  int i;
  pl[0] = 0;
  for(i = 1; i < 32; i++)
    {
      u16 pc,o;
#ifdef RT87_ZERO
      if(zero_rep0 && !rep[i]){pl[i]=0;continue;}
#endif
      pc = cl && rep[i] < cl->n ? CLUT_C(cl, rep[i]) : 0;
      if((zero_rep0 && !rep[i]) || pc == 0) o = 0;
      else { o = psx2rgb(pc) & 0x7fff; if(!o) o = 1; }
      pl[i] = o;
    }
}
/* the palette of slot table rep[] from the game's palette clutid, cached */
#ifdef RT47_PROFILE
static u16 *r47_base_t8_plut(int k, const u8 *rep, u_short clutid)
#else
static u16 *t8_plut(int k, const u8 *rep, u_short clutid)
#endif
{
  Clut *cl = find_clut(clutid);
  u32 ver = cl ? cl->ver : 0;
  int i;
  (void)i;
#ifdef RT68_KEY
  bg68_last_ver=ver;
#endif
  if(t8_pl[k].clut == clutid && t8_pl[k].ver == ver && ver) { t8_pl[k].used = present_count + 1; return t8_pl[k].plut; }
  st_plut8++;
  if(t8_pl[k].used == (u32)present_count + 1)
    { u16 *pl = pl_take(); build_plut(pl, rep, cl, 1); return pl; }
  build_plut(t8_pl[k].plut, rep, cl, 1);
  t8_pl[k].clut = clutid; t8_pl[k].ver = ver; t8_pl[k].used = present_count + 1;
  return t8_pl[k].plut;
}
#ifdef RT47_PROFILE
static u16 *t8_plut(int k, const u8 *rep, u_short clutid)
{
  u16 * result; r47_enter(13); result=r47_base_t8_plut(k,rep,clutid); r47_leave(); return result;
}
#endif


static const T8Tile *t8_find(int page, int lu, int lv)
{
  static const T8Tile *last;
  int i;
  if(last && last->page == page && last->u == lu && last->v == lv) return last;
  for(i=0;i<t8_ntile;i++)if(t8_tile[i].page==page && t8_tile[i].u==lu && t8_tile[i].v==lv)return last=&t8_tile[i];
  for(i = 0; i < t8_ntile; i++)
    {
      const T8Tile *t = &t8_tile[i];
      if(t->page == page && lu >= t->u && lu < t->u + t->w && lv >= t->v && lv < t->v + t->h){rt122[11]++;return last=t;}
    }
  return 0;
}

#ifdef RT65_DEFER_PIT
#define T8_BAD_HEIGHT(sh,t) ((sh)>(t)->h)
#else
#define T8_BAD_HEIGHT(sh,t) ((sh)!=(t)->h)
#endif
static void place_ccb(CCB *c, int x0, int y0, int x1, int y1, int x2, int y2, int sw, int sh);
/* v164: equality of two buffers a word at a time (the C library memcmp is a
   byte loop); falls back to memcmp when either side or the size is unaligned. */
#ifdef RT216_ASM
extern int rt216_same(const void *,const void *,u32);   /* v216: rt/rt_asm216.s */
#define rt_same rt216_same
#else
static int rt_same(const void *a,const void *b,u32 bytes)
{
  const u32 *x=(const u32*)a,*y=(const u32*)b;
  if((((u32)a|(u32)b|bytes)&3))return !memcmp(a,b,bytes);
  for(bytes>>=2;bytes;bytes--)if(*x++!=*y++)return 0;
  return 1;
}
#endif
static CCB *cel_emit(const CCB *proto);
static CCB *cel_new(u32 flags, void *src, void *plut, u32 pre0, u32 pre1, u32 pixc);

static void draw_tile8(const T8Tile *t, u_short clutid, int sw, int sh,
                       int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  int k = T8IDX(t);
  u16 *pl = t8_plut(k < T8MAX ? k : T8MAX - 1, t->rep, clutid);
  CCB *c = cel_new(CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED,
                   (void*)(t8_pixels(t)), pl,
                   ((u32)(sh - 1) << 6) | T216_BPP(t), (u32)(sw - 1) | PRE1_TLLSB_PDC0,
                   semi ? 0x0F810F81u : 0x1F001F00u);
  place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  px_t16 += sw * sh;
}

static int draw_t8(int page, u_short clutid, int lu, int lv, int sw, int sh,
                   int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  const T8Tile *t = t8_find(page, lu, lv);
  CCB *c;
  int k;
  if(!t) return 0;
  if(lu != t->u || lv != t->v || sw > t->w || T8_BAD_HEIGHT(sh,t)) return 1;   /* whole tiles only (all the game draws) */
  k = T8IDX(t);
  {
    u16 *pl = t8_plut(k < T8MAX ? k : T8MAX - 1, t->rep, clutid);
    c = cel_new(CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED,
                (void*)(t8_pixels(t)), pl,
                ((u32)(sh - 1) << 6) | T216_BPP(t), (u32)(sw - 1) | PRE1_TLLSB_PDC0,
                semi ? 0x0F810F81u : 0x1F001F00u);
  }
  place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  px_t16 += sw * sh;
  return 1;
}

static const u8 *frame_map(const u8 *src);
static int fc_insert_pk(const u8 *key, const u8 *b, int tw, int h, const u8 *m);
static const void *vimg_src;   /* rt_vimg: the image being registered */
static int vimg_rowb;
static void vram_add(short x, short y, short w, short h, const void *p)
{
  const u8 *b = (const u8*)p, *o;
  int i, j, tw = w * 2, rowb = ((tw + 15) / 16) * 12, pbytes = rowb * h, volatile_upload = 0;
  u32 s1 = 0, s2 = 0;
  u8 *pk = 0;
  if(w <= 0 || h <= 0) return;
  tmemo_drop_rect(x, y, w, h);
  if(b[0] == 'P' && b[1] == '6' && b[2] == 'F' && b[3] == 'C')
    {
      int ci = (int)((const u32*)p)[1];
      FCache *f = &fc[ci];
      if(f->tw == tw && f->h == h)
        {
          for(i = j = 0; i < nvram; i++)
            {
              VEnt *e = &vram[i];
              int cover = e->x >= x && e->y >= y && e->x + e->w <= x + w && e->y + e->h <= y + h;
              int overlap = e->x < x + w && x < e->x + e->w && e->y < y + h && y < e->y + e->h;
              if(cover || (overlap && (e->snap || e->cref))) { vent_free(e); continue; }
              vram[j++] = *e;
            }
          nvram = j;
          if(nvram == NVENT) { vent_free(&vram[0]); memmove(vram, vram + 1, sizeof(VEnt) * (NVENT - 1)); nvram--; }
          {
            VEnt *e;vram159_reserve(nvram+1);e=&vram[nvram];
            memset(e, 0, sizeof(*e));
            e->x = x; e->y = y; e->w = w; e->h = h; e->kind = V_P6;
            e->src = f->blk + 8; e->rowb = f->rowb; e->cref = ci + 1; f->ref++;
            e->stamp = ++vstamp;
          }
          nvram++; grid_dirty = 1;
          return;
        }
      b = 0;  /* size mismatch: cannot happen for one image; ignore the upload */
      return;
    }
  o = (b[0] == 'P' && b[1] == '6') || (b[0] == 'M' && b[1] == 'K' && b[2] == '3' && b[3] == 'C') || p == vimg_src ? b : rt_origin(p);
  /* volatile texels (decompression buffers, floor buffers) are captured now,
     as the PSX GPU would copy them; 6-bit texels are packed for coded cels */
  /* a decoded fighter frame with a colour map: straight to a packed cel,
     registered through its cache marker like a cached frame */
  if(p != vimg_src && o == b && b == dec_out && dec_src && !is_static(o))
    {
      const u8 *m = frame_map(dec_src);
      { extern long *idcomp_base; extern u32 rt_dcomp_peak; u32 end = (u32)(b + tw * h - (const u8*)idcomp_base); if(end > rt_dcomp_peak && end < 0x100000) rt_dcomp_peak = end; }
      if(m)
        {
          int ci = fc_insert_pk(dec_src, b, tw, h, m);
          dec_out = 0;
          if(ci >= 0) { st_up++; vram_add(x, y, w, h, fc[ci].blk); return; }
        }
    }
  if(p != vimg_src && o == b && !(b[0] == 'P' && b[1] == '6') && !(b[0] == 'M' && b[1] == 'K' && b[2] == '3' && b[3] == 'C') && !is_static(o))   /* stubs: no pixels behind them */
    {
      texel_sums(b, tw * h, &s1, &s2);
      st_up++; st_upbytes += tw * h;
      for(i = nvram - 1; i >= 0; i--)
        {
          VEnt *e = &vram[i];
          if(e->x == x && e->y == y && e->w == w && e->h == h)
            {
              if(e->snap && e->sum1 == s1 && e->sum2 == s2) { st_same++; return; }   /* same texels again */
              break;
            }
        }
#ifdef RT_PACK6_UPLOADS
      pk = (u8*)AllocMem(pbytes, MEMTYPE_ANY);
      { /* which images keep getting packed (diagnostic) */
        static const void *who[32]; static int cnt[32], tws[32], hs[32], total;
        int k;
        for(k = 0; k < 32 && who[k] && who[k] != (const void*)(b == dec_out ? dec_src : b); k++) ;
        if(k < 32) { if(!who[k]) { who[k] = (const void*)(b == dec_out ? dec_src : b); tws[k] = tw; hs[k] = h; } cnt[k]++; }
        if(++total == 600)
          for(k = 0; k < 32 && who[k]; k++)
            if(cnt[k] >= 2) printf("rt: packed %d times: src %p (%s) %dx%d\n", cnt[k], who[k], b == dec_out ? "decoded" : "raw", tws[k], hs[k]);
      }
      if(pk && pack6((u32*)pk, rowb, b, tw, h) >= 64) { FreeMem(pk, pbytes); pk = 0; }
      if(pk && b == dec_out && dec_src) { fc_insert(dec_src, pk, pbytes, tw, h, rowb); dec_out = 0; }
#endif
      volatile_upload = 1;
    }
  /* drop uploads this one completely covers; a captured (volatile) upload
     that this one overlaps at all is dead too: the game's VRAM allocator
     (valloc.c) only reuses space it has released */
  for(i = j = 0; i < nvram; i++)
    {
      VEnt *e = &vram[i];
      int cover = e->x >= x && e->y >= y && e->x + e->w <= x + w && e->y + e->h <= y + h;
      int overlap = e->x < x + w && x < e->x + e->w && e->y < y + h && y < e->y + e->h;
      if(cover || (overlap && (e->snap || e->cref))) { vent_free(e); continue; }
      vram[j++] = *e;
    }
  nvram = j;
  if(nvram == NVENT) { vent_free(&vram[0]); memmove(vram, vram + 1, sizeof(VEnt) * (NVENT - 1)); nvram--; }
  {
    VEnt *e;vram159_reserve(nvram+1);e=&vram[nvram];
    e->x = x; e->y = y; e->w = w; e->h = h; e->snap = 0; e->snapb = 0; e->rowb = 0; e->id = 0; e->cref = 0;
    e->sum1 = s1; e->sum2 = s2;
    e->rowmap = 0;
    if(p == vimg_src)
      { e->kind = V_IMG; e->src = b; e->rowb = vimg_rowb; }
    else if(ui140_id(b)){e->kind=V_UI140;e->id=ui140_id(b);e->src=b;rt140[5]++;}
    else if(b[0] == 'S' && b[1] == 'P' && b[2] == 'R' && b[3] == 'S')
      { e->kind = V_RAW; e->rowmap = (const u16*)(b + 4); e->src = b + 4 + 2 * h; }   /* sparse page (tools/sparse.py) */
    else if(b[0] == 'M' && b[1] == 'K' && b[2] == '3' && b[3] == 'C')
      { e->kind = V_STUB; e->id = (int)((const u32*)p)[1]; e->src = b; }
    else if(b[0] == 'P' && b[1] == '6')
      {
        /* 6-bit stage page (tools/mkp6.py): 8-byte entries, then the pages */
        int pg = (b[2] << 8) | b[3], np = (int)((const u32*)p)[1];
        const u8 *entry0 = b - 8 * pg, *after = entry0 + 8 * np;
        if(after[0] == 'T' && (after[1] == '8' || after[1] == '6') && after[2] == 'P' && after[3] == ' ')
          { t8_init(after); e->kind = V_T16; e->id = pg; e->src = after; }
        else
          {
            e->kind = V_P6; e->id = pg; e->rowb = P6_ROW_BYTES;
            e->src = entry0 + 8 * np + pg * P6_PAGE_BYTES;
          }
      }
    else if(pk)
      { e->kind = V_P6; e->src = pk; e->snap = pk; e->snapb = pbytes; e->rowb = rowb; }
    else
      {
        e->kind = V_RAW; e->src = o;
        if(!is_static(o))
          {
            u8 *sn = (u8*)AllocMem(w * 2 * h, MEMTYPE_ANY);
            if(sn) { memcpy(sn, b, w * 2 * h); e->snap = sn; e->snapb = w * 2 * h; e->src = sn; }
          }
      }
    e->stamp = ++vstamp;
  }
  nvram++;
  grid_dirty = 1;
}

/* the game's VRAM manager (valloc.c alloc_vram_mem) registers a compressed
   image here instead of decoding and uploading it every time it is placed:
   it is decoded only when a cel for it is first built */
int rt_vimg(void *img, int vx, int vy, int w, int h)
{
  const u8 *b = (const u8*)img;
  if(!b || (b[0] == 'P' && b[1] == '6') || (b[0] == 'M' && b[1] == 'K' && b[2] == '3' && b[3] == 'C')) return 0;
  vimg_src = img; vimg_rowb = w;
  vram_add((short)vx, (short)vy, (short)((w + 1) / 2), (short)h, img);
  vimg_src = 0;
  st_vimg++;
  rt44_event(5,img,w,0,0,w,h,V_IMG,0,0,0);
  return 1;
}
extern long *idcomp_ptr;
extern unsigned char *uncompress_image(unsigned char *src);
static long *img_save;
static const u8 *img_rows(VEnt *e, int *stride)
{
  if(ui140_id(e->src)){rt140[9]++;rt_fatal("native UI reached image decode");return 0;}
  img_save = idcomp_ptr;
  *stride = e->rowb;
  st_imgdec++;
  return (const u8*)uncompress_image((unsigned char*)e->src);
}
static void img_done(void) { idcomp_ptr = img_save; }

/* lookup grid over PSX VRAM (1024x512) in 64x64 cells, newest upload first */
#define GCELLS 128
#define GMAX 24
static u8 gcount[GCELLS];
static u8 glist[GCELLS][GMAX];

static void grid_build(void)
{
  int i, cx, cy;
  memset(gcount, 0, sizeof(gcount));
  for(i = nvram - 1; i >= 0; i--)
    {
      VEnt *e = &vram[i];
      int x0 = e->x >> 6, x1 = (e->x + e->w - 1) >> 6, y0 = e->y >> 6, y1 = (e->y + e->h - 1) >> 6;
      if(x0 < 0) x0 = 0;
      if(y0 < 0) y0 = 0;
      if(x1 > 15) x1 = 15;
      if(y1 > 7) y1 = 7;
      for(cy = y0; cy <= y1; cy++)
        for(cx = x0; cx <= x1; cx++)
          {
            int c = cy * 16 + cx;
            if(gcount[c] < GMAX) glist[c][gcount[c]++] = (u8)i;
          }
    }
  grid_dirty = 0;
}

#ifdef RT47_PROFILE
static VEnt *r47_base_vram_find(int px, int py)
#else
static VEnt *vram_find(int px, int py)
#endif
{
  int i, c;
  if(px < 0 || py < 0 || px >= 1024 || py >= 512) return 0;
  if(grid_dirty) grid_build();
  c = (py >> 6) * 16 + (px >> 6);
  for(i = 0; i < gcount[c]; i++)
    {
      VEnt *e = &vram[glist[c][i]];
      if(px >= e->x && px < e->x + e->w && py >= e->y && py < e->y + e->h) return e;
    }
  return 0;
}
#ifdef RT47_PROFILE
static VEnt *vram_find(int px, int py)
{
  VEnt * result; r47_enter(18); result=r47_base_vram_find(px,py); r47_leave(); return result;
}
#endif


int LoadImage(RECT *r, u_long *p)
{
  if(r && p) vram_add(r->x, r->y, r->w, r->h, p);
  return 0;
}
int StoreImage(RECT *r, u_long *p) { (void)r; (void)p; return 0; }
int MoveImage(RECT *r, int x, int y) { (void)r; (void)x; (void)y; return 0; }
int ClearImage(RECT *r, u_char rr, u_char g, u_char b) { (void)r; (void)rr; (void)g; (void)b; return 0; }

u_short GetTPage(int tp, int abr, int x, int y) { return (u_short)getTPage(tp, abr, x, y); }
u_short GetClut(int x, int y) { return (u_short)getClut(x, y); }

u_short LoadTPage(u_long *pix, int tp, int abr, int x, int y, int w, int h)
{
  int vw = tp == 0 ? (w + 3) / 4 : tp == 1 ? (w + 1) / 2 : w;
  if(pix) vram_add((short)x, (short)y, (short)vw, (short)h, pix);
  return GetTPage(tp, abr, x, y);
}
u_short LoadClut(u_long *clut, int x, int y) { LoadMk3Palette((u_short*)clut, 256, x, y); return GetClut(x, y); }

/* ------------------------------------------------------------ prim types */

#define T_FLOOR 20
#define T_FT4  1
#define T_SPRT 2
#define T_F4   3
#define T_TILE 4
#define T_BLK  5
#define T_MODE 6
#define T_LF2  7
#define DRMODE_MAGIC 0x3D0DE000u

typedef struct { u_long tag; u_char r0, g0, b0, code; } PrimHead;

static int prim_type(void *p)
{
  PrimHead *h = (PrimHead*)p;
  if((h->tag & 0xfffff000u) == DRMODE_MAGIC) return T_MODE;
  switch(h->code & 0xfc)
    {
    case 0x2c: return T_FT4;
    case 0x64: return T_SPRT;
    case 0x28: return T_F4;
    case 0x60: return T_TILE;
    case 0x40: return T_LF2;
    case 0x00: return (h->code == 0x02) ? T_BLK : 0;
    case 0xf0: return T_FLOOR;              /* rt_floor_prim */
    case 0xf4: return 21;                   /* rt_obj (T_DIRECT): own top six bits, matched with & 0xfc */
    }
  return 0;
}

void SetPolyFT4(POLY_FT4 *p) { p->code = 0x2c; p->r0 = p->g0 = p->b0 = 0x80; }
void SetSprt(SPRT *p)        { p->code = 0x64; p->r0 = p->g0 = p->b0 = 0x80; }
void SetPolyF4(POLY_F4 *p)   { p->code = 0x28; }
void SetTile(TILE *p)        { p->code = 0x60; }
void SetLineF2(LINE_F2 *p)   { p->code = 0x40; }
void SetBlockFill(BLK_FILL *p) { p->code = 0x02; }
void SetSemiTrans(void *p, int abe)
{
  PrimHead *h = (PrimHead*)p;
  if(abe) h->code |= 2; else h->code &= ~2;
}
void SetShadeTex(void *p, int tge)
{
  PrimHead *h = (PrimHead*)p;
  if(tge) h->code |= 1; else h->code &= ~1;
}
void SetDrawMode(DR_MODE *p, int dfe, int dtd, int tpage, RECT *tw)
{
  (void)dfe; (void)dtd; (void)tw;
  p->tag = DRMODE_MAGIC;
  p->code[0] = (u_long)tpage;
  p->code[1] = 0;
}

/* ------------------------------------------------------------ OT capture */

typedef struct { u_long *ot; void *p;
#ifdef RT163_NATIVE_SUBMIT
  CCB *tail; u32 link; /* low 16: next segment; high 16: CEL count */
#endif
} QEnt;
#ifdef RT43_LEGACY_LISTS
#define NQ 640
#define NNAT 128
#else
#ifdef RT214_QTAB
#define NQ 96   /* v215: pools of 32, 32, 16, 16 (one per ordering table; v214: 48, 48); a table held 15 at most (finishers included) */
#else
#define NQ 256   /* v206: 64 entries at most measured in every arena, finishers included (was 768; saves 8 KB) */
#endif
#define NNAT 0
#endif
static QEnt q[NQ];
static int nq;
/* The control keeps separate sequence-numbered primitive and native queues.
   The native path appends both types to q[] in submission order and marks
   CCB pointers with bit zero, so ordering needs no cross-queue merge. */
#ifdef RT43_LEGACY_LISTS
static u32 qseq[NQ], seqc;
static CCB *ncel[NNAT];
static u_long *nott[NNAT];
static u32 nseq[NNAT];
#endif
static int nn;

typedef struct { u_long *base; int n;
#ifdef RT214_QTAB
  int pool;   /* v214: the queue pool of its entries */
#endif
} OTab;
static OTab otabs[4];
static int notabs;

/* PSX ordering tables, natively: AddPrim appends to q[] (so q[] is in
   the order prims were added); the prim's tag word (which the PSX itself
   uses for the link) records its q[] index, so a prim added again (one
   persistent prim is, every frame) retires its old entry without a search.
   DrawOTag buckets q[] by table slot, newest first within a slot (what
   AddPrim's prepend does on the PSX), and walks the slots in order: no
   sorting, no hashing. */
static int nobjc_frame;           /* object cels queued since the table was cleared (more than NOBJC: primitive path) */
#ifdef RT45_NATIVE_HUD
static void hud45_clear(u_long *,int);
#ifdef RT156_POOLS
static void hud156_collect(void);
#endif
#endif
#ifdef RT47_PERSISTENT_HUD
static void hud47_clear(u_long *,int);
#endif
#ifdef RT48_NATIVE_COMBO
static void combo48_clear(u_long *,int);
#endif
#ifdef RT52_STATIC_ANNOUNCE
static void announce52_clear(u_long *,int);
#endif
#ifdef RT56_FIXED_FLOOR
static void floor56_clear(u_long *,int);
#ifdef RT60_NATIVE
static void toasty60_clear(u_long *,int);
#endif
#endif
#ifdef RT210_BLOOD
#define BLOOD39_POOL 32   /* v210: the fallback pool; most drops use the per-list pools in rt_blood54.inc */
#else
#define BLOOD39_POOL 64
#endif
static u_long *blood39_owner[BLOOD39_POOL];
static int blood39_cursor;
#ifdef RT54_NATIVE_BLOOD
static void blood54_clear(u_long *,int);
#ifdef RT210_BLOOD
static void blood210_clear(u_long *,int);
#endif
#endif
#ifdef RT44_NATIVE_EFFECTS
#define FX44_POOL 8
static u_long *fx44_owner[FX44_POOL];
static int fx44_cursor;
#endif
int rt_skip_prims;              /* the game skips this tick's display: build no prims (mkobj.c, mkinit.c) */
static u8 qgen8 = 1;
#define QMARK(i) ((u32)qgen8 << 16 | (u32)(i))

#ifdef RT163_NATIVE_SUBMIT
#ifdef RT214_QTAB
#include "rt_submit214.inc"
#else
#include "rt_submit163.inc"
#endif
static void submit163_floor(u_long *,u_long *);
#endif

#ifdef RT47_PROFILE
static void r47_base_AddPrim(void *ot, void *p)
#else
void AddPrim(void *ot, void *p)
#endif
{
#ifdef RT43_LEGACY_LISTS
  u32 *tag = (u32*)p, t = *tag & 0xffffff;
#else
  u32 *tag = (u32)p & 1 ? 0 : (u32*)p;
  u32 t = tag ? *tag & 0xffffff : 0;
#endif
#ifdef RT163_NATIVE_SUBMIT
  if(!tag) { submit163_cel((u_long*)ot,(CCB*)((u32)p & ~1u)); return; }
  submit163_prim((u_long*)ot,p,t);
#else
  int i = (int)(t & 0xffff);
  rt43_stats[1]++;
  if(tag && (t >> 16) == qgen8 && i < nq && q[i].p == p) q[i].p = 0;   /* re-added: retire the old entry */
  if(nq == NQ)
    {
      /* full: squeeze out retired entries (prims re-added to a table that
         is not cleared every frame leave them behind) */
      int j;
      rt43_stats[9]++;
      if(++qgen8 == 0) qgen8 = 1;
      for(i = j = 0; i < nq; i++)
        if(q[i].p)
          {
            q[j] = q[i];
#ifdef RT43_LEGACY_LISTS
            qseq[j] = qseq[i];
#endif
            if(!((u32)q[j].p & 1))
              { u32 *tg = (u32*)q[j].p; if((*tg & 0xfffff000u) != DRMODE_MAGIC) *tg = (*tg & 0xff000000) | QMARK(j); }
            j++;
          }
      nq = j;
      { static int nsq; if(nsq++ < 4) printf("rt: prim queue compacted to %d\n", nq); }
      if(nq == NQ) { rt43_stats[10]++; return; }
    }
  q[nq].ot = (u_long*)ot; q[nq].p = p;
#ifdef RT43_LEGACY_LISTS
  qseq[nq] = ++seqc;
#else
  if(!tag) nn++;
#endif
  /* mode prims keep their tag: it identifies them (SetDrawMode) */
  if(tag && (*tag & 0xfffff000u) != DRMODE_MAGIC) *tag = (*tag & 0xff000000) | QMARK(nq);
  nq++;
#endif
}
#ifdef RT47_PROFILE
void AddPrim(void *ot, void *p)
{
  r47_enter(7); r47_base_AddPrim(ot,p); r47_leave();
}
#endif


#ifdef RT156_POOLS
int rt156_pending_prim(const void *base,unsigned long bytes)
{
  int i;u32 lo=(u32)base,hi=lo+bytes;
#ifdef RT214_QTAB
  Q214_EACH(i){u32 p=(u32)q[i].p;if(p>=lo && p<hi)return 1;}
#else
  for(i=0;i<nq;i++){u32 p=(u32)q[i].p;if(p>=lo && p<hi)return 1;}
#endif
  return 0;
}
#endif
#ifdef RT47_PROFILE
static void r47_base_ClearOTag(u_long *ot, int n)
#else
void ClearOTag(u_long *ot, int n)
#endif
{
  int i, j;
#ifdef RT56_FIXED_FLOOR
  floor56_clear(ot,n);
#endif
#ifdef RT45_NATIVE_HUD
  hud45_clear(ot,n);
#ifdef RT60_NATIVE
  toasty60_clear(ot,n);
#endif
#endif
#ifdef RT47_PERSISTENT_HUD
  hud47_clear(ot,n);
#endif
#ifdef RT48_NATIVE_COMBO
  combo48_clear(ot,n);
#endif
#ifdef RT52_STATIC_ANNOUNCE
  announce52_clear(ot,n);
#endif
  rt43_stats[2]++;
#ifdef RT44_NATIVE_EFFECTS
  for(i=0;i<FX44_POOL;i++)
    if((u32)fx44_owner[i]-(u32)ot<(u32)n*sizeof(*ot)) fx44_owner[i]=0;
#endif
  /* A second ordering table may still reference the other pool entries. */
#ifdef RT54_NATIVE_BLOOD
  blood54_clear(ot,n);
#ifdef RT210_BLOOD
  blood210_clear(ot,n);
#endif
#else
  for(i = 0; i < BLOOD39_POOL; ++i)
    if((u32)blood39_owner[i] - (u32)ot < (u32)n * sizeof(*ot))
      blood39_owner[i] = 0;
#endif
  st_lists++;
  nobjc_frame = 0;   /* a new display list (the last one may not have been drawn: a skipped tick) */
#ifdef RT43_LEGACY_LISTS
  for(i = j = 0; i < nn; i++)
    if(!(nott[i] >= ot && nott[i] < ot + n)) { ncel[j] = ncel[i]; nott[j] = nott[i]; nseq[j] = nseq[i]; j++; }
  nn = j;
#else
  nn = 0;
#endif
  for(i = 0; i < notabs; i++) if(otabs[i].base == ot) break;
  if(i == notabs && notabs < 4) { otabs[notabs].base = ot; otabs[notabs].n = n; notabs++;
#ifdef RT214_QTAB
    q214_register(&otabs[notabs-1]);
#endif
  }
  if(++qgen8 == 0) qgen8 = 1;
#ifdef RT163_NATIVE_SUBMIT
  submit163_clear(ot,n);
#else
  for(i = j = 0; i < nq; i++)
    if(q[i].p && !(q[i].ot >= ot && q[i].ot < ot + n))
      {
        q[j] = q[i];
#ifdef RT43_LEGACY_LISTS
        qseq[j] = qseq[i];
#else
        if((u32)q[j].p & 1) nn++;
#endif
        if(!((u32)q[j].p & 1))
          { u32 *tag = (u32*)q[j].p; if((*tag & 0xfffff000u) != DRMODE_MAGIC) *tag = (*tag & 0xff000000) | QMARK(j); }
        j++;
      }
  nq = j;
#endif
#ifdef RT156_POOLS
  {extern void rt156_legacy_clear(u_long *,int);rt156_legacy_clear(ot,n);hud156_collect();}
#endif
}
#ifdef RT47_PROFILE
void ClearOTag(u_long *ot, int n)
{
  r47_enter(8); r47_base_ClearOTag(ot,n); r47_leave();
}
#endif


/* ------------------------------------------------------------ cel cache */

typedef struct {
  const u8 *src; short lu, lv, w, h; u_short clut; u32 cver; u8 semi; u32 vst; u32 chash;
  CCB *ccb; u32 used; int bytes;
} CEnt;
#define NCC 64
static CEnt cc[NCC];
static int cache_bytes;
#define CACHE_BUDGET (128 * 1024)   /* 16-bit cels (most images are 8-bit coded cels now); keeps memory free for the rest */

static int stat_miss, stat_missbytes, stat_fail, stat_same;

static u32 region_hash(const u8 *src, int stride, int lu, int lv, int w, int h)
{
  u32 hsh = 2166136261u; int y, x;
  for(y = 0; y < h; y++)
    {
      const u8 *r = src + (lv + y) * stride + lu;
      if(!((u32)r & 3))
        {
          const u32 *wr = (const u32*)r;
          for(x = 0; x + 4 <= w; x += 4) hsh = ((hsh << 5) | (hsh >> 27)) + *wr++;
        }
      else x = 0;
      for(; x < w; x++) hsh = ((hsh << 5) | (hsh >> 27)) + r[x];
    }
  return hsh;
}

/* lookup hash: key -> chain of cc indices */
#define CH 512
static short chead[CH] = { -1 };
static short cnext[NCC];
static int chash_init;
static int ckey(const u8 *src, int lu, int lv, int w, int h, u_short clut, u32 cver, int semi)
{
  u32 k = (u32)src ^ (u32)(lu * 73856093) ^ (u32)(lv * 19349663) ^ (u32)(w << 20) ^ (u32)(h << 10) ^ ((u32)clut << 7) ^ (cver * 83492791u) ^ (u32)semi;
  k ^= k >> 15; k *= 2246822519u; k ^= k >> 13;
  return (int)(k & (CH - 1));
}
static void ch_init(void) { int i; for(i = 0; i < CH; i++) chead[i] = -1; chash_init = 1; }
static void cc_unlink(int i)
{
  CEnt *k = &cc[i];
  int b = ckey(k->src, k->lu, k->lv, k->w, k->h, k->clut, k->cver ^ k->vst, k->semi);
  short *pp = &chead[b];
  while(*pp >= 0 && *pp != i) pp = &cnext[*pp];
  if(*pp == i) *pp = cnext[i];
}
static void cc_free(int i)
{
  CEnt *k = &cc[i];
  cc_unlink(i);
  DeleteCel(k->ccb); cache_bytes -= k->bytes; k->ccb = 0;
}
static int evict_one(void)
{
  int i, old = -1; u32 best = 0xffffffffu;
  for(i = 0; i < NCC; i++)
    if(cc[i].ccb && cc[i].used < frame_no && cc[i].used < best) { best = cc[i].used; old = i; }
  if(old < 0) return 0;
  cc_free(old);
  return 1;
}
static void cache_evict(int need)
{
  while(cache_bytes + need > CACHE_BUDGET)
    {
      int i, old = -1; u32 best = 0xffffffffu;
      for(i = 0; i < NCC; i++)
        if(cc[i].ccb && cc[i].used < frame_no && cc[i].used < best) { best = cc[i].used; old = i; }
      if(old < 0) return;
      cc_free(old);
    }
}


/* 1 while a cel is fetched for an object queued now and drawn at the next
   draw: entries are stamped for that draw, so it cannot evict them */
static u32 cc_ahead;
static CCB *raw_cel(VEnt *e, int lu, int lv, int w, int h, u_short clutid, int semi);
static const u8 *img_rows(VEnt *e, int *stride);
static void img_done(void);
/* raw_cel for a decoded-on-demand image too (16-bit path: scaled, too many colours) */
static CCB *raw_cel_any(VEnt *e, int lu, int lv, int w, int h, u_short clutid, int semi)
{
  return raw_cel(e, lu, lv, w, h, clutid, semi);   /* placed images decode inside raw_cel, on a miss only */
}
static CCB *raw_cel(VEnt *e, int lu, int lv, int w, int h, u_short clutid, int semi)
{
  Clut *cl = find_clut(clutid);
  int i, slot = -1, x, y, stride = e->w * 2, bpr;
  u32 vst = e->kind == V_IMG ? (0x80000000u | (u32)e->src) : e->stamp;   /* a placed image: the image is the key */
  u32 cver = cl ? cl->ver : 0;
  CCB *c; u16 *row; const u8 *s; int skip_conv = 0, reused = 0;
  u32 audit_start=0;

#ifdef RT201_TEXT_PROBE
  if(ui140_id(e->src))rt_debug("ui%d u%d v%d %dx%d cl%x",ui140_id(e->src),lu,lv,w,h,clutid);
#endif
  if(ui140_id(e->src)){rt140[9]++;rt_fatal("native UI reached raw renderer");return 0;}
  if(w <= 0 || h <= 0 || w > 1024 || h > 512) return 0;
#ifdef RT57_AUDIT
  rt57_event(RT57_RAW16,e->src,stride,lu,lv,w,h,(int)rt57_raw_reason|(semi?0x100:0),clutid);
  rt57_raw_reason=1;
#endif
  if(!chash_init) ch_init();
  /* the upload stamp is part of the key: a re-upload (the floor, every
     frame) means new VRAM contents */
  for(i = chead[ckey(e->src, lu, lv, w, h, clutid, cver ^ vst, semi)]; i >= 0; i = cnext[i])
    {
      CEnt *k = &cc[i];
      if(k->src == e->src && k->lu == lu && k->lv == lv && k->w == w && k->h == h &&
         k->clut == clutid && k->cver == cver && k->vst == vst && k->semi == semi)
        { k->used = frame_no + cc_ahead; return k->ccb; }
    }
  audit_start=rt44_clock();
  /* same region seen before with other contents (re-upload) or palette
     version: convert into that cel in place, no reallocation */
  for(i = 0; i < NCC; i++)
      {
        CEnt *k = &cc[i];
        if(k->ccb && k->src == e->src && k->lu == lu && k->lv == lv && k->w == w && k->h == h &&
           k->clut == clutid && k->semi == semi && k->used < frame_no)
        {
          CCB *keep = k->ccb;
          u32 hsh = ~k->chash;      /* static sources only: a new stamp means new texels */
          cc_unlink(i);
          slot = i; c = keep; reused = 1;
          cache_bytes -= k->bytes;
          if(k->cver == cver && k->chash == hsh) { skip_conv = 1; stat_same++; }   /* re-upload of identical texels */
          k->chash = hsh;
          goto convert;
        }
      }
  for(i = 0; i < NCC; i++) if(!cc[i].ccb) { slot = i; break; }
  cache_evict(w * h * 2 + 64);
  if(slot < 0)
    {
      u32 best = 0xffffffffu;
      for(i = 0; i < NCC; i++) if(cc[i].used < frame_no && cc[i].used < best) { best = cc[i].used; slot = i; }
      if(slot < 0) { stat_fail++; rt44_event(3,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | 0x400,clutid,audit_start,0); return 0; }
      cc_free(slot);
    }
  c = CreateCel(w, h, 16, CREATECEL_UNCODED, NULL);
  while(!c && evict_one()) c = CreateCel(w, h, 16, CREATECEL_UNCODED, NULL);   /* out of memory: drop LRU */
  if(!c) { stat_miss++; stat_fail++; rt44_event(3,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | 0x400,clutid,audit_start,0); return 0; }
convert:
  bpr = GetCelBytesPerRow(c);
  if(!skip_conv) { stat_miss++; stat_missbytes += w * h * 2; }
  if(!skip_conv)
  {
    static u32 lut[256];
    for(i = 0; i < 256; i++)
      {
        u16 pc = cl ? CLUT_C(cl, i) : (u16)(i ? 0x7fff : 0), o;
        if(pc == 0) o = 0;                               /* PSX: 0x0000 texel is transparent */
        else
          {
            o = psx2rgb(pc);
            if((o & 0x7fff) == 0) o |= 1;                  /* opaque black */
            if(!semi) o &= 0x7fff;                         /* P bit = STP only when semi-trans */
          }
        lut[i] = o;
      }
    {
      const u8 *rows = e->src;
      if(e->kind == V_IMG) { rows = img_rows(e, &stride); if(!rows) { img_done(); rows = 0; } }
      if(rows)
        for(y = 0; y < h; y++)
          rt_conv8to16((u32*)((u8*)c->ccb_SourcePtr + y * bpr), VROW(e->kind == V_IMG ? 0 : e->rowmap, rows, lv + y, stride) + lu, w, lut);
      if(e->kind == V_IMG && rows) img_done();
    }
  }
  c->ccb_Flags |= CCB_LAST | CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_ACE | CCB_ACW | CCB_ACCW | CCB_YOXY;
  c->ccb_Flags &= ~CCB_BGND;
  c->ccb_NextPtr = 0;
  cc[slot].src = e->src; cc[slot].lu = (short)lu; cc[slot].lv = (short)lv; cc[slot].w = (short)w; cc[slot].h = (short)h;
  cc[slot].clut = clutid; cc[slot].cver = cver; cc[slot].semi = (u8)semi;
  cc[slot].ccb = c; cc[slot].used = frame_no + cc_ahead; cc[slot].bytes = bpr * h + 64;
  cache_bytes += cc[slot].bytes;
  cc[slot].vst = vst;
  if(!skip_conv && !reused) cc[slot].chash = 0;
  { int b = ckey(e->src, lu, lv, w, h, clutid, cver ^ vst, semi); cnext[slot] = chead[b]; chead[b] = (short)slot; }
  rt44_event(3,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | (skip_conv ? 0x800 : 0),clutid,audit_start,skip_conv ? 0 : (u32)w*h*2);
  return c;
}

/* ------------------------------------------------------------ drawing */

extern void rt_conv8to16(u32 *dst, const u8 *src, int n, const u32 *lut);
extern int rt_draw_stub(int id, u_short clutid, int x0, int y0, int x1, int y1, int x2, int y2,
                        int sw, int sh, int semi, Item bitmap);

/* cels are drawn in batches: each draw gets a copy of the cached CCB from a
   per-frame pool, linked into one list for a single DrawCels call */
#define POOLN 160
/* Fixed addresses within retained 16-node blocks preserve queued CCBs.
   The original 160-command capacity and flush boundary remain unchanged. */
#define POOL159_BLOCK 16
static CCB *pool159[POOLN/POOL159_BLOCK];
static CCB *pool159_at(int index)
{
  int block=index/POOL159_BLOCK;
  if(!pool159[block]){pool159[block]=(CCB*)rt156_alloc(POOL159_BLOCK*sizeof(CCB));rt159[5]++;}
#ifdef RT156_CHECK
  if((u32)(index+1)>rt159[6])rt159[6]=index+1;
#endif
  return pool159[block]+(index&(POOL159_BLOCK-1));
}
static int npool, nbatch;
static CCB *bfirst, *blast;
#include "rt_coded143.inc"
/* before anything is drawn into the current buffer */
static void before_draw(void)
{
#if NSCR == 3
  if(clear_queued && scr_clear == sc.sc_curScreen) { RT211_W(4,clear_io) M_WAIT_BEGIN WaitIO(clear_io); clear_queued = 0; M_WAIT_END RT211_E(4) }
#ifdef RT196_BGLOCK
  if(clear2_queued && scr_clear == sc.sc_curScreen) { RT211_W(5,clear2_io) M_WAIT_BEGIN WaitIO(clear2_io); clear2_queued = 0; M_WAIT_END RT211_E(5) }
#endif
#else
  if(flip_pending) { M_WAIT_BEGIN st_flipwait++; WaitIO(flip_io); M_WAIT_END flip_pending = 0; want_sport = want_bgcopy = 0; }
  if(clear_queued) { M_WAIT_BEGIN WaitIO(clear_io); clear_queued = 0; M_WAIT_END }
#endif
}

#ifdef RT47_PROFILE
static void r47_base_cel_flush(void)
#else
static void cel_flush(void)
#endif
{
#ifdef RT214_BBOX
  int bb214f=(bb214_mark(0x50000000u|(u32)((u32)bfirst&0xffffff)),0);
#endif
#ifdef RT143_CHECK
  if(bfirst)coded143_check(bfirst);
#endif
#ifdef RT205_DIAG
  static int rt205_draws;int dk=bfirst?++rt205_draws:0;
  if(dk && dk<=3)rt_debug("draw %d: wait buffer",dk);
#endif
  if(bfirst) before_draw();
#ifdef RT205_DIAG
  if(dk && dk<=3){
    /* walk the list: every pointer must be in DRAM (0-2 MB) or VRAM (2-3 MB) */
    CCB *c;int n=0,bad=0;u32 why=0;blast->ccb_Flags|=CCB_LAST;c=bfirst;
    while(c && n<4000){
      u32 f=c->ccb_Flags,sp=(u32)c->ccb_SourcePtr,pp=(u32)c->ccb_PLUTPtr;n++;
      if(!(f&CCB_SPABS)||sp>=0x300000||((f&CCB_LDPLUT)&&(!(f&CCB_PPABS)||pp>=0x300000))){if(!bad)why=f;bad++;}
      if(f&CCB_LAST)break;
      if(!(f&CCB_NPABS)||(u32)c->ccb_NextPtr>=0x300000||!c->ccb_NextPtr){bad+=1000;break;}
      c=(CCB*)c->ccb_NextPtr;
    }
    rt_debug("draw %d: %d cels, bad %d flags %x",dk,n,bad,(int)why);
  }
#endif
  if(bfirst) { M_CEL_BEGIN blast->ccb_Flags |= CCB_LAST; DrawCels(cur_bitmap, bfirst); st_drawcels++; M_CEL_END }
#ifdef RT205_DIAG
  if(dk && dk<=3)rt_debug("draw %d: done",dk);
#endif
  bfirst = blast = 0; nbatch = 0;
}
#ifdef RT47_PROFILE
static void cel_flush(void)
{
  r47_enter(16); r47_base_cel_flush(); r47_leave();
}
#endif


/* a pool CCB with the given fields, linked into the batch (callers set the
   position with place_ccb): no prototype copy */
static CCB *cel_new(u32 flags, void *src, void *plut, u32 pre0, u32 pre1, u32 pixc)
{
  CCB *d;
  if(npool == POOLN) { cel_flush(); npool = 0; }
  d = pool159_at(npool++);
  d->ccb_Flags = flags; d->ccb_NextPtr = 0;
  d->ccb_SourcePtr = (CelData*)src; d->ccb_PLUTPtr = plut;
  d->ccb_PRE0 = pre0; d->ccb_PRE1 = pre1; d->ccb_PIXC = pixc;
  if(blast) blast->ccb_NextPtr = d; else bfirst = d;
  blast = d;
#ifdef RT_FPS
  m_cels++;
#endif
  return d;
}

static CCB *cel_emit(const CCB *proto)
{
  CCB *d;
  if(npool == POOLN) { cel_flush(); npool = 0; }
  d = pool159_at(npool++);
  { const u32 *a = (const u32*)proto; u32 *b = (u32*)d; int k; for(k = 0; k < (int)(sizeof(CCB) / 4); k++) b[k] = a[k]; }
  d->ccb_Flags &= ~CCB_LAST;
  d->ccb_NextPtr = 0;
  if(blast) blast->ccb_NextPtr = d; else bfirst = d;
  blast = d;
#ifdef RT_FPS
  m_cels++;
#endif
  return d;
}

static void place_ccb(CCB *c, int x0, int y0, int x1, int y1, int x2, int y2, int sw, int sh);

/* ---- 6-bit pages: two coded cels per primitive.  The texel's top bit
   (group: palette entries 0-31 or 32-63) is the cel P bit; each pass draws
   its own group through its PLUT and lets the other group's texels keep the
   frame buffer (PIXC half with 1S = CFBD). */
#define PIXC_NORMAL 0x1F00u
#define PIXC_KEEPFB 0x9F00u                 /* 1S = current frame buffer, x8/8 */
#define PIXC_AVG    0x0F81u                 /* source/2 + frame buffer/2 */
typedef struct { u_short clut; u32 cver; u32 used; u16 plut[64]; } PlutEnt;
#define NPLUT 8
static PlutEnt pluts[NPLUT];

static u16 *get_plut(u_short clutid)
{
  static PlutEnt *last;
  Clut *cl = find_clut(clutid);
  u32 cver = cl ? cl->ver : 0;
  int i, slot = -1; u32 best = 0xffffffffu;
  if(last && last->clut == clutid && last->cver == cver && last->used) { last->used = frame_no; return last->plut; }
  for(i = 0; i < NPLUT; i++)
    {
      if(pluts[i].used && pluts[i].clut == clutid && pluts[i].cver == cver) { pluts[i].used = frame_no; last = &pluts[i]; return pluts[i].plut; }
      if(pluts[i].used < best) { best = pluts[i].used; slot = i; }
    }
  if(best == frame_no) cel_flush();                /* every slot is pending in this batch */
  pluts[slot].clut = clutid; pluts[slot].cver = cver; pluts[slot].used = frame_no; last = &pluts[slot];
  for(i = 0; i < 64; i++)
    {
      u16 pc = cl ? (i < cl->n ? CLUT_C(cl, i) : 0) : (u16)(i ? 0x7fff : 0), o;
      if(pc == 0) o = 0;                               /* PSX 0x0000: transparent */
      else { o = psx2rgb(pc) & 0x7fff; if(!o) o = 1; } /* opaque black */
      pluts[slot].plut[i] = o;
    }
  return pluts[slot].plut;
}

static void draw_p6(VEnt *e, u_short clutid, int lu, int lv, int sw, int sh,
                    int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  static CCB proto;
  u16 *pl = get_plut(clutid);
  CCB *c;
  int pass;
  proto.ccb_Flags = CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP |
                    CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE;
  proto.ccb_SourcePtr = (CelData*)(e->src + lv * e->rowb + (lu >> 4) * 12);
  proto.ccb_PRE0 = ((u32)(lu & 15) << 24) | ((u32)(sh - 1) << 6) | PRE0_BPP_6;
  proto.ccb_PRE1 = ((u32)(e->rowb / 4 - 2) << 24) | (u32)((lu & 15) + sw - 1) | PRE1_TLLSB_PDC0;
  px_p6 += sw * sh;
  for(pass = 0; pass < 2; pass++)
    {
      u32 draw = semi ? PIXC_AVG : PIXC_NORMAL;
      c = cel_emit(&proto);
      c->ccb_PLUTPtr = pl + pass * 32;
      c->ccb_PIXC = pass == 0 ? ((PIXC_KEEPFB << 16) | draw) : ((draw << 16) | PIXC_KEEPFB);
      place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
    }
}

/* ---- native floor: the floor image as 6-bit texels (rows of 960, packed
   back to back), drawn line by line from the columns floor_code_setup()
   computes (mkobj.c) instead of copying them into VRAM every tick */
static u8 *flr6; static int flr6_bytes;
static const u8 *flr_src; static int flr_rowt, flr_texels;
static int flr_t[256], flr_n;
static int flr_base, flr_lin; static long flr_oc0, flr_dx;   /* the floor's line scroll is a shear: one cel (draw_floor) */
typedef struct { u_long tag; u8 r0, g0, b0, code; u_short clut; short y0, h; int base,n; long oc,dx; } FloorPrim;
static FloorPrim flr_prim;
/* magic; setup/draw/CEL/row totals, peak CELs, checks/failures, snapshot assertions,
   draw time/worst, clamped rows, scroll min/max, dx min/max, last oc/dx/base/y/h,
   last CELs, source row width/height, variant, peak source width, sheared/grouped/
   single-row CELs, peak row run, snapshot releases, sweep phase mask */
volatile u32 rt56_floor[32]={0x56353646,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT56_FIXED_FLOOR
static FloorPrim floor56_prim[2];
static u_long *floor56_owner[2];
static void floor56_clear(u_long *ot,int n)
{
  int i;for(i=0;i<2;i++)if(floor56_owner[i] && (u32)floor56_owner[i]-(u32)ot<(u32)n*sizeof(*ot))
    {floor56_owner[i]=0;rt56_floor[30]++;}
}
#endif
static int floor_bottom(void *p)
{
#ifdef RT56_SWEEP
  return -999; /* synthetic clipping tests require an ordinary full clear */
#else
#ifdef RT56_FIXED_FLOOR
  int i;for(i=0;i<2;i++)if(p==&floor56_prim[i])return floor56_prim[i].y0+(floor56_prim[i].h<floor56_prim[i].n?floor56_prim[i].h:floor56_prim[i].n);
#endif
  return p==&flr_prim?flr_prim.y0+flr_n:-999;
#endif
}
#ifdef RT196_MEASURE
volatile u32 rt196[16]={0x4d313936,0,0,0x7fffffff,0x80000000u,0,999,0};
#endif
static int flr_top = 999;            /* first screen row the floor covers this frame (opaque to the bottom) */

void rt_floor_source(u8 *src, int rowt, int rows)
{
  if(flr6) { FreeMem(flr6, flr6_bytes); flr6 = 0; }
  flr_src = 0; flr_n = 0;
  if(rowt & 15) return;
#ifdef RT122_GRAVE
#if defined(RT168_BRIDGE) || defined(RT170_SOUL) || defined(RT172_TOWER) || defined(RT172_KNOCK) || defined(RT176_BELL) || defined(RT179_BANK) || defined(RT179_ROOF) || defined(RT182_SUBWAY) || defined(RT182_STREET) || defined(RT193_TEMPLE) || defined(RT198_PIT) || defined(RT199_PORTAL) || defined(RT245_KAHN)
  if(rowt!=STAGE168_FLOOR_W || rows!=STAGE168_FLOOR_H){rt_debug("floor %d x %d",rowt,rows);rt_fatal("stage floor source mismatch");}
#else
  if(rowt!=960 || rows!=48)rt_fatal("Graveyard floor source mismatch");
#endif
  rt122[4]=rowt;rt122[5]=rows;
#endif
  flr_src = src; flr_rowt = rowt; flr_texels = rowt * rows;
  rt56_floor[22]=(u32)rowt;rt56_floor[23]=(u32)rows;
  printf("rt: floor source %p %d x %d\n", src, rowt, rows);
}

/* the 8-bit floor of the stage file when it matches, else 6-bit rows
   packed from the game's floor image (once) */
static const T8Floor *floor8(void)
{
  int i;
  for(i = 0; i < t8_nfloor; i++)
    if(t8_floor[i].rowt == flr_rowt && t8_floor[i].rowt * t8_floor[i].rows == flr_texels) return &t8_floor[i];
  return 0;
}
static int floor6(void)
{
  int groups = (flr_texels + 15) >> 4;
  if(flr6) return 1;
  flr6_bytes = groups * 12;
  flr6 = (u8*)AllocMem(flr6_bytes, MEMTYPE_ANY);
  if(!flr6) return 0;
  st_floor6++;
  if(rt_pack6((u32*)flr6, flr_src, flr_texels >> 4) >= 64) { printf("rt: floor texels >= 64\n"); FreeMem(flr6, flr6_bytes); flr6 = 0; flr_src = 0; return 0; }
  printf("rt: native floor %d texels (%d bytes)\n", flr_texels, flr6_bytes);
  return 1;
}

#ifdef RT47_PROFILE
static int r47_base_rt_floor_setup(u8 *sag, long oc, long dx, int lines)
#else
int rt_floor_setup(u8 *sag, long oc, long dx, int lines)
#endif
{
  int i, base;
  if(!flr_src || sag < flr_src || sag >= flr_src + flr_texels || lines > 256) return 0;
  base = sag - flr_src;
  flr_base = base; flr_oc0 = oc; flr_dx = dx; flr_lin = 1;
  S255(rt56_floor[1]++);
#ifndef RT56_FIXED_FLOOR
  for(i = 0; i < lines; i++)
    {
      int t = base + i * flr_rowt - (int)(oc >> 16);
      /* past the image's edge (far scroll): the PSX copies whatever lies
         beyond; the nearest row of the image is drawn instead */
      if(t < 0) { t = 0; flr_lin = 0; }
      else if(t + 320 > flr_texels) { t = flr_texels - 320; flr_lin = 0; }
      flr_t[i] = t;
      oc += dx;
    }
#endif
  flr_n = lines;
  return 1;
}
#ifdef RT47_PROFILE
int rt_floor_setup(u8 *sag, long oc, long dx, int lines)
{
  int result; r47_enter(5); result=r47_base_rt_floor_setup(sag,oc,dx,lines); r47_leave(); return result;
}
#endif


#ifdef RT47_PROFILE
static void *r47_base_rt_floor_prim(u_short clut, short y0, short h,u_long *ot)
#else
void *rt_floor_prim(u_short clut, short y0, short h,u_long *ot)
#endif
{
  if(!flr_src || !flr_n) return 0;
#ifdef RT56_FIXED_FLOOR
  {
    int i;FloorPrim *f;
    for(i=0;i<2;i++)if(floor56_owner[i]==ot)break;
    if(i==2)for(i=0;i<2;i++)if(!floor56_owner[i])break;
    if(i==2){rt56_floor[7]++;return 0;}
    f=&floor56_prim[i];floor56_owner[i]=ot;
    f->code=0xf0;f->clut=clut;f->y0=y0;f->h=h;f->base=flr_base;f->n=flr_n;f->oc=flr_oc0;f->dx=flr_dx;
    return f;
  }
#endif
  flr_prim.code = 0xf0; flr_prim.clut = clut; flr_prim.y0 = y0; flr_prim.h = h;
  return &flr_prim;
}
#ifdef RT47_PROFILE
void *rt_floor_prim(u_short clut, short y0, short h,u_long *ot)
{
  void * result; r47_enter(17); result=r47_base_rt_floor_prim(clut,y0,h,ot); r47_leave(); return result;
}
#endif


#ifdef RT56_FIXED_FLOOR
#if defined(RT215_ALSC) && defined(RT206_FPSCLOCK)
/* v215 test discs: the scenery's line super clipping can be switched while paused (A); everything
   else keeps it on. Release builds use the constant. */
u32 rt215_alsc=CCB_ALSC;
#define RT215_SCENE(f) (((f)&~CCB_ALSC)|rt215_alsc)
#define RT215_FLOOR_ALSC rt215_alsc
#elif defined(RT215_ALSC)
#define RT215_SCENE(f) (f)
#define RT215_FLOOR_ALSC CCB_ALSC
#else
#define RT215_SCENE(f) (f)
#define RT215_FLOOR_ALSC 0
#endif
#include "rt_floor56.inc"
#endif
#ifdef RT47_PROFILE
static void r47_base_draw_floor(FloorPrim *f)
#else
static void draw_floor(FloorPrim *f)
#endif
{
#ifdef RT56_FIXED_FLOOR
  floor56_draw(f);
#else
  VEnt e;
  const T8Floor *f8 = floor8();
  const u8 *d8 = 0;
  u16 *pl = 0;
  int i = 0, n = f->h < flr_n ? f->h : flr_n;
  if(f8)
    {
      d8 = t8_blob + (((u32)f8->o_hi << 16) | f8->o_lo);
      pl = t8_plut(T8MAX, f8->rep, f->clut);
    }
  else if(!floor6()) return;
  /* (a sheared cel per band of lines draws the same picture with fewer cels,
     but costs more cel engine time than one unsheared cel per line: not used) */
  memset(&e, 0, sizeof(e));
  e.rowb = flr_rowt * 6 / 8;
  while(i < n)
    {
      int y = f->y0 + i, run = 1, t = flr_t[i];
      while(i + run < n && flr_t[i + run] == t + run * flr_rowt) run++;
      if(y + run > 0 && y < 240)
        {
          if(d8)
            {
              /* 6-bit rows (tools/mkt8.py): 16 texels per 3 words; the cel skips
                 the texels before the line's first one */
              int fr = t / flr_rowt, fc = t - fr * flr_rowt, rb6 = flr_rowt * 6 / 8;
              CCB *c = cel_new(CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP |
                               CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE,
                               (void*)(d8 + fr * rb6 + (fc >> 4) * 12), pl,
                               ((u32)(fc & 15) << 24) | ((u32)(run - 1) << 6) | PRE0_BPP_6,
                               ((u32)(rb6 / 4 - 2) << 16) | (u32)((fc & 15) + 320 - 1) | PRE1_TLLSB_PDC0,
                               0x1F001F00u);
              /* one line per slice, unscaled */
              c->ccb_XPos = 0; c->ccb_YPos = y << 16;
              c->ccb_HDX = 1 << 20; c->ccb_HDY = 0; c->ccb_VDX = 0; c->ccb_VDY = 1 << 16;
              c->ccb_HDDX = 0; c->ccb_HDDY = 0;
              px_t16 += 320 * run;
            }
          else
            {
              e.src = flr6 + (t >> 4) * 12;
              draw_p6(&e, f->clut, t & 15, 0, 320, run, 0, y, 320, y, 0, y + run, 0);
            }
        }
      i += run;
    }
#endif
}
#ifdef RT47_PROFILE
static void draw_floor(FloorPrim *f)
{
  r47_enter(6); r47_base_draw_floor(f); r47_leave();
}
#endif


static void fill_rect(int l, int t, int r, int b, u8 r8, u8 g8, u8 b8)
{
  GrafCon gc; Rect rc;
  if(l < 0) l = 0;
  if(t < 0) t = 0;
  if(r > 320) r = 320;
  if(b > 240) b = 240;
  if(l >= r || t >= b) return;
  before_draw();
#if NSCR == 3
  if(l == 0 && t == 0 && r == 320 && b == 240)
    {
      u32 px = MakeRGB15(r8 >> 3, g8 >> 3, b8 >> 3); px |= px << 16;
#ifdef RT211_CLEARTEST
      /* v211 test: the clear drawn in magenta and never by SPORT, to see what the scenery leaves uncovered */
      r8=255;g8=0;b8=255;buffer_cleared=0;frame_cleared=0;
      goto fill211;
#endif
      frame_cleared = 1; last_clear_pix = px;
      if(buffer_cleared && px == buffer_pix) {   /* v225: was clear_pix, already the next colour when a flash starts or ends */ buffer_cleared = 0; st_sport++; return; }   /* done by SPORT */
    }
  buffer_cleared = 0;
#else
  if(l == 0 && t == 0 && r == 320 && b == 240 && !(r8 | g8 | b8))
    {
      frame_cleared = 1;
      if(buffer_cleared && st_sport_ok) { buffer_cleared = 0; st_sport++; return; }   /* done by SPORT */
    }
#endif
  if(l == 0 && t == 0 && r == 320 && b == 240 && flr_top < b) b = flr_top;   /* the floor covers the rest */
#ifdef RT211_CLEARTEST
fill211:
#endif
  if(t >= b) return;
  st_fills++; st_fillpx += (r - l) * (b - t);
  cel_flush();
  SetFGPen(&gc, MakeRGB15(r8 >> 3, g8 >> 3, b8 >> 3));
#ifdef RT_DBGFILL
  if(l == 0 && t == 0 && r == 320) SetFGPen(&gc, MakeRGB15(31, 0, 31));
#endif
  rc.rect_XLeft = l; rc.rect_YTop = t; rc.rect_XRight = r; rc.rect_YBottom = b;
#ifdef RT205_DIAG
  {static int nf;if(++nf<=4)rt_debug("fill %d: %d,%d-%d,%d bitmap %x",nf,l,t,r,b,(int)cur_bitmap);
   {Err e;M_CEL_BEGIN e=FillRect(cur_bitmap, &gc, &rc); M_CEL_END if(nf<=4)rt_debug("fill %d: result %x",nf,(int)e);}}
#else
  { M_CEL_BEGIN FillRect(cur_bitmap, &gc, &rc); M_CEL_END }
#endif
}

/* PSX semi-transparency for the STP texels: 3DO pixel P bit selects the
   second PPMP half (source/2 + framebuffer/2); the first half is opaque */
#define PIXC_STP_AVG 0x1F000F81u

static int fdiv(int num, int d)            /* common cases without a division */
{
  if(d == 1) return num;
  if(!(d & (d - 1))) { int s = 0; while((1 << s) < d) s++; return num >= 0 ? num >> s : -((-num) >> s); }
  return num / d;
}
#ifdef RT47_PROFILE
static void r47_base_place_ccb(CCB *c, int x0, int y0, int x1, int y1, int x2, int y2, int sw, int sh)
#else
static void place_ccb(CCB *c, int x0, int y0, int x1, int y1, int x2, int y2, int sw, int sh)
#endif
{
  int dx = x1 - x0, dy = y2 - y0;
  c->ccb_XPos = x0 << 16;
  c->ccb_YPos = y0 << 16;
  /* unscaled, unrotated (nearly every primitive): no division */
  c->ccb_HDX  = dx == sw ? 1 << 20 : dx == -sw ? -(1 << 20) : fdiv(dx << 20, sw);
  c->ccb_HDY  = y1 == y0 ? 0 : fdiv((y1 - y0) << 20, sw);
  c->ccb_VDX  = x2 == x0 ? 0 : fdiv((x2 - x0) << 16, sh);
  c->ccb_VDY  = dy == sh ? 1 << 16 : dy == -sh ? -(1 << 16) : fdiv(dy << 16, sh);
  c->ccb_HDDX = 0;
  c->ccb_HDDY = 0;
}
#ifdef RT47_PROFILE
static void place_ccb(CCB *c, int x0, int y0, int x1, int y1, int x2, int y2, int sw, int sh)
{
  r47_enter(15); r47_base_place_ccb(c,x0,y0,x1,y1,x2,y2,sw,sh); r47_leave();
}
#endif


static u_short cur_tpage;

/* ---- fighter frames as single-pass 8-bit coded packed cels.  A frame
   uses up to 63 of its palette's colours; the 3DO's coded cels index 32.
   The 31 kept colours are the frame's most used ones, every other colour
   goes to the nearest kept one (palette at first draw); the cel stores slot
   numbers and its palette is rebuilt from the game's live palette through
   rep[] (so fades and palette swaps still apply). */

/* one row of 6-bit texels (16 per 3 words, MSB first) -> bytes [lu, lu+sw) */
static void unpack6_row(u8 *out, const u8 *row, int lu, int sw)
{
  int g = lu >> 4, end = lu + sw, x = g << 4;
  const u8 *p = row + g * 12;
  static u8 tmp[16];
  while(x < end)
    {
      int k;
      for(k = 0; k < 4; k++)
        {
          u32 v = ((u32)p[0] << 16) | ((u32)p[1] << 8) | p[2];
          tmp[k * 4 + 0] = (u8)(v >> 18); tmp[k * 4 + 1] = (u8)((v >> 12) & 63);
          tmp[k * 4 + 2] = (u8)((v >> 6) & 63); tmp[k * 4 + 3] = (u8)(v & 63);
          p += 3;
        }
      for(k = 0; k < 16; k++, x++) if(x >= lu && x < end) out[x - lu] = tmp[k];
    }
}

static int col_dist(u16 a, u16 b)
{
  int dr = (a & 31) - (b & 31), dg = ((a >> 5) & 31) - ((b >> 5) & 31), db = ((a >> 10) & 31) - ((b >> 10) & 31);
  return dr * dr + dg * dg + db * db;
}

/* one row of slot numbers -> packed cel row (8-bit coded); o == 0: size */
static int pk8_line(u8 *o, const u8 *line, int sw)
{
  int x = 0, n = 2, words;
  while(x < sw)
    {
      int k = 1;
      if(line[x] == 0)
        {
          while(x + k < sw && k < 64 && line[x + k] == 0) k++;
          if(x + k == sw) break;                           /* trailing transparency: end of row */
          if(o) o[n] = (u8)(0x80 | (k - 1));
          n++;
        }
      else
        {
          int r = 1;
          while(x + r < sw && r < 64 && line[x + r] == line[x]) r++;
          if(r >= 3) { k = r; if(o) { o[n] = (u8)(0xC0 | (k - 1)); o[n + 1] = line[x]; } n += 2; }
          else
            {
              int j;
              while(x + k < sw && k < 64 && line[x + k] != 0 &&
                    !(x + k + 2 < sw && line[x + k] == line[x + k + 1] && line[x + k] == line[x + k + 2])) k++;
              if(o) { o[n] = (u8)(0x40 | (k - 1)); for(j = 0; j < k; j++) o[n + 1 + j] = line[x + j]; }
              n += 1 + k;
            }
        }
      x += k;
    }
  if(o) o[n] = 0;                                          /* end of row */
  n++;
  words = (n + 3) >> 2;
  if(words < 2) words = 2;
  if(o)
    {
      int j;
      for(j = n; j < words * 4; j++) o[j] = 0;
      o[0] = (u8)((words - 2) >> 8); o[1] = (u8)(words - 2);
    }
  return words * 4;
}

/* packed rows from 6-bit cel rows; out == 0: size only */
static int pk8_encode(u8 *out, const u8 *base, int rowb, int lu, int lv, int sw, int sh, const u8 *map)
{
  static u8 line[512];
  int y, x, total = 0;
  for(y = 0; y < sh; y++)
    {
      unpack6_row(line, base + (lv + y) * rowb, lu, sw);
      for(x = 0; x < sw; x++) line[x] = map[line[x]];
      total += pk8_line(out ? out + total : 0, line, sw);
    }
  return total;
}

/* packed rows from the decoder's 8-bit output (stride texels per row) */
static int pk8_encode8(u8 *out, const u8 *src, int stride, int sw, int sh, const u8 *map)
{
  static u8 line[512];
  int y, x, total = 0;
  for(y = 0; y < sh; y++)
    {
      const u8 *r = src + y * stride;
      for(x = 0; x < sw; x++) line[x] = map[r[x] & 63];
      total += pk8_line(out ? out + total : 0, line, sw);
    }
  return total;
}

/* per-frame colour map (tools/mkmap.py) of a compressed image in a
   character heap: offset, rep[32], map[64] */
extern unsigned char *rt_heaps[2];
extern char *rt_file_data(char *);
static const u8 *frame_map(const u8 *src)
{
  static const u8 *maps;
  const u8 *e;
  u32 off = 0, n;
  int h, lo, hi;
  if(!maps) maps = (const u8*)rt_file_data("KANO\\KANO.MAP");
  if(!maps) return 0;
  for(h = 0; h < 2; h++)
    if(rt_heaps[h] && src >= rt_heaps[h] && src < rt_heaps[h] + 460000) { off = (u32)(src - rt_heaps[h]); break; }
  if(h == 2) return 0;
  n = *(const u32*)maps; lo = 0; hi = (int)n - 1;
  while(lo <= hi)
    {
      int mid = (lo + hi) >> 1;
      u32 o;
      e = maps + 4 + mid * 100;
      o = *(const u32*)e;
      if(o == off) return e + 4;
      if(o < off) lo = mid + 1; else hi = mid - 1;
    }
  return 0;
}

/* a decoded fighter frame straight to a packed cel (marker-only cache
   entry): rows encoded once (rt_pk8row, rt_mem.s) into a worst-case
   block, then copied to an exact one */
extern int rt_pk8row(u8 *o, const u8 *src, int sw, const u8 *map);
u8 rt_pkline[520];               /* rt_pk8row scratch */
static int fc_insert_pk(const u8 *key, const u8 *b, int tw, int h, const u8 *m)
{
  int i, y, slot = -1, bytes = 0, bound = h * (tw + tw / 64 + 12);
  u8 *pk, *tmp;
  u32 audit_start=rt44_clock();
  if(tw > 512) return -1;
  for(i = 0; i < NFC; i++) if(!fc[i].blk) { slot = i; break; }
  if(slot < 0) return -1;
  tmp = (u8*)AllocMem(bound, MEMTYPE_ANY);
  if(!tmp) tmp = (u8*)AllocMem(bound, MEMTYPE_VRAM);
  if(!tmp) return -1;
  for(y = 0; y < h; y++) bytes += rt_pk8row(tmp + bytes, b + y * tw, tw, m + 32);
  pk_rows += h;
  if(!fc_make_room(bytes + 8)) { FreeMem(tmp, bound); pk_fail++; return -1; }
  /* cached cels go to video memory first: main memory is the scarce one */
  pk = (u8*)AllocMem(bytes, MEMTYPE_VRAM);
  if(!pk) pk = (u8*)AllocMem(bytes, MEMTYPE_CEL);
  fc[slot].blk = pk ? (u8*)AllocMem(8, MEMTYPE_ANY) : 0;
  if(!fc[slot].blk) { if(pk) FreeMem(pk, bytes); FreeMem(tmp, bound); return -1; }
  memcpy(pk, tmp, bytes);
#ifdef RT_PKCHECK
  { int cb = pk8_encode8(tmp, b, tw, tw, h, m + 32); static int nchk, nbad;
    if(cb != bytes || memcmp(tmp, pk, bytes)) nbad++;
    if(++nchk % 20 == 0) printf("rt: pk check %d frames, %d differ\n", nchk, nbad); }
#endif
  FreeMem(tmp, bound);
  fc[slot].blk[0] = 'P'; fc[slot].blk[1] = '6'; fc[slot].blk[2] = 'F'; fc[slot].blk[3] = 'C';
  ((u32*)fc[slot].blk)[1] = (u32)slot;
  fc[slot].key = key; fc[slot].bytes = 8; fc[slot].tw = tw; fc[slot].h = h;
  fc[slot].rowb = 0; fc[slot].ref = 0; fc[slot].used = frame_no;
  fc[slot].pk = pk; fc[slot].pkb = bytes;
  fc[slot].plu = 0; fc[slot].plv = 0; fc[slot].psw = (short)tw; fc[slot].psh = (short)h;
  memcpy(fc[slot].rep, m, 32);
  fc[slot].pver = 0; fc[slot].pclut = 0;
  fc_bytes += bytes + 8;
  pk_built++;
  rt44_event(4,key,tw,0,0,tw,h,V_P6,0,audit_start,(u32)bytes);
  return slot;
}

static int pk8_build(FCache *f, u_short clutid, int lu, int lv, int sw, int sh)
{
#ifdef RT214_SPCHECK
  int sp214=(rt214_sp(1),0);
#endif
  Clut *cl = find_clut(clutid);
  const u8 *base = f->blk + 8;
  int cnt[64], i, x, y, nkeep, bytes;
  u8 keep[64], map[64];
  if(sw > 512 || !cl) return 0;
  memset(cnt, 0, sizeof(cnt));
  for(y = 0; y < sh; y++)
    {
      static u8 l[512];
      unpack6_row(l, base + (lv + y) * f->rowb, lu, sw);
      for(x = 0; x < sw; x++) cnt[l[x]]++;
    }
  cnt[0] = 0;
  /* keep the 31 most used colours */
  memset(keep, 0, sizeof(keep));
  for(nkeep = 0; nkeep < 31; nkeep++)
    {
      int best = -1;
      for(i = 1; i < 64; i++) if(!keep[i] && cnt[i] && (best < 0 || cnt[i] > cnt[best])) best = i;
      if(best < 0) break;
      keep[best] = (u8)(nkeep + 1); f->rep[nkeep + 1] = (u8)best;
    }
  map[0] = 0;
  for(i = 1; i < 64; i++)
    {
      if(keep[i]) { map[i] = keep[i]; continue; }
      map[i] = 1;
      if(cnt[i])
        {
          int j, bd = 0x7fffffff;
          for(j = 1; j <= nkeep; j++)
            {
              int dd = col_dist(CLUT_C(cl, i), CLUT_C(cl, f->rep[j]));
              if(dd < bd) { bd = dd; map[i] = (u8)j; }
            }
        }
    }
  f->rep[0] = 0;
  for(i = nkeep + 1; i < 32; i++) f->rep[i] = 0;
  bytes = pk8_encode(0, base, f->rowb, lu, lv, sw, sh, map);
  if(f->pk) { FreeMem(f->pk, f->pkb); fc_bytes -= f->pkb; f->pk = 0; }
  f->pk = (u8*)AllocMem(bytes, MEMTYPE_CEL);
  if(!f->pk) return 0;
  pk8_encode(f->pk, base, f->rowb, lu, lv, sw, sh, map);
  f->pkb = bytes; fc_bytes += bytes;
  f->plu = (short)lu; f->plv = (short)lv; f->psw = (short)sw; f->psh = (short)sh;
  f->pver = 0;
  pk_built++;
  if(f->bytes > 8)
    {
      /* the 6-bit rows are no longer needed: keep only the 8-byte marker */
      u8 *m = (u8*)AllocMem(8, MEMTYPE_ANY);
      if(m)
        {
          int k;
          memcpy(m, f->blk, 8);
          for(k = 0; k < nvram; k++) if(vram[k].cref == (f - fc) + 1) vram[k].src = m + 8;
          FreeMem(f->blk, f->bytes); fc_bytes -= f->bytes - 8;
          f->blk = m; f->bytes = 8;
        }
    }
  return 1;
}

static void draw_pk8(FCache *f, u_short clutid, int sw, int sh,
                     int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  Clut *cl = find_clut(clutid);
  u32 ver = cl ? cl->ver : 0;
  CCB *c;
  if(f->pclut != clutid || f->pver != ver || !f->pver)
    {
      int i;
      st_plutpk++;
      if(npool) cel_flush();          /* the palette may be pending in this batch */
      f->plut[0] = 0;
      for(i = 1; i < 32; i++)
        {
          u16 pc = cl && f->rep[i] < cl->n ? CLUT_C(cl, f->rep[i]) : 0, o;
          if(pc == 0) o = 0;
          else { o = psx2rgb(pc) & 0x7fff; if(!o) o = 1; }
          f->plut[i] = o;
        }
      f->pclut = clutid; f->pver = ver ? ver : 1;
    }
  c = cel_new(CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED,
              f->pk, f->plut, ((u32)(sh - 1) << 6) | PRE0_BPP_8, (u32)(sw - 1) | PRE1_TLLSB_PDC0,
              semi ? 0x0F810F81u : 0x1F001F00u);
  place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  px_p6 += sw * sh;
  pk_draws++;
}

/* ---- warm the frame cache while the fight loads: the frames in the map
   file's warm-up list (tools/mkmap.py: stance, walking, blocks, hits,
   basic attacks) are decompressed and converted now, so round 1 does not
   stall on their first appearance */
extern u8 *rt_unbetter(u8 *src, u8 *dst, int n);    /* rt_mem.s */
void rt_warm_frames(const char *fname)
{
  const u8 *maps, *w;
  u32 nmap, nw, i;
  int h, done = 0, len = 0;
  u32 t0 = GetVBLCount();
  while(fname[len]) len++;
  if(len < 8) return;
  {
    const char *e = fname + len - 8, *k = "KANO.BIN";
    for(i = 0; i < 8; i++) if((e[i] & ~32) != (k[i] & ~32) && e[i] != k[i]) return;
  }
  maps = (const u8*)rt_file_data("KANO\\KANO.MAP");
  if(!maps) return;
  for(h = 0; h < 2; h++) if(rt_heaps[h]) break;
  if(h == 2) return;
  nmap = *(const u32*)maps;
  w = maps + 4 + nmap * 100;
  nw = *(const u32*)w; w += 4;
  for(i = 0; i < nw; i++, w += 8)
    {
      u32 off = *(const u32*)w;
      int fw = (w[4] << 8) | w[5], fh = (w[6] << 8) | w[7], tw = (fw + 3) & ~3, k, n;
      u8 *src = rt_heaps[h] + off, *buf;
      const u8 *m;
      if((src[3] & 0x3f) != 3) continue;                       /* 6-bit RLE frames only */
      for(k = 0; k < NFC; k++) if(fc[k].blk && fc[k].key == src) break;
      if(k < NFC) continue;                                     /* already cached */
      m = frame_map(src);
      if(!m) continue;
      buf = (u8*)AllocMem(tw * fh + 64, MEMTYPE_ANY);
      if(!buf) break;
      n = (src[0] | (src[1] << 8) | (src[2] << 16)) - 4;
      n = n + n / 3 - (src[3] >> 6);
      rt_unbetter(src + 4, buf, n);
      if(fc_insert_pk(src, buf, tw, fh, m) >= 0) done++;
      FreeMem(buf, tw * fh + 64);
    }
  printf("rt: warm-up: %d of %d frames converted in %d ms\n", done, (int)nw, (int)(GetVBLCount() - t0));
}

/* ---- fighter frames converted ahead of time (tools/mkcel.py, KANO.CEL):
   packed 6-bit coded cels, 31 palette slots each; rep[] gives the game palette
   entry behind each slot, so a frame's palette is built from the game's live
   palette (fades, Noob Saibot's shadow palette).  The game's images are
   'MK3C' + cel number stubs. */
#ifdef RT63_FIGHTERS4
#define FIGHTER_BPP63 PRE0_BPP_4
#define FIGHTER_MAGIC63 '4'
#else
#define FIGHTER_BPP63 PRE0_BPP_6
#define FIGHTER_MAGIC63 '7'
#endif
typedef struct { u16 o_hi, o_lo, w, h; u8 rep[32]; } CelRec;            /* 40 bytes; o_hi top byte: chunk */
/* v228: a 4-bit bank's records have 16 colours, 24 bytes apart (magic CEL5, tools/build_windows.py): reading rep[16..31]
   gives the next record's bytes, into palette entries a 4-bit cel never uses. CREC: record i of a bank */
#define CREC(cs,i) ((const CelRec*)((const u8*)(cs)->rec+(u32)(i)*(cs)->stride))
/* each character's frames: FILE.CEL (records) and its pixel chunks FILE.C00..,
   loaded with the character file (rt_sys.c), each chunk wherever it fits.
   Stubs carry the character number in the high half of the cel number. */
#define NCSET 32   /* v224: 16..21 for the babality, friendship and animality files (0..15: the fighters' own banks) */
#define NCCH 48
typedef struct { const CelRec *rec; int n; const u8 *chunk[NCCH]; long csize[NCCH]; const u8 *hdr; long hsize; u32 stride;
#ifdef RT216_FINISH
  /* v216: a 6-bit bank's colour tables, one per frame, kept with the bank (built when the frame's
     palette or its version changes): the fatality's spinning body parts and blood cycle through
     dozens of frames, more than the shared 16-slot cache holds, and were rebuilt on every draw */
  u16 (*pl6)[32]; u32 *pl6ver, *pl6used; u_short *pl6clut;
#endif
} CelSet;
/* Keep all sixteen set identities; allocate bookkeeping for loaded banks. */
static CelSet *cset[NCSET];
#ifdef RT216_FINISH
/* v216: a bank may be 6-bit (CEL7: the fatality overlays, tools/fatcel216.py, 31 colours a frame
   chosen with the palette the frame is drawn with); the fighters' own banks stay 4-bit */
static u8 cset_bpp6[NCSET];
#define CEL_BPP(id) (cset_bpp6[((id) >> 16) & (NCSET - 1)] ? PRE0_BPP_6 : FIGHTER_BPP63)
#else
#define CEL_BPP(id) FIGHTER_BPP63
#endif
static CelSet *cset159_get(int index)
{
  if(!cset[index]){cset[index]=(CelSet*)rt156_alloc(sizeof(CelSet));rt159[7]++;}
  return cset[index];
}
static int cel_any;
static int cel_ready(void) { return cel_any; }
/* Fighter assets are read while no gameplay GPU commands are queued.
   Reuse the decompression scratch, then retain only the logical file bytes.
   Track size so ownership uses FreeMem(pointer,-1) consistently. */
/* Use otherwise-reserved image space for one persistent fighter header.
   This fixed build remains below the same measured program reservation. */
#ifdef RT167_SOUND
/* v167: sound code and audio.lib take the program's spare page space; keep
   room for one fighter header so the program stays below 19 pages.
   v206: none. -za1 (no unaligned loads, needed on a real 3DO) made the code about 12.7 KB
   larger, so this space no longer fits under the 19th page; the header goes to the heap,
   which costs its own size instead of a whole extra 32 KB page. */
static u32 grave127_header_storage[4];
#else
static u32 grave127_header_storage[5440];
#endif
static int grave127_header_used;
volatile u32 rt128[4]={0x53313248};
#ifdef RT157_SCRATCH
/* Exact-size destination: full device blocks go directly to their final
   storage. Only the final partial block needs a short-lived bounce buffer.
   LoadFileHere requires a block-rounded destination and cannot be used here. */
static long rt157_read_exact(const char *name,u8 *dest,long bytes)
{
  extern volatile unsigned long rt157[32];
  char path[64];BlockFile file;Item request=-1;Err err;long block,whole,tail,base=0;
#ifdef RT201_SELPROG
  const u32 *pk=pak238_find(name);
#endif
  void *bounce=0;long result=-1;
  memset(&file,0,sizeof(file));
#ifdef RT201_SELPROG
  if(pk){file=pak238;base=(long)pk[0];if((long)pk[1]!=bytes)goto done;rt238_pak[1]++;rt238_pak[2]+=pk[1];}
  else
#endif
  {
  dos2path(name,path);
  if(OpenBlockFile(path,&file)<0)goto done;
  if(GetBlockFileSize(&file)!=bytes)goto done;
  }
  block=GetBlockFileBlockSize(&file);if(block<=0 || block>32768)goto done;
  whole=bytes/block*block;tail=bytes-whole;
  request=CreateBlockFileIOReq(file.fDevice,0);if(request<0)goto done;
  if(whole){
    err=AsynchReadBlockFile(&file,request,dest,whole,base);
    if(err<0 || WaitReadDoneBlockFile(request)<0 || ((IOReq*)LookupItem(request))->io_Error<0)goto done;
    rt157[5]+=(unsigned long)whole;
  }
  if(tail){
    bounce=AllocMem(block,MEMTYPE_ANY);if(!bounce)goto done;
    if((unsigned long)block>rt157[7])rt157[7]=(unsigned long)block;
    err=AsynchReadBlockFile(&file,request,bounce,block,base+whole);
    if(err<0 || WaitReadDoneBlockFile(request)<0 || ((IOReq*)LookupItem(request))->io_Error<0)goto done;
    memcpy(dest+whole,bounce,tail);rt157[6]+=(unsigned long)tail;
  }
  rt157[4]++;result=bytes;
done:
  if(bounce)FreeMem(bounce,block);
  if(request>=0)DeleteIOReq(request);
#ifdef RT201_SELPROG
  if(!pk)
#endif
  CloseBlockFile(&file);
  if(result<0)rt157[8]++;
  return result;
}
#ifdef RT156_CHECK
void rt157_io_selftest(void)
{
  extern volatile unsigned long rt157[32];
  long size=rt_disc_file_size("SUBZERO\\SUBZERO.CEL"),i;u8 *area;
  if(rt157[13])return;
  if(size<=0 || !cset[4] || !cset[4]->hdr || size!=cset[4]->hsize)rt_fatal("exact read fixture header missing");
  area=(u8*)rt156_alloc((u32)size+32);memset(area,0xa5,(u32)size+32);
  if(rt157_read_exact("SUBZERO\\SUBZERO.CEL",area+16,size)!=size || memcmp(area+16,cset[4]->hdr,size))rt_fatal("exact read fixture payload");
  for(i=0;i<16;i++)if(area[i]!=0xa5 || area[16+size+i]!=0xa5)rt_fatal("exact read fixture guard overwritten");
  FreeMem(area,size+32);rt157[13]=1;
}
#endif
#endif
#ifdef RT201_SELPROG
static int rt238_vram;
#endif
static const u8 *rt109_load(const char *name,long *size)
{
#ifndef RT157_SCRATCH
  extern unsigned char image_dcomp_buffer[];
#endif
  long n;u8 *p;int namelen=(int)strlen(name);
  rt109_memory();if(!rt109[6])rt109[24]=rt109[9]+rt109[10];
  n=rt_disc_file_size(name);rt109[5]=(u32)n;rt109_memory();
  if(n<=0 || n>32768){*size=-1;rt109[13]=1;return 0;}
#ifndef RT157_SCRATCH
  *size=rt_read_disc_file(name,image_dcomp_buffer,32768);
  if(*size!=n){rt109[13]=2;return 0;}
#endif
  /* Keep one 16 KiB chunk of DRAM available for later engine allocations.
     This changes placement only; VRAM can also hold native cel sources. */
  if(n<=sizeof(grave127_header_storage)-grave127_header_used && namelen>4 && !strcmp(name+namelen-4,".CEL")) {
    p=(u8*)grave127_header_storage+grave127_header_used;grave127_header_used+=((u32)n+15u)&~15u;rt128[1]+=(u32)n;rt128[2]+=((u32)n+15u & ~15u)+16u;rt128[3]++;
  } else if(rt109[9]<(u32)n+16384u
#ifdef RT201_SELPROG
     || rt238_vram   /* v238: the victory poses: video memory, whatever is free elsewhere */
#endif
     ) {
    p=(u8*)AllocMem(n,MEMTYPE_VRAM|MEMTYPE_TRACKSIZE);
    if(!p)p=(u8*)AllocMem(n,MEMTYPE_ANY|MEMTYPE_TRACKSIZE);
  } else p=(u8*)AllocMem(n,MEMTYPE_ANY|MEMTYPE_TRACKSIZE);
  if(!p){rt109[13]=3;return 0;}
#ifdef RT157_SCRATCH
  *size=rt157_read_exact(name,p,n);
  if(*size!=n){rt109[13]=2;rt_fatal("fighter exact read failed");return 0;}
#else
  memcpy(p,image_dcomp_buffer,(size_t)n);
#endif
  rt109[6]++;rt109[7]+=(u32)n;rt109[25]+=((u32)n+15u & ~15u)+16u;
  if(rt109[3]==4)rt109[16]+=(u32)n;
  if(rt109[3]==9)rt109[17]+=(u32)n;
  rt109_memory();return p;
}
#include "rt_fight228.inc"
void rt216_cels_deferred(const char *binname,int set);
void rt_cels_load(const char *binname)
{
  char nm[48];
  int i, k, set;
  long n;
  const u8 *h;
  /* The two supported banks remain resident; avoid a transient duplicate header. */
  for(i=0;i<(int)(sizeof(combat112_specs)/sizeof(combat112_specs[0]));i++){   /* (v228: any fighter's) */
    const Fight228 *f=&combat112_specs[i];int d=strlen(f->dir),m=strlen(f->name);
    if(!strncmp(binname,f->dir,d) && binname[d]=='\\' && !strncmp(binname+d+1,f->name,m) && binname[d+1+m]=='.' && cset[(int)f->set] && cset[(int)f->set]->rec)return;
  }
  for(i = 0; binname[i] && i < 40; i++) nm[i] = binname[i];
  nm[i] = 0;
  if(i < 4 || nm[i - 4] != '.') return;
  nm[i - 3] = 'C'; nm[i - 2] = 'E'; nm[i - 1] = 'L';
  if(rt_disc_file_size(nm) <= 0) return;
  {
    /* already loaded? (Kano and Noob Saibot share KANO.CEL) */
    rt109[3]=0;rt109[4]=0;
    h = rt109_load(nm, &n);
    if(!h){rt_fatal("fighter header load failed");return;}
#ifdef RT216_FINISH
    if(n < 16 || h[0] != 'C' || (h[3] != FIGHTER_MAGIC63 && h[3] != '7' && h[3] != '5')) { if(h) FreeMem((void*)h, -1); return; }
#else
    if(n < 16 || h[0] != 'C' || h[3] != FIGHTER_MAGIC63) { if(h) FreeMem((void*)h, -1); return; }
#endif
    set = (int)((const u32*)h)[3];
    if(set < 0 || set >= NCSET) { FreeMem((void*)h, -1); return; }
    if(cset[set] && cset[set]->rec) { FreeMem((void*)h, -1); return; }
  }
  cset159_get(set);
#ifdef RT216_FINISH
  cset_bpp6[set] = (u8)(h[3] == '7');
  if(h[3] == '7' && !cset[set]->pl6 && set<15)   /* (v253: not the bosses) */
    {
      int nf = (int)((const u32*)h)[1];
      u8 *m = (u8*)AllocMem(nf * (64 + 4 + 4 + 2) + 4, MEMTYPE_ANY | MEMTYPE_FILL);
      if(m)   /* without it the shared cache serves, as for every other bank */
        {
          cset[set]->pl6 = (u16 (*)[32])m; cset[set]->pl6ver = (u32*)(m + nf * 64);
          cset[set]->pl6used = (u32*)(m + nf * 68); cset[set]->pl6clut = (u_short*)(m + nf * 72);
        }
    }
#endif
  rt109[3]=set;rt109[4]=0;
  if(set==4)rt109[16]+=(u32)n;
  if(set==9)rt109[17]+=(u32)n;
  cset[set]->hdr = h; cset[set]->hsize = n;
  cset[set]->n = (int)((const u32*)h)[1];
  cset[set]->rec = (const CelRec*)(h + 16); cset[set]->stride = h[3] == '5' ? 24 : 40;
  k = (int)((const u32*)h)[2];
  for(i = 0; i < k && i < NCCH; i++)
    {
      nm[strlen(nm) - 2] = (char)('0' + i / 10); nm[strlen(nm) - 1] = (char)('0' + i % 10);
      rt109[4]=(u32)(i+1);
      cset[set]->chunk[i] = rt109_load(nm, &cset[set]->csize[i]);
      if(!cset[set]->chunk[i]) rt_fatal("no memory for fighter cels");
    }
  cel_any = 1;rt109[15]|=1u<<set;
  printf("rt: fighter cels: set %d, %d frames in %d chunks\n", set, cset[set]->n, k);
#ifdef RT225_ROSTER
#ifdef RT245_KAHN
  if(set==16)rt216_cels_deferred(binname,16);   /* v245: Shao Kahn's death, 27 KB, from the start (rt112_begin_round keeps it) */
#endif
  if(set<16 && !cset[21]){rt_cels_load("FXDATA\\XPLD.BIN");rt_cels_load("FXDATA\\PUFF.BIN");}   /* v228: the fight data's explosion and smoke puffs (rockets, Smoke, ...), with the first fighter */
#endif
}
#ifdef RT216_FATALTEST
volatile u32 rt216miss[36]={0x4d495353}; volatile u32 rt228miss[82]={0x4d323238};   /* v228: up to 40 of them */
#endif
#ifdef RT216_FINISH
/* v216: a frame bank already in memory (a packed fatality file, tools/pack216.py): the records and
   the pixel chunks stay where they were read, in the one block of the file */
int rt216_cels_mem(const u8 *h, long n, const u8 **chunks, const long *sizes, int nch)
{
  int i, set;
  if(n < 16 || h[0] != 'C' || (h[3] != FIGHTER_MAGIC63 && h[3] != '7' && h[3] != '5')) return 0;
  set = (int)((const u32*)h)[3];
  if(set < 0 || set >= NCSET || nch > NCCH || (int)((const u32*)h)[2] != nch) return 0;
  if(cset[set] && cset[set]->rec) return 1;
  cset159_get(set);
  cset_bpp6[set] = (u8)(h[3] == '7');
  if(h[3] == '7' && !cset[set]->pl6)
    {
      int nf = (int)((const u32*)h)[1];
      u8 *m = (u8*)AllocMem(nf * (64 + 4 + 4 + 2) + 4, MEMTYPE_ANY | MEMTYPE_FILL);
      if(m)
        {
          cset[set]->pl6 = (u16 (*)[32])m; cset[set]->pl6ver = (u32*)(m + nf * 64);
          cset[set]->pl6used = (u32*)(m + nf * 68); cset[set]->pl6clut = (u_short*)(m + nf * 72);
        }
    }
  cset[set]->hdr = h; cset[set]->hsize = n;
  cset[set]->n = (int)((const u32*)h)[1];
  cset[set]->rec = (const CelRec*)(h + 16); cset[set]->stride = h[3] == '5' ? 24 : 40;
  for(i = 0; i < nch; i++) { cset[set]->chunk[i] = chunks[i]; cset[set]->csize[i] = sizes[i]; }
  cel_any = 1; rt109[15] |= 1u << set;
  return 1;
}
#endif
#ifdef RT201_SELPROG
/* v228: the select screen: a bank's chunks 32 and up, once */
void rt228_cels_late(const char *binname,int set)
{
  char nm[48];int i,len;
  for(i=0;binname[i] && i<40;i++)nm[i]=binname[i];
  nm[i]=0;len=i;if(len<4 || !cset[set] || !cset[set]->rec)return;
  nm[len-3]='C';
  for(i=32;i<NCCH && !cset[set]->chunk[i];i++){
    nm[len-2]=(char)('0'+i/10);nm[len-1]=(char)('0'+i%10);
    if(rt_disc_file_size(nm)<=0)break;
    rt238_vram=1;cset[set]->chunk[i]=rt109_load(nm,&cset[set]->csize[i]);rt238_vram=0;
    if(!cset[set]->chunk[i])return;   /* no room: the pose isn't drawn */
  }
}
#endif
#ifdef RT216_FINISH
/* v216: at a fatality the match is over, so each fighting bank keeps only the chunks the
   fatalities and the end of the match draw (traced in all eight fatality and pairing cases,
   work/fu216.py: the winner's victory pose, the victim's reactions) and frees the rest
   (about 370 KB a bank). A frame in a freed chunk would just not be drawn (cel_get).
   The masks follow the chunk layout of the shipped banks (combat112_assets): retrace them
   if those banks are repacked. Other banks keep everything. */
#ifdef RT225_ROSTER
static u8 rt225_drawn[NCSET];   /* the chunk each set's last frame came from */
#endif
int rt220_pit_keep;   /* v220: the Pit's stage fatality also keeps the uppercut, the victim's fall and Sub-Zero's victory pose */
int rt228_run;   /* v228: Kabal's fatalities: the soul runs (his second) */
int rt228_winner=-1;   /* v228: the fighter doing the finisher (his bank keeps his poses, the other's its reactions); -1: not known */
static unsigned long rt216_keep(int set)
{
#ifdef RT225_ROSTER
  extern int rt216_ochar(int player);
  int w=rt228_winner==17?0:rt228_winner,mirror=rt216_ochar(1)==rt216_ochar(2),win=w<0 || mirror || w==set,lose=w<0 || mirror || w!=set || rt220_pit_keep;
#else
  int win=1,lose=1;
#endif
  unsigned long k=0;
  /* Sub-Zero and Kung Lao: what their own fatalities draw of both (v216), and since v228 what the other thirteen
     fighters' finishers do to them: every reaction, the crouch, the stance and getting up */
  switch(set){
  case 4:k=(rt220_pit_keep?(1ul<<2)|(1ul<<8):0)|(1ul<<6)|(1ul<<12)|(1ul<<14)|(1ul<<18)|(1ul<<19)|(1ul<<20)|(1ul<<22)|(1ul<<23)|(15ul<<24);
    if(lose)k|=(1ul<<2)|(1ul<<7)|(1ul<<17)|(rt228_run?3ul<<16:0);
    return k;
  case 9:k=(rt220_pit_keep?(1ul<<2)|(1ul<<9):0)|(1ul<<4)|(1ul<<10)|(1ul<<15)|(1ul<<17)|(1ul<<18)|(1ul<<22)|(1ul<<23)|(1ul<<24)|(1ul<<25)|(7ul<<26);
    if(lose)k|=(1ul<<2)|(3ul<<5)|(1ul<<9)|(1ul<<16)|(rt228_run?3ul<<13:0);
    return k;
  }
#ifdef RT225_ROSTER
  {const Fight228 *f=fight228(set);if(f)return (win?f->keep:0)|(lose?f->lose|(rt228_run?f->run:0):0);}   /* v228 */
#endif
  return ~0ul;
}
void rt216_release_unused(void)
{
  extern volatile unsigned long rt216f[12];
  int set,i;unsigned long keep;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cel_flush();   /* nothing queued may still read a freed chunk */
#ifdef RT216_FATALTEST
  {extern volatile u32 rt216miss[36];if(cset[9]){rt216miss[26]=(u32)cset[9];rt216miss[27]=(u32)cset[9]->rec;rt216miss[28]=(u32)cset[9]->n;rt216miss[29]=(u32)cset[9]->hdr;}}
#endif
  for(set=0;set<NCSET;set++){
    if(!cset[set] || !cset[set]->rec)continue;
    keep=rt216_keep(set);
#ifdef RT225_ROSTER
    if(rt225_drawn[set]<32)keep|=1ul<<rt225_drawn[set];   /* v225: the pose on screen now: it shows until the finisher's first */
#endif
    for(i=0;i<32;i++)
      if(cset[set]->chunk[i] && !((keep>>i)&1ul)){
        rt216f[7]+=(unsigned long)cset[set]->csize[i];
        FreeMem((void*)cset[set]->chunk[i],-1);cset[set]->chunk[i]=0;
      }
  }
}
#ifdef RT216_DEFERRED
/* v216: a fighting bank's finisher-only chunks (32 and up, never loaded in a fight; not
   drawn by the fatalities: kept for the other finishers) */
void rt216_cels_deferred(const char *binname,int set)
{
  char nm[48];int i,len;const u8 *h=0;
  extern volatile unsigned long rt216f[12];
  for(i=0;binname[i] && i<40;i++)nm[i]=binname[i];
  nm[i]=0;len=i;if(len<4)return;
  nm[len-3]='C';nm[len-2]='E';nm[len-1]='L';
  /* the set: a fighting bank's set id is its character number (mkcel.py / convert_fighters63.py) */
  if(set<0 || set>=NCSET || !cset[set] || !cset[set]->rec)return;
  for(i=32;i<NCCH;i++){
    if(cset[set]->chunk[i])continue;
    nm[len-2]=(char)('0'+i/10);nm[len-1]=(char)('0'+i%10);
    if(rt_disc_file_size(nm)<=0)break;   /* the chunks are numbered without gaps: no more directory lookups */
    cset[set]->chunk[i]=rt109_load(nm,&cset[set]->csize[i]);
    if(!cset[set]->chunk[i]){rt_fatal("v216 finisher frames memory");return;}
    rt216f[3]++;rt216f[4]+=(unsigned long)cset[set]->csize[i];{extern volatile u32 rt112[24];rt112[7]+=(u32)cset[set]->csize[i];}   /* rt112_begin_round frees them */
  }
  (void)h;
}
#endif
void *rt216_alloc(long n){return AllocMem(n,MEMTYPE_ANY);}
unsigned long rt216_free_now(void)
{
  MemInfo d,v;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
  return (unsigned long)(d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree);
}
#endif
#ifdef RT110_CHECK
#include "rt_row110_oracle.inc"
#endif
#ifdef RT112_COMBAT
#include "rt_combat112.inc"
#endif
/* the cel record for a stub number (character << 16 | frame) */
#ifdef RT215_FRAMEUSE
volatile u16 rt215fu[2][512];
#endif
static const CelRec *cel_get(u32 id, const u8 **src)
{
  CelSet *cs = cset[(id >> 16) & (NCSET - 1)];
  const CelRec *r;
  rt109[26]++;rt109[28]|=1u<<((id>>16)&31u);
#ifdef RT216_FATALTEST
  {extern volatile u32 rt216miss[36];
#define RT216_MISS(id) {u32 k_;extern volatile unsigned long rt63_bench[];for(k_=0;k_<rt216miss[1]&&rt216miss[2+k_]!=(id);k_++);if(k_==rt216miss[1]&&k_<8&&!rt216miss[17]){rt216miss[2+k_]=(id);rt216miss[18+k_]=rt63_bench[2];rt216miss[1]++;}if(!rt216miss[17]){extern volatile u32 rt228miss[82];for(k_=0;k_<rt228miss[1]&&rt228miss[2+2*k_]!=(id);k_++);if(k_==rt228miss[1]&&k_<40){rt228miss[2+2*k_]=(id);rt228miss[3+2*k_]=rt63_bench[2];rt228miss[1]++;}}}
  if(!cs || !cs->rec || (int)(id & 0xffff) >= cs->n){if(!rt216miss[30]){rt216miss[30]=(u32)cs;rt216miss[31]=cs?(u32)cs->rec:0;rt216miss[32]=cs?(u32)cs->n:0;rt216miss[33]=cs?(u32)cs->hdr:0;}RT216_MISS(id|0x80000000u)}}
#endif
  if(!cs || !cs->rec || (int)(id & 0xffff) >= cs->n) {rt109[27]++;return 0;}
#ifdef RT215_FRAMEUSE
  /* v215 test: draws per fighter frame (Sub-Zero set 4, Kung Lao set 9), saturating */
  {extern volatile u16 rt215fu[2][512];u32 st=(id>>16)&(NCSET-1),fi=id&0xffff;
   if((st==4 || st==9) && fi<512){volatile u16 *c=&rt215fu[st==9][fi];if(*c!=0xffff)(*c)++;}}
#endif
  r = CREC(cs, id & 0xffff);
#ifdef RT216_FATALTEST
  if((r->o_hi>>8)>=NCCH || !cs->chunk[r->o_hi>>8]) {extern volatile u32 rt216miss[36];RT216_MISS(id)}
#endif
  if((r->o_hi>>8)>=NCCH || !cs->chunk[r->o_hi>>8]) {rt109[27]++;return 0;}
#if defined(RT225_ROSTER) && defined(RT216_FINISH)
  rt225_drawn[(id>>16)&(NCSET-1)]=(u8)(r->o_hi>>8);
#endif
  *src = cs->chunk[r->o_hi >> 8] + (((u32)(r->o_hi & 0xff) << 16) | r->o_lo);
  return r;
}

static void cel_flush(void);
static int npool;
/* Small fighter PLUT memo. Copy hits into the existing submission arena:
   queued CCBs keep exactly the same palette lifetime as before, even when
   a cache slot is replaced. Fades use the original live-source path. */
#ifdef RT47_PROFILE
static u16 *r47_base_cel_plut(const CelRec *r, u_short clutid)
#else
static u16 *cel_plut(const CelRec *r, u_short clutid)
#endif
{
  u16 *pl;
  Clut *cl = find_clut(clutid);
  u32 now = (u32)present_count + 1;
  u32 key = ((u32)r >> 3) ^ ((u32)clutid * 17u);
  int slot = (int)((key ^ (key >> 7)) & (FPL_N - 1));
#ifdef RT87_PROBE
  rt87_palette[3]++;if(cl && cl->fsrc){rt87_palette[4]++;if(cl->flevel==128)rt87_palette[5]++;}
#endif
#if defined(RT87_FADE_MEMO) || (defined(RT225_ROSTER) && defined(RT166_PALETTES))
  /* v228: a palette held at a fade level too (the arena dims for a finisher): its version changes with every
     step (rt_fade_palette). Smoke's rings had theirs built again for every ring of every frame */
  if(cl && cl->ver)
#else
  if(cl && cl->ver && !cl->fsrc)
#endif
    {
      if(fpl[slot].rec == r && fpl[slot].clut == clutid && fpl[slot].ver == cl->ver)
        {
#ifdef RT87_PROBE
            rt87_palette[6]++;
#endif
#ifdef RT89_CHECK
            if((u32)fpl[slot].plut&3)rt_fatal("unaligned fighter palette");
#endif
            fpl[slot].used = now; return fpl[slot].plut; }
      /* Never overwrite a palette referenced by this or the preceding present. */
      if(!fpl[slot].used || now - fpl[slot].used > 1)
        {
          build_plut(fpl[slot].plut, r->rep, cl, 1);
          fpl[slot].rec = r; fpl[slot].clut = clutid; fpl[slot].ver = cl->ver;
          fpl[slot].used = now; st_plutpk++;
#ifdef RT89_CHECK
          if((u32)fpl[slot].plut&3)rt_fatal("unaligned fighter palette");
#endif
          return fpl[slot].plut;
        }
    }
  pl = pl_take();
  build_plut(pl, r->rep, cl, 1);
  st_plutpk++;
  return pl;
}
#ifdef RT47_PROFILE
static u16 *cel_plut(const CelRec *r, u_short clutid)
{
  u16 * result; r47_enter(12); result=r47_base_cel_plut(r,clutid); r47_leave(); return result;
}
#endif

#ifdef RT216_FINISH
static u16 *cel_plut_id(u32 id, const CelRec *r, u_short clutid)
{
  CelSet *cs = cset[(id >> 16) & (NCSET - 1)];
  int f = (int)(id & 0xffff);
  if(cs && cs->pl6 && f < cs->n)
    {
      Clut *cl = find_clut(clutid);
      u32 now = (u32)present_count + 1;
#if defined(RT225_ROSTER) && defined(RT166_PALETTES)
      if(cl && cl->ver)   /* v228: a held fade too, as cel_plut */
#else
      if(cl && cl->ver && !cl->fsrc)
#endif
        {
          if(cs->pl6clut[f] == clutid && cs->pl6ver[f] == cl->ver) { cs->pl6used[f] = now; return cs->pl6[f]; }
          /* never rewrite a table a cel of this or the previous present may still read */
          if(!cs->pl6used[f] || now - cs->pl6used[f] > 1)
            {
              build_plut(cs->pl6[f], r->rep, cl, 1); st_plutpk++;
              cs->pl6clut[f] = clutid; cs->pl6ver[f] = cl->ver; cs->pl6used[f] = now;
              return cs->pl6[f];
            }
        }
    }
  return cel_plut(r, clutid);
}
#else
#define cel_plut_id(id, r, clutid) cel_plut((r), (clutid))
#endif
static void draw_cel6(u32 id, u_short clutid, int sw, int sh,
                      int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  const u8 *src;
  const CelRec *r = cel_get(id, &src);
  CCB *c;
  if(!r) return;
  if(sw > r->w) sw = r->w;
  c = cel_new(CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT |
              CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED,
              (void*)src, cel_plut_id(id, r, clutid),
              ((u32)(sh - 1) << 6) | CEL_BPP(id), (u32)(sw - 1) | PRE1_TLLSB_PDC0,
              semi ? 0x0F810F81u : 0x1F001F00u);
  place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  px_p6 += sw * sh;
  st_cel++;
}

#include "rt_loading59.inc"
#include "rt_toasty60.inc"

static void draw_textured(int tpage, u_short clutid, int u0, int v0, int sw, int sh,
                          int x0, int y0, int x1, int y1, int x2, int y2, int semi)
{
  int tx = (tpage & 0xf) * 64, ty = ((tpage >> 4) & 1) * 256, mode = (tpage >> 7) & 3;
  int px = tx + (mode == 1 ? u0 / 2 : mode == 0 ? u0 / 4 : u0), py = ty + v0;
  VEnt *e = vram_find(px, py);     /* (newest upload wins: overlapping uploads, e.g. names on the HUD art) */
#ifdef RT_FPS
  if((tpage & 0x19f) == 0x8c && v0 >= 170 && v0 < 234) {
    m_font++;
#ifdef RT_HIDE_FONT
    return;
#endif
  }
#endif
  if(!e) return;
  if(e->kind == V_STUB)
    {
      { const u8 *src_; const CelRec *r_ = cel_get((u32)e->id, &src_);
        if(r_ && sh == r_->h) { draw_cel6((u32)e->id, clutid, sw, sh, x0, y0, x1, y1, x2, y2, semi); return; } }
      cel_flush();
      rt_draw_stub(e->id, clutid, x0, y0, x1, y1, x2, y2, sw, sh, semi, cur_bitmap);
      return;
    }
  if(mode == 1)
    {
      int lu = (px - e->x) * 2 + (u0 & 1), lv = py - e->y;
      CCB *c;
      if(lu + sw > e->w * 2) sw = e->w * 2 - lu;
      if(lv + sh > e->h) sh = e->h - lv;
      if(sw <= 0 || sh <= 0) return;
#ifdef RT59_NATIVE
#ifdef RT60_NATIVE
      if(sw==78 && sh==70 && toasty60_texture(e,lu,lv,sw,sh,clutid,semi,x0,y0,x1,y1,x2,y2))return;
#endif
#ifndef RT201_FIGHT
      if(loading59_draw(e,lu,lv,sw,sh,clutid,semi,x0,y0,x1,y1,x2,y2))return;
#endif
#endif
      if(e->kind == V_T16) { draw_t8(e->id, clutid, lu, lv, sw, sh, x0, y0, x1, y1, x2, y2, semi); return; }
      if(e->kind == V_P6 && e->cref)
        {
          FCache *f = &fc[e->cref - 1];
          int fits = f->pk && f->plu == lu && f->plv == lv && sw <= f->psw && sh == f->psh;
          if(f->pk && !fits) pk_fallback++;
          if(fits ||
             (f->bytes > 8 && pk8_build(f, clutid, lu, lv, sw, sh)))
            { draw_pk8(f, clutid, sw, sh, x0, y0, x1, y1, x2, y2, semi); return; }
          if(f->bytes <= 8) return;          /* other region of a converted frame (not seen) */
        }
      if(e->kind == V_P6) { draw_p6(e, clutid, lu, lv, sw, sh, x0, y0, x1, y1, x2, y2, semi); return; }
      RT57_RAW_REASON(1);
      c = raw_cel_any(e, lu, lv, sw, sh, clutid, semi);
      if(!c) return;
      c = cel_emit(c);
      px_raw += sw * sh;
      place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
      c->ccb_PIXC = semi ? PIXC_STP_AVG : PIXC_OPAQUE;
    }
}

#include "rt_fixture59.inc"
#include "rt_toasty60_fixture.inc"

static int rt147_is_prim(const void *);
static void rt147_draw(const void *);
static int rt135_is_prim(const void *);
static void rt135_draw(const void *);
#ifdef RT47_PROFILE
static void r47_base_draw_prim(void *p)
#else
static int rt135_is_prim(const void *);
static void rt135_draw(const void *);
#ifdef RT198_PIT
static int rt198_is_prim(const void *);
static void rt198_draw(const void *);
#endif
#ifdef RT245_KAHN
static int sk245_is_prim(const void *);
static void sk245_draw(const void *);
#endif
static void draw_prim(void *p)
#endif
{
  int t = prim_type(p);
  if(rt147_is_prim(p)){rt147_draw(p);return;}
  if(rt135_is_prim(p)){rt135_draw(p);return;}
#ifdef RT198_PIT
  if(rt198_is_prim(p)){rt198_draw(p);return;}
#endif
#ifdef RT245_KAHN
  if(sk245_is_prim(p)){sk245_draw(p);return;}
#endif
  switch(t)
    {
    case T_MODE:
      cur_tpage = (u_short)((DR_MODE*)p)->code[0];
      break;
    case 21:   /* T_DIRECT */
      {
        typedef struct { u_long tag; u8 r0, g0, b0, code; void *f; short x0, y0, x1, y1, x2, y2, sw, sh; u_short clut; u8 semi, kind; } DP;
        DP *d = (DP*)p;
        if(d->kind == 3)
          {
            CCB *c = (CCB*)d->f;
            c->ccb_Flags &= ~CCB_LAST; c->ccb_NextPtr = 0;
            if(blast) blast->ccb_NextPtr = c; else bfirst = c;
            blast = c;
#ifdef RT_FPS
  m_cels++;
#endif
          }
        else if(d->kind == 2) draw_cel6((u32)d->f, d->clut, d->sw, d->sh, d->x0, d->y0, d->x1, d->y1, d->x2, d->y2, d->semi);
        else if(d->kind == 1) draw_tile8((const T8Tile*)d->f, d->clut, d->sw, d->sh, d->x0, d->y0, d->x1, d->y1, d->x2, d->y2, d->semi);
        else if(((FCache*)d->f)->pk) draw_pk8((FCache*)d->f, d->clut, d->sw, d->sh, d->x0, d->y0, d->x1, d->y1, d->x2, d->y2, d->semi);
      }
      break;
    case T_FLOOR:
      { u32 b = px_p6 + px_t16;
#ifdef RT56_TIMING
        u32 start,elapsed;cel_flush();start=m_now();
#endif
        S255(rt56_floor[2]++);draw_floor((FloorPrim*)p);px_flr += px_p6 + px_t16 - b;
#ifdef RT56_TIMING
        cel_flush();elapsed=m_now()-start;S255(rt56_floor[9]+=elapsed);if(elapsed>rt56_floor[10])rt56_floor[10]=elapsed;
#endif
      }
      break;
    case T_FT4:
      {
        POLY_FT4 *f = (POLY_FT4*)p;
        int sw = f->u1 - f->u0, sh = f->v2 - f->v0;
        if(sw < 0) sw = -sw;
        if(sh < 0) sh = -sh;
        if(sw == 0 || sh == 0) break;
        {
          /* texels sampled: from the left/top vertex's u/v toward the other,
             end exclusive; so a quad mirrored by its x/y (or its u/v)
             starts one texel past the smaller coordinate */
          int umir = f->u0 > f->u1, vmir = f->v0 > f->v2;
          int us = (umir ? f->u1 : f->u0) + (((f->x0 > f->x1) ^ umir) ? 1 : 0);
          int vs = (vmir ? f->v2 : f->v0) + (((f->y0 > f->y2) ^ vmir) ? 1 : 0);
          /* the cel starts at the vertex holding the smallest u,v */
          short X[4], Y[4]; int o, ox, oy;
          X[0] = f->x0; Y[0] = f->y0; X[1] = f->x1; Y[1] = f->y1;
          X[2] = f->x2; Y[2] = f->y2; X[3] = f->x3; Y[3] = f->y3;
          o  = (umir ? 1 : 0) + (vmir ? 2 : 0);
          ox = o ^ 1; oy = o ^ 2;
          draw_textured(f->tpage, f->clut, us, vs, sw, sh, X[o], Y[o], X[ox], Y[ox], X[oy], Y[oy], f->code & 2);
        }
      }
      break;
    case T_SPRT:
      {
        SPRT *s = (SPRT*)p;
        if(s->w <= 0 || s->h <= 0) break;
        draw_textured(cur_tpage, s->clut, s->u0, s->v0, s->w, s->h,
                      s->x0, s->y0, s->x0 + s->w, s->y0, s->x0, s->y0 + s->h, s->code & 2);
      }
      break;
    case T_F4:
      {
        POLY_F4 *f = (POLY_F4*)p;
        int l = f->x0, r = f->x0, tt = f->y0, b = f->y0;
        if(f->x1 < l) l = f->x1; if(f->x1 > r) r = f->x1;
        if(f->x2 < l) l = f->x2; if(f->x2 > r) r = f->x2;
        if(f->x3 < l) l = f->x3; if(f->x3 > r) r = f->x3;
        if(f->y1 < tt) tt = f->y1; if(f->y1 > b) b = f->y1;
        if(f->y2 < tt) tt = f->y2; if(f->y2 > b) b = f->y2;
        if(f->y3 < tt) tt = f->y3; if(f->y3 > b) b = f->y3;
        fill_rect(l, tt, r, b, f->r0, f->g0, f->b0);
      }
      break;
    case T_TILE:
      {
        TILE *ti = (TILE*)p;
        fill_rect(ti->x0, ti->y0, ti->x0 + ti->w, ti->y0 + ti->h, ti->r0, ti->g0, ti->b0);
      }
      break;
    case T_BLK:
      {
        BLK_FILL *bf = (BLK_FILL*)p;
        fill_rect(0, 0, 320, 240, bf->r0, bf->g0, bf->b0);
      }
      break;
    }
}
#ifdef RT47_PROFILE
static void draw_prim(void *p)
{
  r47_enter(10); r47_base_draw_prim(p); r47_leave();
}
#endif


/* ---- background by SPORT: the frame's leading run of background prims
   (clear, stage tiles, floor) is drawn once into screen 2 when the camera
   holds still; while its fingerprint stays the same, the next buffer gets a
   SPORT copy of it during the vblank after the flip (poll_flip) and the run
   is not drawn. */

static int stage_tex(int tpage, int u0, int v0)
{
  int tx = (tpage & 0xf) * 64, ty = ((tpage >> 4) & 1) * 256, mode = (tpage >> 7) & 3;
  int px = tx + (mode == 1 ? u0 / 2 : mode == 0 ? u0 / 4 : u0), py = ty + v0;
  VEnt *e = vram_find(px, py);
  return e && e->kind == V_T16;
}

static u32 mix(u32 h, u32 w) { return (h ^ w) * 16777619u + (h >> 27); }

typedef struct { u_long tag; u8 r0, g0, b0, code; void *f; short x0, y0, x1, y1, x2, y2, sw, sh; u_short clut; u8 semi, kind; } DirectPrim;   /* kind 0 cached frame (FCache), 1 stage tile (T8Tile), 2 converted fighter cel (number) */
#ifdef RT47_PROFILE
static int r47_base_bg_prefix(void **ord, int no, u32 *sig)
#else
static int bg_prefix(void **ord, int no, u32 *sig)
#endif
{
  u32 h = 2166136261u;
  int k, tp = 0, any = 0, floor_seen = 0;
  for(k = 0; k < no; k++)
    {
      void *p = ord[k];
      int t;
      const u32 *w = (const u32*)p;
      int nw = 0, i;
      u_short clut = 0;
      if((u32)p & 1u) break;   /* native CCB: not a PSX primitive */
      t = prim_type(p);
      if(t == T_MODE) { tp = (int)((DR_MODE*)p)->code[0]; h = mix(h, (u32)tp); continue; }
      if(t == 21)
        {
          DirectPrim *d = (DirectPrim*)p;
          if(d->kind != 1 || floor_seen) break;        /* a fighter (or a tile over the floor) ends the run */
          h = mix(h, (u32)d->f); h = mix(h, ((u32)(u16)d->x0 << 16) | (u16)d->y0); h = mix(h, ((u32)(u16)d->x1 << 16) | (u16)d->y2);
          { Clut *cl = find_clut(d->clut); h = mix(h, cl ? cl->ver : 0); }
          any = 1;
          continue;
        }
      if(t == T_BLK) nw = 3;
      else if(t == T_FLOOR)
        {
          if(!floor8() || flr_top > BG_ROWS) break;    /* the floor must cover everything below the baked rows */
          floor_seen = 1;
          continue;                                     /* drawn every frame: not baked */
        }
      else if(t == T_FT4)
        {
          POLY_FT4 *f = (POLY_FT4*)p;
          int u = f->u0 < f->u1 ? f->u0 : f->u1, v = f->v0 < f->v2 ? f->v0 : f->v2;
          if(floor_seen || !stage_tex(f->tpage, u, v)) break;   /* a tile over the floor stays live */
          nw = 10; clut = f->clut;
        }
      else if(t == T_SPRT)
        {
          SPRT *sp = (SPRT*)p;
          if(floor_seen || !stage_tex(tp, sp->u0, sp->v0)) break;
          nw = 5; clut = sp->clut;
        }
      else break;
      for(i = 1; i < nw; i++) h = mix(h, w[i]);          /* everything but the tag (it holds our index) */
      if(clut) { Clut *cl = find_clut(clut); h = mix(h, cl ? cl->ver : 0); }
      any = 1;
    }
  *sig = h;
  return any && floor_seen ? k : 0;   /* the bake must cover the whole screen: stage and floor */
}
#ifdef RT47_PROFILE
static int bg_prefix(void **ord, int no, u32 *sig)
{
  int result; r47_enter(11); result=r47_base_bg_prefix(ord,no,sig); r47_leave(); return result;
}
#endif


/* ---- native drawing of single-sprite objects (mkobj.c display_object_lists):
   the sprite is built exactly as the game builds its POLY_FT4 (corners per
   flip, SetUVWH), resolved once to its converted fighter cel, and queued as a
   small ready-to-draw record in the same table slot, so drawing order is the
   game's.  Saves filling, decoding and looking up a primitive per object. */
#define T_DIRECT 21
#define NDIRECT 64
#ifdef RT43_LEGACY_LISTS
static DirectPrim direct[NDIRECT];
static int ndirect;
#endif
extern void SetUVWH(POLY_FT4 *ft4, int u0, int v0, int w, int h);   /* mkobj.c */

/* objects are built as final cels when the game queues them (one pass over
   the object lists, in the game's own order): a converted fighter frame or a
   whole stage tile becomes a ready CCB; drawing only links it in */
#define NOBJC 128
static CCB objc[NOBJC];
#ifdef RT67_CACHE
static u8 bg67_stage[NOBJC];
#ifdef RT68_OCCLUDE
static short occ68_tile[NOBJC];
#endif
#define BG67_MARK(c,v) (bg67_stage[(c)-objc]=(v))
#else
#define BG67_MARK(c,v)
#endif
static int nobjc;
#ifdef RT215_ALSC
/* v215: line super clipping. The CEL engine stops a row once it has left the screen in the
   direction it draws, instead of decoding the rest of the row off screen. Only off-screen
   pixels are skipped, so the picture is the same. (Test discs: RT215_SCENE, above the floor code.) */
#define CEL_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED | CCB_ALSC)
#else
#define CEL_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_PACKED)
#endif
/* stage tile lookups, remembered until the next upload */
#define NTMEMO 32
/* an image lookup (tpage, u, v, w, h) -> a stage tile, or a copy of the
   image's VRAM entry (no pointer into vram[]: it is compacted).  Dropped
   only when a later upload lands on its VRAM spot or its pixels are freed */
typedef struct { u32 key, wh; const T8Tile *t; const u8 *src; const u16 *rowmap; u32 stamp; void *k8; short x, y, w, h, rowb, lu, lv, px, py; u8 kind, ok; } TMemo;   /* k8: its last 8-bit cel */
/* v25: reserve lookup slots for font glyphs, so moving fighters and
   stage tiles cannot displace their cached image/CCB references. */
#define NFMEMO 16
#define NMEMO (NTMEMO + NFMEMO)
static TMemo tmemo[NMEMO];

static u32 text_epoch;
static void hud36_invalidate(int x,int y,int w,int h);


static void tmemo_drop_rect(int x, int y, int w, int h)
{
  int i;
  hud36_invalidate(x,y,w,h);
  if(x < 896 && x+w > 768 && y < 234 && y+h > 170) text_epoch++;
  for(i = 0; i < NMEMO; i++)
    if(tmemo[i].ok && tmemo[i].px >= x && tmemo[i].px < x + w && tmemo[i].py >= y && tmemo[i].py < y + h) tmemo[i].ok = 0;
}
static void tmemo_drop_src(const u8 *src)
{
  int i; text_epoch++; hud36_invalidate(0,0,1024,512);
  for(i = 0; i < NMEMO; i++) if(tmemo[i].ok && tmemo[i].src == src) tmemo[i].ok = 0;
}
static void tmemo_drop_all(void) { int i; text_epoch++; hud36_invalidate(0,0,1024,512); for(i = 0; i < NMEMO; i++) tmemo[i].ok = 0; }
/* the image at (tpage, us, vs) of size sw x sh: a stage tile (t) or an image region (src...) */
#ifdef RT47_PROFILE
static TMemo *r47_base_tm_get(int tpage, int us, int vs, int sw, int sh)
#else
static TMemo *tm_get(int tpage, int us, int vs, int sw, int sh)
#endif
{
  u32 key = ((u32)tpage << 16) ^ ((u32)us << 8) ^ (u32)vs, wh = ((u32)sw << 16) | (u32)sh;
  u32 hash = key ^ (key >> 7) ^ (key >> 14) ^ (key >> 21) ^ wh ^ (wh >> 7) ^ (wh >> 16);
  int mi = ((tpage & 0x19f) == 0x8c && vs >= 170 && vs < 234)
    ? NTMEMO + (int)(hash & (NFMEMO - 1)) : (int)(hash & (NTMEMO - 1));
  TMemo *m = &tmemo[mi];
  int tx = (tpage & 0xf) * 64, ty = ((tpage >> 4) & 1) * 256, px = tx + us / 2, py = ty + vs;
  VEnt *e;
  if(m->ok && m->key == key && m->wh == wh) { st_tmhit++; return m; }
  st_tmmiss++;
  e = vram_find(px, py);
  if(!e) { st_miss_why[7]++; return 0; }
  m->ok = 0; m->key = key; m->wh = wh; m->px = (short)px; m->py = (short)py; m->t = 0; m->src = 0; m->k8 = 0;
  m->lu = (short)((px - e->x) * 2 + (us & 1)); m->lv = (short)(py - e->y);
  if(e->kind == V_T16)
    {
      const T8Tile *t = t8_find(e->id, m->lu, m->lv);
      if(!t || m->lu != t->u || m->lv != t->v || sw > t->w || T8_BAD_HEIGHT(sh,t)) { st_miss_why[1]++; return 0; }
      m->t = t;
    }
  else if(e->kind == V_RAW || e->kind == V_IMG)
    {
      m->src = e->src; m->rowmap = e->rowmap; m->stamp = e->stamp; m->x = e->x; m->y = e->y; m->w = e->w; m->h = e->h; m->rowb = (short)e->rowb; m->kind = (u8)e->kind;
    }
  else { st_miss_why[3 + (e->kind & 3)]++; return 0; }
  m->ok = 1;
  return m;
}
#ifdef RT47_PROFILE
static TMemo *tm_get(int tpage, int us, int vs, int sw, int sh)
{
  TMemo * result; r47_enter(14); result=r47_base_tm_get(tpage,us,vs,sw,sh); r47_leave(); return result;
}
#endif

static CCB *emit_raw(VEnt *e, int lu, int lv, int sw, int sh, u_short clut, int semi,
                     int x0, int y0, int x1, int y1, int x2, int y2);
static void *c8_last;
static CCB *emit_c8fast(TMemo *m, int sw, int sh, u_short clut, int semi, int x0, int y0, int x1, int y1, int x2, int y2);
/* an image region from its lookup */
static CCB *emit_tm(TMemo *m, int sw, int sh, u_short clut, int semi, int x0, int y0, int x1, int y1, int x2, int y2)
{
  VEnt e;
  CCB *c;
  if(m->k8 && (c = emit_c8fast(m, sw, sh, clut, semi, x0, y0, x1, y1, x2, y2)) != 0) return c;
  e.src = m->src; e.rowmap = m->rowmap; e.stamp = m->stamp; e.x = m->x; e.y = m->y; e.w = m->w; e.h = m->h; e.rowb = m->rowb; e.kind = m->kind;
  e.snap = 0; e.snapb = 0; e.id = 0; e.cref = 0; e.sum1 = e.sum2 = 0;
  c8_last = 0;
  c = emit_raw(&e, m->lu, m->lv, sw, sh, clut, semi, x0, y0, x1, y1, x2, y2);
  m->k8 = c8_last;
  return c;
}

/* ---- 16-bit-path images (text, HUD, effects) as coded 8-bit cels: each
   region keeps its texels as 5-bit slot numbers and rep[], the palette entry
   behind each slot, so a palette change (fades, flashes) only rebuilds a
   32-entry palette, never the pixels.  Regions with more than 31 colours
   stay on the 16-bit path. */
#define NC8 8
#define C8_BUDGET (40 * 1024)
typedef struct { const u8 *src; short lu, lv, w, h; u32 vst; u8 semi, wide; u8 *pix; int rowb, bytes;
                 u8 rep[32]; u16 plut[2][32]; u_short clut[2]; u32 cver[2], pused[2]; u32 used; short next; } C8;
static C8 c8[NC8];
#define C8H 64
static short c8head[C8H];
static int c8_init;
static int c8_key(const u8 *src, int lu, int lv) { u32 k = (u32)src ^ ((u32)lu << 7) ^ ((u32)lv << 15); return (int)((k ^ (k >> 6) ^ (k >> 13)) & (C8H - 1)); }
static void c8_unlink(C8 *k)
{
  short *pp = &c8head[c8_key(k->src, k->lu, k->lv)];
  int i = k - c8;
  while(*pp >= 0 && *pp != i) pp = &c8[*pp].next;
  if(*pp == i) *pp = k->next;
}
static void c8_free(C8 *k) { if(k->src) c8_unlink(k); if(k->pix) { FreeMem(k->pix, k->bytes); c8_bytes -= k->bytes; } k->pix = 0; k->src = 0; }
static const u8 *img_rows(VEnt *e, int *stride);
static void img_done(void);
static C8 *c8_get(VEnt *e, int lu, int lv, int w, int h, int semi)
{
#ifdef RT214_SPCHECK
  int sp214=(rt214_sp(2),0);
#endif
  int i, free_ = -1, x, y, stride = e->w * 2, n;
  C8 *k;
  u8 map[256], rep[32];
  u32 now = (u32)present_count + 1, vst = e->kind == V_IMG ? 0 : e->stamp;
  const u8 *src = e->src;
  u32 audit_start;
  if(ui140_id(e->src)){rt140[9]++;rt_fatal("native UI reached coded conversion");return 0;}
  RT57_C8_REASON(0);
  if(!c8_init) { for(i = 0; i < C8H; i++) c8head[i] = -1; c8_init = 1; }
  for(i = c8head[c8_key(e->src, lu, lv)]; i >= 0; i = c8[i].next)
    {
      k = &c8[i];
      if(k->src == e->src && k->lu == lu && k->lv == lv && k->w == w && k->h == h && k->vst == vst && k->semi == semi)
        { k->used = now; st_c8hit++;if(k->wide)RT57_C8_REASON(2);return k->wide ? 0 : k; }
    }
  audit_start=rt44_clock();
  for(i = 0; i < NC8; i++) if(!c8[i].src) { free_ = i; break; }
  rt57_event(RT57_CODED_BUILD,e->src,stride,lu,lv,w,h,semi?0x100:0,0);
  if(e->kind == V_IMG) { src = img_rows(e, &stride); if(!src){RT57_C8_REASON(4);return 0;} }
  /* new region: count its colours */
  memset(map, 0, sizeof(map));
  n = 0;
  for(y = 0; y < h; y++)
    {
      const u8 *r = VROW(e->rowmap, src, lv + y, stride) + lu;
      for(x = 0; x < w; x++) { u8 v = r[x]; if(v && !map[v]) { if(n == 31) { n = 99; goto counted; } map[v] = (u8)++n; rep[n] = v; } }
    }
counted:
  for(;;)
    {
      int rb = (w + 3) & ~3, need;
      if(rb < 8) rb = 8;
      need = n > 31 ? 0 : rb * h;
      if(free_ >= 0 && c8_bytes + need <= C8_BUDGET) break;
      {
        /* evict the least recently used region not queued for this or the last draw */
        int old = -1; u32 best = 0xffffffffu;
        for(i = 0; i < NC8; i++) if(c8[i].src && c8[i].used + 1 < now && c8[i].used < best) { best = c8[i].used; old = i; }
        if(old < 0) {RT57_C8_REASON(3);if(e->kind == V_IMG) img_done(); rt44_event(2,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | 0x400,0,audit_start,0); return 0; }
        c8_free(&c8[old]);
        if(free_ < 0) free_ = old;
      }
    }
  k = &c8[free_];
  k->src = e->src; k->lu = (short)lu; k->lv = (short)lv; k->w = (short)w; k->h = (short)h; k->vst = vst; k->semi = (u8)semi;
  k->used = now; k->cver[0] = k->cver[1] = 0; k->clut[0] = k->clut[1] = 0xffff; k->pused[0] = k->pused[1] = 0;
  { int b = c8_key(e->src, lu, lv); k->next = c8head[b]; c8head[b] = (short)(k - c8); }
  if(n > 31) {RT57_C8_REASON(2);k->wide = 1; k->pix = 0; st_c8wide++; if(e->kind == V_IMG) img_done(); rt44_event(2,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | 0x200,0,audit_start,0); return 0; }
  k->wide = 0;
  k->rowb = (w + 3) & ~3; if(k->rowb < 8) k->rowb = 8;
  k->bytes = k->rowb * h;
  k->pix = (u8*)AllocMem(k->bytes, MEMTYPE_ANY);
  if(!k->pix) {RT57_C8_REASON(5);c8_unlink(k); k->src = 0; if(e->kind == V_IMG) img_done(); rt44_event(2,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0) | 0x400,0,audit_start,0); return 0; }
  c8_bytes += k->bytes;
  memset(k->rep, 0, sizeof(k->rep));
  for(i = 1; i <= n; i++) k->rep[i] = rep[i];
  for(y = 0; y < h; y++)
    {
      const u8 *r = VROW(e->rowmap, src, lv + y, stride) + lu;
      u8 *d = k->pix + y * k->rowb;
      for(x = 0; x < w; x++) d[x] = map[r[x]];
      for(; x < k->rowb; x++) d[x] = 0;
    }
  st_c8conv++;
  rt44_event(2,e->src,stride,lu,lv,w,h,e->kind | (semi ? 0x100 : 0),0,audit_start,(u32)k->bytes);
  if(e->kind == V_IMG) img_done();
  return k;
}
/* the region's palette for clutid this frame (a second palette the same frame: from the ring) */
static u16 *c8_plut(C8 *k, u_short clutid)
{
  Clut *cl = find_clut(clutid);
  u32 ver = cl ? cl->ver : 0, now = (u32)present_count + 1;
  u16 *pl;
  int i;
  int s_;
  for(s_ = 0; s_ < 2; s_++)
    if(k->clut[s_] == clutid && k->cver[s_] == ver && ver) { k->pused[s_] = now; return k->plut[s_]; }
  s_ = k->pused[0] <= k->pused[1] ? 0 : 1;            /* the older palette slot */
  if(k->pused[s_] == now) { pl = pl_take(); s_ = -1; }
  else pl = k->plut[s_];
  pl[0] = 0;
  for(i = 1; i < 32; i++)
    {
      u16 pc = cl && k->rep[i] ? CLUT_C(cl, k->rep[i]) : 0, o;
      if(!k->rep[i] || pc == 0) o = 0;                 /* PSX: 0x0000 texel is transparent */
      else
        {
          o = psx2rgb(pc);
          if((o & 0x7fff) == 0) o |= 1;                  /* opaque black */
          if(!k->semi) o &= 0x7fff;                      /* P bit = STP only when semi-trans */
        }
      pl[i] = o;
    }
  if(s_ >= 0) { k->clut[s_] = clutid; k->cver[s_] = ver ? ver : 1; k->pused[s_] = now; }
  return pl;
}

/* the lookup's last 8-bit cel, if it is still that region's (no search) */
static CCB *emit_c8fast(TMemo *m, int sw, int sh, u_short clut, int semi, int x0, int y0, int x1, int y1, int x2, int y2)
{
  C8 *k = (C8*)m->k8;
  CCB *c;
  if(m->lu + sw > m->w * 2) sw = m->w * 2 - m->lu;
  if(m->lv + sh > m->h) sh = m->h - m->lv;
  if(!k->pix || k->src != m->src || k->lu != m->lu || k->lv != m->lv || k->w != sw || k->h != sh || k->semi != semi ||
     k->vst != (m->kind == V_IMG ? 0 : m->stamp)) return 0;
  k->used = (u32)present_count + 1; st_c8hit++;
  c = &objc[nobjc]; BG67_MARK(c,0); nobjc = (nobjc + 1) & (NOBJC - 1); nobjc_frame++;
  c->ccb_Flags = CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE;
  c->ccb_NextPtr = 0;
  c->ccb_SourcePtr = (CelData*)k->pix;
  c->ccb_PLUTPtr = c8_plut(k, clut);
  c->ccb_PRE0 = ((u32)(sh - 1) << 6) | PRE0_BPP_8;
  c->ccb_PRE1 = ((u32)(k->rowb / 4 - 2) << 16) | (u32)(sw - 1) | PRE1_TLLSB_PDC0;
  if((x1 - x0 == sw || x1 - x0 == -sw) && (y2 - y0 == sh || y2 - y0 == -sh) && y1 == y0 && x2 == x0)
    {
      c->ccb_XPos = x0 << 16; c->ccb_YPos = y0 << 16;
      c->ccb_HDX = x1 < x0 ? -(1 << 20) : 1 << 20; c->ccb_HDY = 0; c->ccb_VDX = 0; c->ccb_VDY = y2 < y0 ? -(1 << 16) : 1 << 16; c->ccb_HDDX = 0; c->ccb_HDDY = 0;
    }
  else place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  c->ccb_PIXC = semi ? PIXC_STP_AVG : PIXC_OPAQUE;
  px_raw += sw * sh;
  return c;
}

/* a 16-bit image region (text, HUD, effects): its cached cel, copied as a
   queued object cel */
static CCB *emit_raw(VEnt *e, int lu, int lv, int sw, int sh, u_short clut, int semi,
                     int x0, int y0, int x1, int y1, int x2, int y2)
{
  const CCB *p;
  CCB *c;
  if(lu + sw > e->w * 2) sw = e->w * 2 - lu;
  if(lv + sh > e->h) sh = e->h - lv;
  if(sw <= 0 || sh <= 0) return 0;
  {
    C8 *k = c8_get(e, lu, lv, sw, sh, semi);
    c8_last = k;
    if(k)
      {
        c = &objc[nobjc]; BG67_MARK(c,0); nobjc = (nobjc + 1) & (NOBJC - 1); nobjc_frame++;
        c->ccb_Flags = CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE;
        c->ccb_NextPtr = 0;
        c->ccb_SourcePtr = (CelData*)k->pix;
        c->ccb_PLUTPtr = c8_plut(k, clut);
        c->ccb_PRE0 = ((u32)(sh - 1) << 6) | PRE0_BPP_8;
        c->ccb_PRE1 = ((u32)(k->rowb / 4 - 2) << 16) | (u32)(sw - 1) | PRE1_TLLSB_PDC0;
        if(x1 - x0 == sw && y2 - y0 == sh && y1 == y0 && x2 == x0)
          {
            c->ccb_XPos = x0 << 16; c->ccb_YPos = y0 << 16;
            c->ccb_HDX = 1 << 20; c->ccb_HDY = 0; c->ccb_VDX = 0; c->ccb_VDY = 1 << 16;
            c->ccb_HDDX = 0; c->ccb_HDDY = 0;
          }
        else place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
        c->ccb_PIXC = semi ? PIXC_STP_AVG : PIXC_OPAQUE;
        px_raw += sw * sh;
        return c;
      }
  }
#ifdef RT57_AUDIT
  RT57_RAW_REASON(rt57_c8_reason);
#endif
  cc_ahead = 1; p = raw_cel_any(e, lu, lv, sw, sh, clut, semi); cc_ahead = 0;
  if(!p) return 0;
  c = &objc[nobjc]; BG67_MARK(c,0); nobjc = (nobjc + 1) & (NOBJC - 1); nobjc_frame++;
  *c = *p;
  c->ccb_Flags &= ~CCB_LAST; c->ccb_NextPtr = 0;
  place_ccb(c, x0, y0, x1, y1, x2, y2, sw, sh);
  c->ccb_PIXC = semi ? PIXC_STP_AVG : PIXC_OPAQUE;
  px_raw += sw * sh;
  return c;
}
#include "rt_hud147_core.inc"
#ifdef RT201_PSEL
static void g202_flush(void);
#endif
static void queue_cel(u_long *ot, CCB *c)
{
#ifdef RT201_PSEL
  g202_flush();   /* v202: letters waiting to go out as one run go first */
#endif
  if(rt147_capture_cel(ot,c))return;
#ifdef RT43_LEGACY_LISTS
  DirectPrim *d;
  if(nn < NNAT) { rt43_stats[1]++; ncel[nn] = c; nott[nn] = ot; nseq[nn] = ++seqc; nn++; st_direct++; return; }
  d = &direct[ndirect]; ndirect = (ndirect + 1) & (NDIRECT - 1);
  d->tag = 0; d->code = 0xf4; d->f = c; d->kind = 3;
  AddPrim(ot, d);
#else
#ifdef RT163_NATIVE_SUBMIT
  rt43_stats[1]++; submit163_cel(ot,c);
#else
  AddPrim(ot,(void*)((u32)c | 1u));
#endif
#endif
  st_direct++;
}

typedef struct { int x,y,u,v,w,h; } Glyph27;
int rt_text_run(u_long *, const Glyph27 *, int, int, int);
#ifdef RT201_PSEL
/* v202: the select program's printed text is one object per letter and one per shadow, the
   two interleaved. Letters that follow each other on the same page go out as two runs, one
   per palette (shadows, then letters, as their depths ask): one cached picture per line and
   palette instead of a lookup and a CEL per letter (88 a frame held the screen to 21 FPS).
   The runs are sent before any other CEL is queued, and at the end of the frame. */
typedef struct {Glyph27 k[24];int n,cl;} G202;
#define G202_RUNS 6
static G202 g202[G202_RUNS];static int g202_tp,g202_busy,g202_used;static u_long *g202_ot;
static void g202_send(G202 *r)
{
  int i;
  if(!r->n)return;
  if(!rt_text_run(g202_ot,r->k,r->n,g202_tp,r->cl))
    for(i=0;i<r->n;i++)rt_text_run(g202_ot,&r->k[i],1,g202_tp,r->cl);   /* one at a time, as before */
  r->n=0;
}
static void g202_flush(void)
{
  int i;
  if(g202_busy || !g202_used)return;
  g202_busy=1;for(i=0;i<g202_used;i++)g202_send(&g202[i]);g202_used=0;g202_busy=0;   /* in the order they began */
}
#endif
static int native_glyph33(u_long *ot,int tp,int cl,int u,int v,int w,int h,int x0,int y0,int x1,int y2)
{
  Glyph27 g; CCB *c;
  if((tp&0x19f)!=0x8c || v<170 || v+h>240 || u<0 || u+w>256 || w<=0 || h<=0) return 0;
#ifdef RT201_PSEL
  if(x1-x0==w && y2-y0==h){
    G202 *r=0;int i;
    if(g202_used && tp!=g202_tp)g202_flush();   /* (each object has its own table slot: the runs take the first's) */
    for(i=0;i<g202_used;i++)if(g202[i].cl==cl && y0-g202[i].k[0].y<32 && g202[i].k[0].y-y0<32)r=&g202[i];   /* one line per run */
    if(!r || r->n==24){
      if(r || g202_used==G202_RUNS)g202_flush();   /* a full run, or too many palettes */
      if(!g202_used){g202_ot=ot;g202_tp=tp;}
      r=&g202[g202_used++];r->cl=cl;r->n=0;
    }
    {Glyph27 *k=&r->k[r->n++];k->x=x0;k->y=y0;k->u=u;k->v=v;k->w=w;k->h=h;}
    return 1;
  }
  g202_flush();
#endif
  g.x=x0; g.y=y0; g.u=u; g.v=v; g.w=w; g.h=h;
  if(!rt_text_run(ot,&g,1,tp,cl)) return 0;
  c=&objc[(nobjc-1)&(NOBJC-1)];
  if(x1-x0!=w || y2-y0!=h) place_ccb(c,x0,y0,x1,y0,x0,y2,w,h);
  return 1;
}

#ifdef RT201_PSEL
int rt202_glyph(u_long *ot,int tp,int cl,int u,int v,int w,int h,int x,int y){return native_glyph33(ot,tp,cl,u,v,w,h,x,y,x+w,y+h);}
#endif
#ifndef RT45_NATIVE_HUD
/* Persistent HUD text CELs, indexed by asset rather than screen position. */
#define HUD34_N 25
#define HUD34_BYTES 2048
typedef struct { CCB cel; u32 stamp,ver,checked; int tp,cl,u,v,w,h,valid; u32 pixels[HUD34_BYTES/4]; u16 plut[32]; } Hud34;
static Hud34 hud34[HUD34_N];
static void hud36_invalidate(int x,int y,int w,int h)
{
  int i,px,py; Hud34 *a;
  for(i=0;i<HUD34_N;i++) { a=&hud34[i]; if(!a->valid) continue;
    px=(a->tp&15)*64+a->u/2; py=((a->tp>>4)&1)*256+a->v;
    if(px<x+w && px+(a->w+2)/2>x && py<y+h && py+a->h>y) a->valid=0;
  }
}
int rt_hud34(u_long *ot,int id,int tp,int cl,int x,int y,int u,int v,int w,int h)
{
  Hud34 *a; TMemo *m; Clut *pal; CCB *c; int rb,i,j,k,n,ix,bpp; u8 map[256],*dst; const u8 *src;
  if(id<0 || id>=HUD34_N || w<=0 || h<=0 || nobjc_frame>=NOBJC) return 0;
  a=&hud34[id];
  if(a->valid && a->tp==tp && a->cl==cl && a->u==u && a->v==v && a->w==w && a->h==h) {
    if(a->checked==clut_ver) goto cached;
    pal=find_clut((u_short)cl); if(pal && a->ver==pal->ver) { a->checked=clut_ver; goto cached; }
  }
  m=tm_get(tp,u,v,w,h); pal=find_clut((u_short)cl);
  if(!m || !pal || m->kind!=V_RAW || !m->src || m->lu<0 || m->lv<0 || m->lu+w>m->w*2 || m->lv+h>m->h) return 0;
  a->stamp=m->stamp; a->ver=pal->ver; a->checked=clut_ver; a->tp=tp; a->cl=cl; a->u=u; a->v=v; a->w=w; a->h=h; a->valid=-1;
  memset(map,0,sizeof(map)); memset(a->plut,0,sizeof(a->plut)); n=0;
  for(j=0;j<h;j++) { src=VROW(m->rowmap,m->src,m->lv+j,m->w*2)+m->lu;
    for(i=0;i<w;i++) { ix=src[i]; if(!ix || !CLUT_C(pal,ix) || map[ix]) continue; if(n==31) goto failed; k=map[ix]=++n; a->plut[k]=psx2rgb(CLUT_C(pal,ix))&0x7fff; if(!a->plut[k]) a->plut[k]=1; }
  }
  bpp=n<=15?4:8; rb=bpp==4?((w+7)/8)*4:(w+3)&~3; if(rb<8) rb=8; if(rb*h>HUD34_BYTES) goto failed;
  memset(a->pixels,0,rb*h);
  for(j=0;j<h;j++) { src=VROW(m->rowmap,m->src,m->lv+j,m->w*2)+m->lu; dst=(u8*)a->pixels+j*rb;
    for(i=0;i<w;i++) { k=map[src[i]]; if(bpp==8) dst[i]=k; else if(i&1) dst[i/2]|=k; else dst[i/2]|=k<<4; }
  }
  memset(&a->cel,0,sizeof(CCB)); a->cel.ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE;
  a->cel.ccb_SourcePtr=(CelData*)a->pixels; a->cel.ccb_PLUTPtr=a->plut; a->cel.ccb_PRE0=((u32)(h-1)<<6)|(bpp==4?PRE0_BPP_4:PRE0_BPP_8); a->cel.ccb_PRE1=((u32)(rb/4-2)<<(bpp==4?PRE1_WOFFSET8_SHIFT:PRE1_WOFFSET10_SHIFT))|(w-1)|PRE1_TLLSB_PDC0;
  a->cel.ccb_HDX=1<<20; a->cel.ccb_VDY=1<<16; a->cel.ccb_PIXC=PIXC_OPAQUE; a->valid=1; hud36_build++; goto submit;
failed: hud36_fail++; return 0;
cached: if(a->valid<0) return 0; hud36_hit++;
submit:
  c=&objc[nobjc]; BG67_MARK(c,0); nobjc=(nobjc+1)&(NOBJC-1); nobjc_frame++; *c=a->cel; c->ccb_XPos=x*65536; c->ccb_YPos=y*65536; queue_cel(ot,c); return 1;
}

#else
static void hud36_invalidate(int x,int y,int w,int h) { (void)x; (void)y; (void)w; (void)h; }
#endif
#include "rt_text164.inc"
#include "rt_hud45.inc"
#include "rt_hud47.inc"
#include "rt_hud147_state.inc"

/* an unflipped textured quad (HUD sprites and bars, mkscore.c): x,y W x H
   showing texels u,v w x h of an 8-bit page */
int rt_quad(u_long *ot, int tpage, int clut, int semi, int x, int y, int W, int H, int u, int v, int w, int h)
{
  int tx = (tpage & 0xf) * 64, ty = ((tpage >> 4) & 1) * 256, px, py;
  VEnt *e;
  CCB *c;
  if(!semi && native_glyph33(ot,tpage,clut,u,v,w,h,x,y,x+W,y+H)) return 1;
#ifdef RT_HIDE_FONT
  if((tpage & 0x19f)==0x8c && v>=170 && v<234) return 1;
#endif
  if(nobjc_frame >= NOBJC || ((tpage >> 7) & 3) != 1 || w <= 0 || h <= 0 || W <= 0 || H <= 0) return 0;
  (void)tx; (void)ty; (void)px; (void)py; (void)e;
  {
    TMemo *m = tm_get(tpage, u, v, w, h);
    if(!m || m->t) return 0;
    c = emit_tm(m, w, h, (u_short)clut, semi, x, y, x + W, y, x, y + H);
  }
  if(!c) return 0;
  queue_cel(ot, c);
  return 1;
}

#ifdef RT54_NATIVE_BLOOD
#ifdef RT55_TWO_BIT
#ifdef RT55_REFERENCE4
#include "native_blood55_ref4.h"
#else
#ifdef RT160_COLD
#include "cold160_native_blood55_data.h"
#else
#include "native_blood55_data.h"
#endif
#endif
#else
#ifdef RT160_COLD
#include "cold160_native_blood54_data.h"
#else
#include "native_blood54_data.h"
#endif
#endif
#else
#include "native_blood39.h"
#endif
/* magic, calls, submitted, direct lookups, shared hits/builds, private builds,
   retains/releases, frames checked, live checks, failures, assertions,
   rejected keys, peak palette refs, preparation time/worst/calls, packed bytes,
   reserved */
volatile u32 rt54_blood[20]={0x56353442,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,sizeof(blood39_words),0};
#ifdef RT55_TWO_BIT
volatile u32 rt55_blood[5]={0x56353542,BLOOD55_BITS,BLOOD55_BITS==2?8:16,3,1};
#else
volatile u32 rt55_blood[5]={0x56353542,4,16,14,0};
#endif
extern volatile unsigned long rt41_stats[7];
#ifdef RT54_NATIVE_BLOOD
#include "rt_blood54.inc"
#endif

/* The compressed source remains in the game bank for exceptional fallbacks. */
int rt_blood41_source(const void *img, int w, int h)
{
  extern const unsigned char blood_anims[];
  u32 offset = (u32)img - (u32)blood_anims;
  int lo = 0, hi = sizeof(blood41_sources) / sizeof(blood41_sources[0]);
  int count = hi, frame;
  if(offset < blood41_sources[0].source ||
     offset > blood41_sources[count - 1].source) return 0;
  while(lo < hi)
    {
      int mid = lo + (hi - lo) / 2;
      if(blood41_sources[mid].source < offset) lo = mid + 1;
      else hi = mid;
    }
  if(lo == count || blood41_sources[lo].source != offset) return 0;
  frame = blood41_sources[lo].frame;
  return blood39_frames[frame].w == w && blood39_frames[frame].h == h;
}

/* key is the offset of an OIMGTBL in the original blood_anims bank. */
#ifndef RT54_NATIVE_BLOOD
static int blood54_legacy_draw(u_long *ot, u32 key, int x, int y, int sx, int sy,
               int flip, int w, int h, int clut)
{
  static const u8 slots[32] = {
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
    16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
  };
  static CCB nodes[BLOOD39_POOL];
  static u16 palettes[BLOOD39_POOL][32];
#ifndef RT41_LEGACY_CACHE
  static struct { u16 clut, valid; u32 version; u16 colors[32]; } palette_cache[4];
#endif
  extern volatile unsigned long rt41_stats[7];
  int lo = 0, count = sizeof(blood39_frames) / sizeof(blood39_frames[0]);
  int hi = count, i, slot, x0, x1, y0, y2;
  CCB *c;
  Clut *pal;
#ifdef RT41_FORCE_BLOOD_FALLBACK
  return 0;
#endif
  while(lo < hi)
    {
      int mid = lo + (hi - lo) / 2;
      if(blood39_frames[mid].key < key) lo = mid + 1;
      else hi = mid;
    }
  if(lo == count || blood39_frames[lo].key != key ||
     blood39_frames[lo].w != w || blood39_frames[lo].h != h) return 0;
  pal = find_clut((u_short)clut);
  if(!pal) return 0;
  slot = blood39_cursor;
  for(i = 0; i < BLOOD39_POOL && blood39_owner[slot]; ++i)
    slot = (slot + 1) % BLOOD39_POOL;
  if(i == BLOOD39_POOL) return 0;
  blood39_owner[slot] = ot;
  blood39_cursor = (slot + 1) % BLOOD39_POOL;
  c = &nodes[slot];
#ifndef RT41_LEGACY_CACHE
  if(pal->ver && !pal->fsrc)
    {
      int memo = (clut ^ (clut >> 10)) & 3;
      if(!palette_cache[memo].valid || palette_cache[memo].clut != (u16)clut ||
         palette_cache[memo].version != pal->ver)
        {
          build_plut(palette_cache[memo].colors, slots, pal, 1);
          palette_cache[memo].clut = (u16)clut;
          palette_cache[memo].version = pal->ver;
          palette_cache[memo].valid = 1;
          rt41_stats[5]++;
        }
      else rt41_stats[6]++;
      /* Each pending CCB owns a copy, including across later palette changes. */
      memcpy(palettes[slot], palette_cache[memo].colors, sizeof(palettes[slot]));
    }
  else
#endif
    {
      build_plut(palettes[slot], slots, pal, 1);
      rt41_stats[5]++;
    }
  c->ccb_Flags = CEL_FLAGS;
  c->ccb_NextPtr = 0;
  c->ccb_SourcePtr = (CelData *)&blood39_words[blood39_frames[lo].offset / 4];
  c->ccb_PLUTPtr = palettes[slot];
  c->ccb_PRE0 = ((u32)(h - 1) << 6) | PRE0_BPP_6;
  c->ccb_PRE1 = (u32)(w - 1) | PRE1_TLLSB_PDC0;
  c->ccb_PIXC = PIXC_OPAQUE;
  x0 = (flip & 1) ? x + sx : x;
  x1 = (flip & 1) ? x : x + sx;
  y0 = (flip & 2) ? y + sy : y;
  y2 = (flip & 2) ? y : y + sy;
  place_ccb(c, x0, y0, x1, y0, x0, y2, w, h);
  queue_cel(ot, c);
  return 1;
}
#endif
int rt_blood39(u_long *ot, u32 key, int x, int y, int sx, int sy,
               int flip, int w, int h, int clut)
{
  int result;
#ifdef RT54_TIMING
  u32 start=m_now(),elapsed;
#endif
#ifdef RT47_PROFILE
  r47_enter(2);
#endif
  rt54_blood[1]++;
  { extern int rt209_noblood; if(rt209_noblood) return 1; }   /* v209, v248: the settings: no blood */
#if defined(RT54_NATIVE_BLOOD) && defined(RT210_BLOOD)
  result=blood210_draw(ot,key,x,y,sx,sy,flip,w,h,clut);
#elif defined(RT54_NATIVE_BLOOD)
  result=blood54_draw(ot,key,x,y,sx,sy,flip,w,h,clut);
#else
  result=blood54_legacy_draw(ot,key,x,y,sx,sy,flip,w,h,clut);
#endif
  rt54_blood[2]+=(u32)result;
#ifdef RT47_PROFILE
  r47_leave();
#endif
#ifdef RT54_TIMING
  elapsed=m_now()-start;rt54_blood[15]+=elapsed;rt54_blood[17]++;
  if(elapsed>rt54_blood[16])rt54_blood[16]=elapsed;
#endif
  return result;
}


#ifdef RT44_NATIVE_EFFECTS
#include "native_effect44_data.h"
/* magic, native preparations, direct submissions, legacy allocations, checks, failures */
volatile u32 rt44_effects[6] = { 0x5634344e,0,0,0,0,0 };

int rt_effect44_source(const void *image,int w,int h)
{
  int i;
#ifdef RT160_COLD
  extern const u8 FINFITE1_IMG[],FINHIM1_IMG[],FINHER1_IMG[];
  static const u8 *sources[3]={FINFITE1_IMG,FINHIM1_IMG,FINHER1_IMG};
  for(i=0;i<3;i++)if(image==sources[i] && w==fx44_records[i].w && h==fx44_records[i].h)return i+1;
#else
  u32 offset=(u32)image-(u32)fight_fx_anims;
  if(offset<fx44_sources[0] || offset>fx44_sources[2])return 0;
  for(i=0;i<3;i++)if(offset==fx44_sources[i] && w==fx44_records[i].w && h==fx44_records[i].h)return i+1;
#endif
  return 0;
}

#ifdef RT44_CHECK_NATIVE
static u32 fx44_bits(const u8 *row,int *bit,int count)
{
  u32 value=0;
  while(count--)
    {
      value=(value<<1) | ((row[*bit>>3]>>(7-(*bit&7)))&1);
      (*bit)++;
    }
  return value;
}

static void fx44_check(int index,const u8 *original,const u8 *packed,const u16 *plut,Clut *pal)
{
  extern u8 *rt_unbetter(u8 *,u8 *,int);
  static u8 reference[FX44_MAX_PIXELS];
  static u32 checked[3],version[3];
  const CelRec *record=&fx44_records[index];
  int y,stride=(record->w+3)&~3,offset=0;
  int encoded;
  original=rt160_legacy_image(original);
  encoded=(original[0] | (original[1]<<8) | (original[2]<<16))-4;
  if(checked[index] && version[index]==pal->ver) return;
  encoded=encoded+encoded/3-(original[3]>>6);
  if(rt_unbetter((u8*)original+4,reference,encoded)-reference!=stride*record->h)
    { rt44_effects[5]++; rt_fatal("announcement decode extent mismatch"); }
  for(y=0;y<record->h;y++)
    {
      const u8 *row=packed+offset;
      int bit=8,x=0;
      offset+=(row[0]+2)*4;
      while(x<record->w)
        {
          int type=(int)fx44_bits(row,&bit,2),count;
          u32 repeated=0;
          if(type==0) { type=2; count=record->w-x; }
          else count=(int)fx44_bits(row,&bit,6)+1;
          if(type==3) repeated=fx44_bits(row,&bit,6);
          if(count>record->w-x)
            { rt44_effects[5]++; rt_fatal("announcement packed row overflow"); }
          while(count--)
            {
              u32 ix=type==1 ? fx44_bits(row,&bit,6) : type==2 ? 0 : repeated;
              u32 source_index=reference[y*stride+x];
              u16 pc=CLUT_C(pal,source_index),color=psx2rgb(pc)&0x7fff;
              u16 expected=pc ? (color ? color : 1) : 0;
              if(ix!=source_index || ix>31 || plut[ix]!=expected)
                { rt44_effects[5]++; rt_fatal("announcement pixel or palette mismatch"); }
              x++;
            }
        }
    }
  checked[index]=1; version[index]=pal->ver; rt44_effects[4]++;
}
#endif

#ifdef RT47_PROFILE
static int r47_base_rt_effect44_draw(u_long *ot,const void *image,int x,int y,int sx,int sy,
                     int flip,int w,int h,int clut)
#else
int rt_effect44_draw(u_long *ot,const void *image,int x,int y,int sx,int sy,
                     int flip,int w,int h,int clut)
#endif
{
  static CCB nodes[FX44_POOL];
  static u16 palettes[FX44_POOL][32];
  int index=rt_effect44_source(image,w,h)-1,slot=fx44_cursor,i;
  Clut *pal;
  const CelRec *record;
  const u8 *pixels;
  CCB *c;
#ifdef RT44_FORCE_FALLBACK
  return 0;
#endif
  /* Mirrored source cropping retains its original renderer path. */
  if(index<0 || flip) return 0;
  pal=find_clut((u_short)clut);
  if(!pal || CLUT_C(pal,0)) return 0;
  for(i=0;i<FX44_POOL && fx44_owner[slot];i++) slot=(slot+1)&(FX44_POOL-1);
  if(i==FX44_POOL) return 0;
  fx44_owner[slot]=ot; fx44_cursor=(slot+1)&(FX44_POOL-1);
  record=&fx44_records[index];
  pixels=(const u8*)fx44_words+(((u32)record->o_hi<<16)|record->o_lo);
  memcpy(palettes[slot],cel_plut(record,(u_short)clut),sizeof(palettes[slot]));
  c=&nodes[slot];
  c->ccb_Flags=CEL_FLAGS; c->ccb_NextPtr=0;
  c->ccb_SourcePtr=(CelData*)pixels; c->ccb_PLUTPtr=palettes[slot];
  c->ccb_PRE0=((u32)(h-1)<<6)|PRE0_BPP_6;
  c->ccb_PRE1=(u32)(w-1)|PRE1_TLLSB_PDC0;
  c->ccb_PIXC=PIXC_OPAQUE;
  place_ccb(c,x,y,x+sx,y,x,y+sy,w,h);
#ifdef RT44_CHECK_NATIVE
  fx44_check(index,(const u8*)image,pixels,palettes[slot],pal);
#endif
  queue_cel(ot,c); rt44_effects[2]++;
  return 1;
}
#ifdef RT47_PROFILE
int rt_effect44_draw(u_long *ot,const void *image,int x,int y,int sx,int sy,
                     int flip,int w,int h,int clut)
{
  int result; r47_enter(3); result=r47_base_rt_effect44_draw(ot,image,x,y,sx,sy,flip,w,h,clut); r47_leave(); return result;
}
#endif

#endif

/* v214: is this an 'MK3C' sprite stub? Read byte by byte: an image can start at an odd address,
   and the console's ARM60 stops the program on an unaligned word load (the emulators don't). */
int rt214_mk3c(const void *p){const unsigned char *b=(const unsigned char*)p;return b[0]=='M'&&b[1]=='K'&&b[2]=='3'&&b[3]=='C';}
#include "rt_sprite46.inc"
#include "rt_stage68.inc"
#include "rt_stage72.inc"
#if defined(RT215_ALSC) && defined(RT206_FPSCLOCK)
static volatile int rt215_dirty;static void rt215_apply(void);
#endif
#include "rt_grave127.inc"
#if defined(RT215_ALSC) && defined(RT206_FPSCLOCK)
/* v215 test discs: A while paused switches line super clipping. The cached scenery CELs keep
   their flags, so they are all rebuilt on the next frame. */
void rt215_toggle(void){rt215_alsc^=CCB_ALSC;rt215_dirty=1;}
static void rt215_apply(void)
{
  int i;
  rt215_dirty=0;
  if(grave143_cels)for(i=0;i<GRAVE127_GROUPS_CAP;i++)grave143_cels[i].cel.ccb_SourcePtr=0;
  bg150_invalidate();
}
#endif
#ifdef RT245_KAHN
#include "rt_sk245.inc"
#endif
#ifdef RT198_PIT
#include "rt_pit198.inc"
#endif
#ifdef RT172_KNOCK
/* v172: the Soul Chamber and the Balcony share one texture level (ARTSOUL.BIN).
   Their banks cannot both be resident, so one slot, sized for the larger,
   holds either: the Balcony (the larger) at the slot start, the Soul 16
   bytes in, so every cache keyed by the bank's address sees a change and each
   address always holds the same bank. Disc reads fill whole 2 KiB blocks, so
   the slot is sized in blocks. */
static unsigned char *slot172;static long slot172_size;static int slot172_which=-1;
static const char *const files172[2]={KNOCK_LEVEL_FILE,KNOCK_B_FILE};
#ifdef RT182_KNOCK
/* v182: the Street's bank (B) is 20 KB smaller than the Subway's (A). While B is
   loaded the slot's unused tail goes back to the heap; going back to A (a new
   match) frees the rest and takes a full slot again. */
static long slot182_full,slot182_live;
volatile u32 rt182_slot[6]={0x534c3832};   /* magic, tail returns, regrows, tail bytes, regrow failures */
#endif
#ifdef RT182_KNOCK
/* v184: while the Street (B) is loaded, the slot's unused tail is a private
   reserve for process slabs, used only when the heap cannot give one.  Nothing
   else ever lands there, so before the Subway (A) is read back the reserve's
   slabs only need to be free (process184_tail_release).  [0] magic [1] tail
   bytes [2] slabs given [3] most in use [4] releases */
static u8 *tail184;static long tail184_bytes;static u32 tail184_used;
volatile u32 rt184_tail[6]={0x54313834};
void *rt184_tail_slab(unsigned long bytes)
{
  int k,n;
  if(!tail184 || !bytes)return 0;
  n=(int)(tail184_bytes/(long)bytes);if(n>32)n=32;
  for(k=0;k<n;k++)if(!(tail184_used&(1u<<k))){
    u32 c=0,m;tail184_used|=1u<<k;rt184_tail[2]++;
    for(m=tail184_used;m;m&=m-1)c++;if(c>rt184_tail[3])rt184_tail[3]=c;
    memset(tail184+(u32)k*bytes,0,bytes);return tail184+(u32)k*bytes;}
  return 0;
}
int rt184_in_tail(const void *p){return tail184 && (const u8*)p>=tail184 && (const u8*)p<tail184+tail184_bytes;}
void rt184_tail_free(const void *p,unsigned long bytes){if(rt184_in_tail(p) && bytes)tail184_used&=~(1u<<(u32)(((const u8*)p-tail184)/(long)bytes));}
#endif
static const unsigned char *slot172_fill(int balcony,long *n)
{
  unsigned char *d;
  long got;
#ifdef RT182_KNOCK
  if(!balcony && tail184){
    extern int process184_tail_release(void);
    if(!process184_tail_release())rt_fatal("v184 process in the knock slot reserve");
    tail184=0;tail184_bytes=0;tail184_used=0;rt184_tail[4]++;
  }
#ifndef RT184_LEND
#define RT184_LEND 0   /* v184: the slot keeps its size on the Street (v182 lent the tail to the heap for the per-palette fade processes, now one process) */
#endif
#if RT184_LEND
  if(!balcony && slot182_live && slot182_live<slot182_full){
    extern void process161_trim(void);
    process161_trim();
    if(t8_pl){FreeMem(t8_pl,t8_pl_bytes);t8_pl=0;}
    {int k;for(k=0;k<NCLUT;k++)if(!cluts[k].used && cluts[k].c){FreeMem(cluts[k].c,cluts[k].cap*2);cluts[k].c=0;cluts[k].cap=0;}}   /* released palettes' colour arrays */   /* the Street's tile palettes: remade for the Subway's bank below */
    {unsigned char *tailbase=slot172;
    /* the scenery CEL tables are cleared at every bank switch anyway: give them
       back too (they follow the slot in memory) and make them again after it */
    if(grave143_cels){FreeMem(grave143_cels,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);FreeMem(grave143_pal,sizeof(Grave143Pal)*GRAVE206_PSCAP);grave143_cels=0;grave143_pal=0;}
    FreeMem(slot172,slot182_live);slot172=(unsigned char*)AllocMem(slot182_full,MEMTYPE_ANY);
    if(!slot172){
      /* palette colour arrays made during the Street rounds may sit in the lent
         tail: hold the old slot's start, move them out, then try again */
      u8 *lo=tailbase,*hi=tailbase+slot182_full;void *hold=AllocMem(slot182_live,MEMTYPE_ANY);int k;
      for(k=0;k<NCLUT;k++){Clut *c=&cluts[k];
        if(c->c && (u8*)c->c>=lo && (u8*)c->c<hi){u16 *m=(u16*)AllocMem(c->cap*2,MEMTYPE_VRAM);
          if(m && ((u8*)m<lo || (u8*)m>=hi)){memcpy(m,c->c,c->cap*2);FreeMem(c->c,c->cap*2);c->c=m;rt182_slot[5]++;}
          else if(m)FreeMem(m,c->cap*2);}}
      if(hold)FreeMem(hold,slot182_live);
      slot172=(unsigned char*)AllocMem(slot182_full,MEMTYPE_ANY);
    }
    if(!slot172){rt182_slot[4]++;
#ifdef RT182_MEMLOG
      rt182_mem[0]=(u32)tailbase;rt182_mem[1]=(u32)slot182_full;
#endif
      mem_report("v182 slot");rt_fatal("v182 stage bank slot regrow");}
    slot172_size=slot182_full;slot182_live=slot182_full;rt182_slot[2]++;
    if(!grave143_cels){
      grave143_pal=(Grave143Pal*)AllocMem(sizeof(Grave143Pal)*GRAVE206_PSCAP,MEMTYPE_ANY);
      grave143_cels=(Grave143Cel*)AllocMem(sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP,MEMTYPE_ANY);
      if(!grave143_pal || !grave143_cels)rt_fatal("v182 scenery CEL tables");
      memset(grave143_pal,0,sizeof(Grave143Pal)*GRAVE206_PSCAP);memset(grave143_cels,0,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);
    }}
  }
#endif
#endif
  d=slot172+(balcony?0:16);
  got=rt_read_disc_file(files172[balcony],d,slot172_size-(balcony?0:16));
#ifdef RT182_KNOCK
  if(balcony && got>0){
    long keep=(got+2047)&~2047L;
    if(!slot182_full)slot182_full=slot172_size;
    if(RT184_LEND && keep+4096<=slot172_size){FreeMem(slot172+keep,slot172_size-keep);rt182_slot[3]=(u32)(slot172_size-keep);slot172_size=keep;rt182_slot[1]++;}
    else if(!RT184_LEND && keep+4096<=slot172_size){tail184=slot172+keep;tail184_bytes=slot172_size-keep;tail184_used=0;rt184_tail[1]=(u32)tail184_bytes;}
    slot182_live=slot172_size;
  }
#endif
  if(got<=0)rt_fatal("v172 stage bank read");
  rt44_file(files172[0],d,(u32)got);rt57_file(files172[0],d,(u32)got);
  *n=got;slot172_which=balcony;return d;
}
const unsigned char *rt172_first_load(long *n)
{
  long a=rt_disc_file_size(files172[0]),b=rt_disc_file_size(files172[1]);
  if(a<=0 || b<=0)rt_fatal("v172 stage bank files");
  a=(a+2047)&~2047L;b=(b+2047)&~2047L;
  slot172_size=a+16>b?a+16:b;
  slot172=(unsigned char*)AllocMem(slot172_size,MEMTYPE_ANY);
#ifdef RT182_MEMLOG
  {MemInfo d_;AvailMem(&d_,MEMTYPE_DRAM);rt182_mem[2]=rt182_seq;rt182_mem[3]=(u32)(d_.minfo_SysFree+d_.minfo_TaskFree);}
#endif
  if(!slot172){mem_report("v172 slot");rt_fatal("v172 stage bank slot");}
  return slot172_fill(0,n);
}
static const unsigned char *rt172_swap_file(int balcony)
{
  extern const unsigned char *rt172_set_level_file(const unsigned char *,long);
  long n=0;const unsigned char *d;
  if(!slot172){rt_find_file(files172[0]);}
  if(slot172_which==balcony)return slot172+(balcony?0:16);
  d=slot172_fill(balcony,&n);
  return rt172_set_level_file(d,n);
}
#endif
#ifdef RT172_KNOCK
volatile u32 rt172[12]={0x4b313732};   /* magic, bank switches, current (0 Soul, 1 Balcony), holds, hold frames */
u32 rt172_free(void){MemInfo d,v;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);return (u32)(d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree);}
/* v172: switch the stage bank (Soul <-> Balcony) and attach it. */
void rt172_use_bank(int mod)
{
  const Stage172Desc *want=mod==KNOCK_MOD_B?&KNOCK_DESC_B:&KNOCK_DESC_A;
  const u8 *data;
  if(want==rt172_stg && t8_blob)return;
  if(want->groups>GRAVE127_GROUPS_CAP)rt_fatal("v172 group cap");
  data=rt172_swap_file(want==&KNOCK_DESC_B);
  rt172_stg=want;rt172[1]++;rt172[2]=want==&KNOCK_DESC_B;
  if(grave143_cels){memset(grave143_cels,0,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);memset(grave143_pal,0,sizeof(Grave143Pal)*GRAVE206_PSCAP);}grave206_ps_for=0;
  if(grave127_palette)memset(grave127_palette,0,sizeof(Grave127Palette)*GRAVE127_PALS);
  t8_init(data+4+12*((const u32*)data)[0]);
}
#endif
#ifdef RT201_PSEL
/* v201: after the character select screen. Its objects are gone (the caller cleared the lists);
   drop its palettes and cells, forget its tiles and give back its bank so the arena's
   level file loads into the same room. */
void rt201_text_open(void),rt201_text_close(void);
void rt201_before_psel(void){rt172_stg=&psel201_desc;rt201_text_open();}
void rt201_after_psel(void)
{
  extern void rt_release_file(const char *);
  rt172_stg=&RT201_ARENA_DESC;
  rt201_text_close();
#ifdef RT196_BGLOCK
  bg196_baked=bg196_last=0;bg196_still=0;   /* v202: the select picture is not the arena's */
#endif
  {extern void process161_trim(void);process161_trim();}
  if(grave143_cels){memset(grave143_cels,0,sizeof(Grave143Cel)*GRAVE127_GROUPS_CAP);memset(grave143_pal,0,sizeof(Grave143Pal)*GRAVE206_PSCAP);}grave206_ps_for=0;
  if(grave127_palette)memset(grave127_palette,0,sizeof(Grave127Palette)*GRAVE127_PALS);
  bg150_invalidate();
  t8_blob=0;
  rt_release_file("ATTRACT\\ARTPSEL.BIN");
}
#endif
#include "rt_shadow138.inc"
#ifdef RT47_PROFILE
static int r47_base_rt_obj(u_long *ot, int x, int y, int scx, int scy, int flip, int u, int v, int w, int h, int tpage, int clut, const void *img)
#else
int rt_obj(u_long *ot, int x, int y, int scx, int scy, int flip, int u, int v, int w, int h, int tpage, int clut, const void *img)
#endif
{
  CCB *c;
  int hf = flip & 1, vf = (flip >> 1) & 1, sw, sh, us, vs, x0, y0, x1, y2, unit = scx == w && scy == h;
#ifdef RT45_NATIVE_HUD
  if(!flip && (v==0 || v==41) && ((tpage^control_floor_tpage)&0x19f)==0)
    {
      int asset=hud45_region(u,v,w,h);
      if(asset) { rt_hud45_draw(ot,asset,tpage,clut,x,y,scx,scy,0,0); return 1; }
    }
#endif

#ifdef RT60_NATIVE
  if(w==78 && h==70 && toasty60_queue(ot,img,tpage,u,v,w,h,clut,x,y,scx,scy,flip))return 1;
#endif
  /* SetUVWH (mkobj.c), then draw_prim's texel origin for a flipped corner */
  sw = w; sh = h; us = u; vs = v;
  if(hf && --us < 0) { us = 0; sw--; }
  if(vf && --vs < 0) { vs = 0; sh--; }
  if(us + sw > 255) sw--;
  if(vs + sh > 255) sh--;
  if(sw <= 0 || sh <= 0) return 0;
  us += hf; vs += vf;
  x0 = hf ? x + scx : x; x1 = hf ? x : x + scx;
  y0 = vf ? y + scy : y; y2 = vf ? y : y + scy;
  if(native_glyph33(ot,tpage,clut,us,vs,sw,sh,x0,y0,x1,y2)) return 1;
#ifdef RT_FPS
  if((tpage & 0x19f) == 0x8c && v >= 170 && v < 234) {
    m_font++;
#ifdef RT_HIDE_FONT
    return 1;
#endif
  }
#endif
  if(nobjc_frame >= NOBJC) return 0;
  if(img && rt214_mk3c(img) && cel_ready())   /* v214: bytes: an image can start at an odd address */
    {
      /* a fighter frame converted ahead of time */
      u32 id = (((u32)((const u8*)(img))[4]<<24)|((u32)((const u8*)(img))[5]<<16)|((u32)((const u8*)(img))[6]<<8)|((const u8*)(img))[7]);
      const u8 *src;
      const CelRec *r = cel_get(id, &src);
      /* v238: an upside-down fighter (Cyrax's helicopter coming down): the primitive's height is one row less
         than the picture's; the cel is drawn whole. He was refused here and never seen */
      if(r && sh == r->h - 1 && h == r->h) sh = r->h;
      if(!r || sh != r->h) { st_directmiss++; st_miss_why[0]++; return 0; }
      if(sw > r->w) sw = r->w;
      c = &objc[nobjc]; BG67_MARK(c,0); nobjc = (nobjc + 1) & (NOBJC - 1); nobjc_frame++;
      c->ccb_Flags = CEL_FLAGS;
      c->ccb_SourcePtr = (CelData*)src;
      c->ccb_PLUTPtr = cel_plut_id(id, r, (u_short)clut);
      c->ccb_PRE0 = ((u32)(sh - 1) << 6) | CEL_BPP(id);
      c->ccb_PRE1 = (u32)(sw - 1) | PRE1_TLLSB_PDC0;
      c->ccb_PIXC = 0x1F001F00u;
      if(unit)
        {
          /* one texel per pixel (the PSX stretches a texel or so when the
             half-pixel fix trims the width; the cel is drawn as it is) */
          c->ccb_XPos = x0 << 16; c->ccb_YPos = y0 << 16;
          c->ccb_HDX = hf ? -(1 << 20) : 1 << 20; c->ccb_HDY = 0;
          c->ccb_VDX = 0; c->ccb_VDY = vf ? -(1 << 16) : 1 << 16;
          c->ccb_HDDX = 0; c->ccb_HDDY = 0;
        }
      else place_ccb(c, x0, y0, x1, y0, x0, y2, sw, sh);   /* scaled by the cel engine */
      px_p6 += sw * sh; st_cel++;
    }
  else
    {
      TMemo *m;
      const T8Tile *t;
      if(!unit) { st_miss_why[8]++; return 0; }
      if(((tpage >> 7) & 3) != 1) { st_miss_why[9]++; return 0; }   /* scaled: primitive path */
#ifdef RT66_CULL
      if(rt66_outside(x,y,scx,scy))return 1;
#endif
      m = tm_get(tpage, us, vs, sw, sh);
      if(!m) { st_directmiss++; return 0; }
      if(!m->t)
        {
          c = emit_tm(m, sw, sh, (u_short)clut, 0, x0, y0, x1, y0, x0, y2);
          if(!c) { st_directmiss++; return 0; }
          queue_cel(ot, c);
          return 1;
        }
      t = m->t;
      {
        int k = T8IDX(t);
        c = &objc[nobjc]; BG67_MARK(c,(k==0 || k==13)?2:1); nobjc = (nobjc + 1) & (NOBJC - 1); nobjc_frame++;
        c->ccb_Flags = CEL_FLAGS;
#ifdef RT68_OCCLUDE
        occ68_tile[c-objc]=k;
#endif
#ifdef RT68_LINECLIP
        /* ALSC is supported; ACSC (whole-cel super clipping) stays off. */
        c->ccb_Flags|=CCB_ALSC;
        rt68_clip[3]++;
        if(x0<0 || x0+sw>320)rt68_clip[4]++;
#endif
        c->ccb_SourcePtr = (CelData*)(t8_pixels(t));
        c->ccb_PLUTPtr = t8_plut(k < T8MAX ? k : T8MAX - 1, t->rep, (u_short)clut);
#ifdef RT68_KEY
        /* Software-only CCB tail; no MapCel/FastMapCel is used on these nodes. */
        c->ccb_Width=k;c->ccb_Height=bg68_last_ver;
        rt68_keys[1]++;
#endif
        c->ccb_PRE0 = ((u32)(sh - 1) << 6) | T216_BPP(t);
        c->ccb_PRE1 = (u32)(sw - 1) | PRE1_TLLSB_PDC0;
        c->ccb_PIXC = 0x1F001F00u;
        place_ccb(c, x0, y0, x1, y0, x0, y2, sw, sh);
        px_t16 += sw * sh;
      }
    }
  queue_cel(ot, c);
  return 1;
}
#ifdef RT47_PROFILE
int rt_obj(u_long *ot, int x, int y, int scx, int scy, int flip, int u, int v, int w, int h, int tpage, int clut, const void *img)
{
  int result; r47_enter(0); result=r47_base_rt_obj(ot,x,y,scx,scy,flip,u,v,w,h,tpage,clut,img); r47_leave(); return result;
}
#endif



/* V164: rt_text_run has stopped with rt_fatal() before doing any work since
   the native-only text conversion, so its cache, palette memo and the 7 KiB
   FONT_7/FONT_15 index table were linked but unreachable. Production keeps the
   fatal guard and the counters; RT164_LEGACY_TEXT_BODY restores the old body.
   The index table is still compiled for the text reference checks. */
#if defined(RT164_LEGACY_TEXT_BODY) || defined(RT42_TEXT_CHECK) || defined(RT48_CHECK) || defined(RT52_CHECK)
#include "native_font30.h"
#endif
/* magic, calls, builds, hits, texels, palettes, checks, failures, time, worst */
volatile u32 rt42_stats[10] = { 0x56343253, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#ifndef RT42_LEGACY_TEXT
static u16 (*text42_pluts)[16];
static void text159_reserve(void)
{
  if(!text42_pluts){text42_pluts=(u16(*)[16])rt156_alloc(NOBJC*16*sizeof(u16));rt159[9]=NOBJC*16*sizeof(u16);}
}
#endif
#ifndef RT164_LEGACY_TEXT_BODY
int rt_text_run(u_long *ot, const Glyph27 *key, int n, int tpage, int clut)
{
  (void)ot;(void)key;(void)n;(void)tpage;(void)clut;
#ifdef RT201_TEXT_PROBE
  rt_debug("text tp%x cl%x n%d u%d v%d x%d y%d",tpage,clut,n,key[0].u,key[0].v,key[0].x,key[0].y);
#endif
  S255(rt42_stats[1]++);rt114[3]++;
#ifdef RT74_OFF
  return 1;   /* v209: release builds leave the text out (counted) rather than stop the game */
#endif
  rt_fatal("legacy text used in native-only test");return 0;
}
#else
#ifdef RT201_PSEL
#define NTEXT27 48   /* v201: the select screen prints one run per letter; the slots live only while it shows */
#else
#define NTEXT27 1
#endif
#define NG27 24
#define TEXT27_MAX 16384
typedef struct { Glyph27 key[NG27]; int n,tpage,clut,bytes; u32 ver,epoch,used; u8 *pix; u16 plut[32]; u16 stride,height; CCB cel; } Text27;
#ifdef RT201_PSEL
static Text27 *text27;
static int text27bytes;
void rt201_text_open(void)
{
  if(!text27){text27=(Text27*)AllocMem(NTEXT27*sizeof(Text27),MEMTYPE_ANY|MEMTYPE_FILL);if(!text27)rt_fatal("v201 text slots");}
}
void rt201_text_close(void)
{
  int i;if(!text27)return;
  for(i=0;i<NTEXT27;i++)if(text27[i].pix)FreeMem(text27[i].pix,text27[i].bytes);
  FreeMem(text27,NTEXT27*sizeof(Text27));text27=0;text27bytes=0;
#ifndef RT42_LEGACY_TEXT
  if(text42_pluts){FreeMem(text42_pluts,NOBJC*16*sizeof(u16));text42_pluts=0;rt159[9]=0;}   /* the per-CEL text palettes too */
#endif
}
#else
static Text27 text27[NTEXT27];
static int text27bytes;
#endif
#define TEXT34_HINTS 1024   /* v202: was 256; single-glyph runs collided there, each miss scanning every slot */
static unsigned char text34_hint[TEXT34_HINTS];
#ifndef RT42_LEGACY_TEXT
static const u16 *text42_palette(Clut *pal, u32 *mask)
{
  static struct { Clut *owner; u32 version,mask; int valid; u16 colors[16]; } memo[8];
  static int cursor;
  int slot, i;
  if(!pal->text42_slot)
    {
      slot = cursor; cursor = (cursor + 1) & 7;
      if(memo[slot].owner && memo[slot].owner->text42_slot == slot + 1)
        memo[slot].owner->text42_slot = 0;
      memo[slot].owner = pal;
      memo[slot].valid = 0;
      pal->text42_slot = (u16)(slot + 1);
    }
  slot = pal->text42_slot - 1;
  if(!memo[slot].valid || memo[slot].version != pal->ver)
    {
      memo[slot].mask = 0;
      memo[slot].colors[0] = 0;
      for(i = 1; i < 16; ++i)
        {
          u16 pc = CLUT_C(pal,i), color = psx2rgb(pc) & 0x7fff;
          memo[slot].colors[i] = pc ? (color ? color : 1) : 0;
          if(pc) memo[slot].mask |= 1u << i;
        }
      memo[slot].version = pal->ver;
      memo[slot].valid = 1;
      S255(rt42_stats[5]++);
    }
  *mask = memo[slot].mask;
  return memo[slot].colors;
}
#endif

#ifdef RT42_TEXT_CHECK
static void text42_check(const Text27 *entry, const Glyph27 *key, int n,
                         Clut *pal, const u16 *submitted_plut)
{
  static u8 reference[TEXT27_MAX];
  u16 colors[16];
  int i,j,y,l = entry->cel.ccb_XPos / 65536, t = entry->cel.ccb_YPos / 65536;
  int bytes = entry->stride * entry->height;
  memset(reference,0,bytes);
  colors[0] = 0;
  for(j = 1; j < 16; ++j)
    {
      u16 pc = CLUT_C(pal,j), color = psx2rgb(pc) & 0x7fff;
      colors[j] = pc ? (color ? color : 1) : 0;
    }
  for(i = n - 1; i >= 0; --i)
    for(y = 0; y < key[i].h; ++y)
      for(j = 0; j < key[i].w; ++j)
        {
          int ix = font143_index(key[i].v - 170 + y,key[i].u + j);
          int x = key[i].x - l + j, row = key[i].y - t + y;
          u8 *pixel = &reference[row * entry->stride + x / 2];
          if(ix && colors[ix])
            {
              if(x & 1) *pixel = (*pixel & 0xf0) | ix;
              else *pixel = (*pixel & 15) | (ix << 4);
            }
        }
  S255(rt42_stats[6]++);
  if(memcmp(reference,entry->pix,bytes) || memcmp(colors,submitted_plut,sizeof(colors)))
    {
      S255(rt42_stats[7]++);
      rt_fatal("text cache validation failed");
    }
}
#endif

#ifdef RT47_PROFILE
static int r47_base_rt_text_run(u_long *ot, const Glyph27 *key, int n, int tpage, int clut)
#else
int rt_text_run(u_long *ot, const Glyph27 *key, int n, int tpage, int clut)
#endif
{
#ifdef RT42_TIMING
  u32 text_start=m_now(), elapsed;
#endif
  int i,j,y,l,t,r,b,rb,bytes,slot=-1;
  u32 now=(u32)present_count+1;
  Clut *pal=find_clut((u_short)clut);
  Text27 *a; CCB *c; Glyph27 local[NG27]; int ox,oy; u32 hash,cache_ver; int hint,cache_clut;
#ifndef RT42_LEGACY_TEXT
  const u16 *live_plut;
#endif
#ifndef RT201_PSEL
  rt114[3]++;
#ifdef RT74_OFF
  return 1;   /* v209: as above */
#endif
  rt_fatal("legacy text used in native-only test");return 0;
#else
  rt114[3]++;   /* v201: the select screen's text is drawn by the old text path, while its slots exist */
#ifdef RT201_TEXT_SKIP
  return 1;   /* test: no text work at all */
#endif
  if(!text27)rt_fatal("legacy text used in native-only test");
#endif
  S255(rt42_stats[1]++);
  if(n<1 || n>NG27) { rt29_s=11; return 0; }
#ifdef RT57_AUDIT
  {
    u32 shape=(u32)tpage;int index;
    for(index=0;index<n;index++) {
      shape=mix(shape,(u32)(key[index].x-key[0].x));shape=mix(shape,(u32)(key[index].y-key[0].y));
      shape=mix(shape,(u32)key[index].u|((u32)key[index].v<<16));shape=mix(shape,(u32)key[index].w|((u32)key[index].h<<16));
    }
    rt57_file("LINKED\\FONT.BIN",native_font30,sizeof(native_font30));
    rt57_event(RT57_CODED_TEXT,native_font30,n,key[0].u,key[0].v,key[0].w,key[0].h,(int)shape,clut);
  }
#endif
  ox=key[0].x; oy=key[0].y;
  if(!pal) { rt29_s=12; return 0; }
  if(nobjc_frame>=NOBJC) { rt29_s=13; return 0; }
  for(i=0;i<n;i++) { local[i]=key[i]; local[i].x-=ox; local[i].y-=oy; } key=local;
#ifdef RT42_LEGACY_TEXT
  cache_clut=clut; cache_ver=pal->ver;
#else
  cache_clut=0;
  live_plut=text42_palette(pal,&cache_ver);
#endif
  hash=mix(mix((u32)tpage,(u32)cache_clut),cache_ver);
  if(n==1) { hash=mix(hash,(u32)local[0].u | ((u32)local[0].v<<16)); hash=mix(hash,(u32)local[0].w | ((u32)local[0].h<<16)); }   /* v202: spread like longer runs */
  else for(i=0;i<n;i++) { hash=mix(hash,(u32)local[i].x); hash=mix(hash,(u32)local[i].y); hash=mix(hash,(u32)local[i].u | ((u32)local[i].v<<16)); hash=mix(hash,(u32)local[i].w | ((u32)local[i].h<<16)); }
  hint=(int)(hash&(TEXT34_HINTS-1)); i=(int)text34_hint[hint]-1;
  if(i>=0) { a=&text27[i]; if(a->n==n && a->tpage==tpage && a->clut==cache_clut && a->ver==cache_ver && rt_same(a->key,key,n*sizeof(Glyph27))) { slot=i; S255(rt42_stats[7]++); goto ready; } else S255(rt42_stats[8]++); }
  for(i=0;i<NTEXT27;i++) {
    a=&text27[i];
    if(a->n==n && a->tpage==tpage && a->clut==cache_clut && a->ver==cache_ver && a->key[0].u==key[0].u && a->key[0].v==key[0].v && rt_same(a->key,key,n*sizeof(Glyph27))) {   /* v202: word compare */
      slot=i; goto ready;
    }
    if(a->used+1<now && (slot<0 || a->used<text27[slot].used)) slot=i;
    if(!a->n && !a->used) slot=i;
  }
  if(slot<0) { rt29_s=15; return 0; }
  l=r=key[0].x; t=b=key[0].y;
  for(i=0;i<n;i++) {
    const Glyph27 *k=&key[i];
    if(k->w<=0 || k->h<=0 || k->v<170 || k->v+k->h>240 || k->u<0 || k->u+k->w>256) { rt29_s=14; return 0; }
    if(k->x<l) l=k->x; if(k->y<t) t=k->y; if(k->x+k->w>r) r=k->x+k->w; if(k->y+k->h>b) b=k->y+k->h;
  }
  text32_w=r-l; text32_h=b-t; text32_stride=text32_bytes=0;
  if(r<=l || b<=t) { rt29_s=19; return 0; }
  rb=(((r-l)+7)/8)*4; if(rb<8) rb=8; text32_stride=rb;
  if(rb>0x7fffffff/(b-t)) { rt29_s=16; return 0; }
  bytes=rb*(b-t); text32_bytes=bytes;
  if(bytes>TEXT27_MAX) { rt29_s=16; return 0; }
  if(r-l>2048 || b-t>1024 || rb/4-2>255) { rt29_s=20; return 0; }
  a=&text27[slot]; a->n=0;
  if(a->bytes<bytes) {
    if(text27bytes-a->bytes+bytes>65536) { rt29_s=17; return 0; }
    if(a->pix) FreeMem(a->pix,a->bytes);
    text27bytes-=a->bytes; a->bytes=0;
    a->pix=(u8*)AllocMem(bytes,MEMTYPE_CEL); if(!a->pix) { rt29_s=18; return 0; }
    a->bytes=bytes; text27bytes+=bytes;
  }
  memset(a->pix,0,bytes);
  a->stride=(u16)rb; a->height=(u16)(b-t);
  memset(a->plut,0,sizeof(a->plut));
#ifdef RT42_LEGACY_TEXT
  for(j=1;j<16;j++) { u16 pc=CLUT_C(pal,j); if(pc) { u16 col=psx2rgb(pc)&0x7fff; a->plut[j]=col?col:1; } }
  S255(rt42_stats[5]++);
#else
  memcpy(a->plut,live_plut,16*sizeof(u16));
#endif
  S255(rt42_stats[2]++);
  /* OT draws newest first: composite in reverse submission order. */
  for(i=n-1;i>=0;i--) {
    const Glyph27 *k=&key[i];
    S255(rt42_stats[4]+=k->w*k->h);
    for(y=0;y<k->h;y++) {

      u8 *dst=a->pix+(k->y-t+y)*rb;
      for(j=0;j<k->w;j++) { int ix=font143_index(k->v-170+y,k->u+j), dx=k->x-l+j; if(ix && a->plut[ix]) { if(dx&1) dst[dx/2]=(dst[dx/2]&0xf0)|ix; else dst[dx/2]=(dst[dx/2]&15)|(ix<<4); } }
    }
  }
  memcpy(a->key,key,n*sizeof(Glyph27)); a->n=n; a->tpage=tpage; a->clut=cache_clut; a->ver=cache_ver; a->epoch=text_epoch;
  memset(&a->cel,0,sizeof(CCB));
  a->cel.ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE;
  a->cel.ccb_SourcePtr=(CelData*)a->pix; a->cel.ccb_PLUTPtr=a->plut;
  a->cel.ccb_PRE0=((u32)(b-t-1)<<6)|PRE0_BPP_4;
  a->cel.ccb_PRE1=((u32)(rb/4-2)<<PRE1_WOFFSET8_SHIFT)|(r-l-1)|PRE1_TLLSB_PDC0;
  a->cel.ccb_XPos=l*65536; a->cel.ccb_YPos=t*65536; a->cel.ccb_HDX=1<<20; a->cel.ccb_VDY=1<<16; a->cel.ccb_PIXC=PIXC_OPAQUE;
  rt29_a++;
  goto submit;
ready:
  rt29_k++;
  S255(rt42_stats[3]++);
#ifdef RT_FPS
  m_text_hit++;
#endif
submit:
#ifdef RT201_TEXT_SKIP2
  return 1;   /* test: look up, but don't submit */
#endif
  text34_hint[hint]=(unsigned char)(slot+1);
  a=&text27[slot]; a->used=now;
  c=&objc[nobjc]; BG67_MARK(c,0); *c=a->cel;
#ifndef RT42_LEGACY_TEXT
  text159_reserve();
  memcpy(text42_pluts[nobjc],live_plut,sizeof(text42_pluts[nobjc]));
  c->ccb_PLUTPtr=text42_pluts[nobjc];
#endif
#ifdef RT42_TEXT_CHECK
  text42_check(a,key,n,pal,(const u16 *)c->ccb_PLUTPtr);
#endif
  nobjc=(nobjc+1)&(NOBJC-1); nobjc_frame++;
  c->ccb_XPos+=ox*65536; c->ccb_YPos+=oy*65536;
#ifndef RT201_TEXT_NODRAW
  queue_cel(ot,c);
#endif
#ifdef RT_FPS
  m_font+=n; m_merge+=n-1;
#endif
#ifdef RT42_TIMING
  elapsed=m_now()-text_start;
  S255(rt42_stats[8]+=elapsed);
  if(elapsed>rt42_stats[9]) rt42_stats[9]=elapsed;
#endif
  return 1;
}
#ifdef RT47_PROFILE
int rt_text_run(u_long *ot, const Glyph27 *key, int n, int tpage, int clut)
{
  int result; r47_enter(1); result=r47_base_rt_text_run(ot,key,n,tpage,clut); r47_leave(); return result;
}
#endif
#endif /* RT164_LEGACY_TEXT_BODY */


#include "rt_announce52.inc"
#include "rt_combo48.inc"

#ifndef RT43_LEGACY_LISTS
#define NSLOT43 320
/* v214: the flattened order is only for the SPORT cache, background copies and queue checks */
#if !defined(RT163_NATIVE_SUBMIT) || defined(RT67_CACHE) || defined(RT_BGCOPY) || defined(RT43_QUEUE_CHECK)
#ifdef RT47_PROFILE
static int r47_base_rt43_order(u_long *ot,u_long *lim,void **order)
#else
static int rt43_order(u_long *ot,u_long *lim,void **order)
#endif
{
#ifdef RT163_NATIVE_SUBMIT
  int count,i;submit163_floor(ot,lim);count=submit163_order(ot,lim,order);
#else
  static short head[NSLOT43], next[NQ];
  static u8 stamp[NSLOT43], generation;
  int i,k,lo=NSLOT43,hi=-1,count=0;
  if(++generation==0)
    {
      memset(stamp,0,sizeof(stamp));
      generation=1;
    }
  for(i=0;i<nq;i++)
    if(q[i].p && q[i].ot>=ot && q[i].ot<lim)
      {
        int slot=(int)(q[i].ot-ot);
        if(stamp[slot]!=generation)
          { stamp[slot]=generation; head[slot]=-1; }
        next[i]=head[slot]; head[slot]=(short)i;
        if(slot<lo) lo=slot;
        if(slot>hi) hi=slot;
        if(floor_bottom(q[i].p)>=240 && floor8())
          flr_top=((FloorPrim*)q[i].p)->y0<0?0:((FloorPrim*)q[i].p)->y0;
      }
  for(k=lo;k<=hi;k++)
    if(stamp[k]==generation)
      for(i=head[k];i>=0;i=next[i]) order[count++]=q[i].p;
#endif
#ifdef RT43_QUEUE_CHECK
  {
    /* Independent insertion ordering, including each native pointer marker. */
    static void *reference[NQ];
    static u_long *slots[NQ];
    int nref=0,j;
    for(i=0;i<nq;i++)
      if(q[i].p && q[i].ot>=ot && q[i].ot<lim) {
#ifdef RT163_NATIVE_SUBMIT
        int left=q[i].tail?(int)(q[i].link>>16):1;
        CCB *c=q[i].tail?(CCB*)((u32)q[i].p&~1u):0;
        /* Insert the run backwards: each later insertion precedes its peers. */
        static void *run[NQ];int at;
        for(at=0;at<left;at++){run[at]=c?(void*)((u32)c|1u):q[i].p;if(c)c=c->ccb_NextPtr;}
        for(at=left-1;at>=0;at--) {
#endif
          j=nref;
          while(j>0 && slots[j-1]>=q[i].ot)
            {reference[j]=reference[j-1];slots[j]=slots[j-1];j--;}
#ifdef RT163_NATIVE_SUBMIT
          reference[j]=run[at];
#else
          reference[j]=q[i].p;
#endif
          slots[j]=q[i].ot;nref++;
#ifdef RT163_NATIVE_SUBMIT
        }
#endif
      }
    rt43_stats[7]++;
    if(nref!=count || memcmp(reference,order,count*sizeof(*order)))
      { rt43_stats[8]++; rt_fatal("native queue order mismatch"); }
  }
#endif
  return count;
}
#ifdef RT47_PROFILE
static int rt43_order(u_long *ot,u_long *lim,void **order)
{
  int result; r47_enter(9); result=r47_base_rt43_order(ot,lim,order); r47_leave(); return result;
}
#endif
#endif

#endif

#ifdef RT43_QUEUE_CHECK
static void rt43_expect(int valid)
{
  if(!valid) { rt43_stats[8]++; rt_fatal("native queue self-test failed"); }
}

static void rt43_selftest(void)
{
  static u_long table_a[NSLOT43],table_b[NSLOT43];
  static u32 primitive[NQ+1],mode=DRMODE_MAGIC;
  static CCB native[4];
  static void *order[NQ];
  int i,count;
  void *native_a=(void*)((u32)&native[0] | 1u);
  void *native_b=(void*)((u32)&native[1] | 1u);
  ClearOTag(table_a,NSLOT43); ClearOTag(table_b,NSLOT43);
  AddPrim(table_a+3,&primitive[0]);
  AddPrim(table_a+1,&primitive[1]);
  queue_cel(table_a+3,(CCB*)&native[0]);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(count==3 && order[0]==&primitive[1] && order[1]==native_a && order[2]==&primitive[0]);
  AddPrim(table_a+1,&primitive[0]);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(count==3 && order[0]==&primitive[0] && order[1]==&primitive[1] && order[2]==native_a);
  AddPrim(table_b+1,&primitive[2]);
  queue_cel(table_b+2,(CCB*)&native[1]);
  ClearOTag(table_a+1,2);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(count==1 && order[0]==native_a && nn==2);
  count=rt43_order(table_b,table_b+NSLOT43,order);
  rt43_expect(count==2 && order[0]==&primitive[2] && order[1]==native_b);
  ClearOTag(table_a,NSLOT43);
  count=rt43_order(table_b,table_b+NSLOT43,order);
  rt43_expect(count==2 && nn==1);
  for(i=0;i<300;i++) ClearOTag(table_a,NSLOT43);
  AddPrim(table_b+2,&primitive[2]);
  count=rt43_order(table_b,table_b+NSLOT43,order);
  rt43_expect(count==2 && order[0]==&primitive[2] && order[1]==native_b);
  ClearOTag(table_b,NSLOT43);
  for(i=0;i<NQ;i++) AddPrim(table_a+2,&primitive[0]);
  queue_cel(table_a+1,(CCB*)&native[0]);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(nq==2 && count==2 && order[0]==native_a && order[1]==&primitive[0]);
  ClearOTag(table_a,NSLOT43);
  for(i=0;i<NQ;i++) AddPrim(table_a+1,&primitive[i]);
  AddPrim(table_a+1,&primitive[NQ]);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(nq==NQ && count==NQ && order[0]==&primitive[NQ-1] && rt43_stats[10]==1);
  ClearOTag(table_a,NSLOT43);
  AddPrim(table_a,&mode); AddPrim(table_a,&mode);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(count==2 && order[0]==&mode && order[1]==&mode);
  ClearOTag(table_a,NSLOT43);
#ifdef RT163_NATIVE_SUBMIT
  queue_cel(table_a+3,&native[0]);queue_cel(table_a+3,&native[1]);
  AddPrim(table_a+3,&primitive[0]);
  queue_cel(table_a+3,&native[2]);queue_cel(table_a+3,&native[3]);
  count=rt43_order(table_a,table_a+NSLOT43,order);
  rt43_expect(nq==3 && count==5 && order[0]==(void*)((u32)&native[3]|1u) &&
    order[1]==(void*)((u32)&native[2]|1u) && order[2]==&primitive[0] &&
    order[3]==native_b && order[4]==native_a);
  AddPrim(table_b+2,&primitive[1]);ClearOTag(table_a+3,1);
  count=rt43_order(table_b,table_b+NSLOT43,order);
  rt43_expect(count==1 && order[0]==&primitive[1] && nn==0);
  ClearOTag(table_b,NSLOT43);
  {CCB *many=(CCB*)AllocMem((NQ+1)*sizeof(CCB),MEMTYPE_CEL|MEMTYPE_FILL);int at;
    rt43_expect(many!=0);
    for(at=0;at<NQ;at++)queue_cel(table_a+4,many+at);
    count=rt43_order(table_a,table_a+NSLOT43,order);
    rt43_expect(nq==1 && count==NQ && order[0]==(void*)((u32)(many+NQ-1)|1u) &&
      order[NQ-1]==(void*)((u32)many|1u));
    queue_cel(table_a+4,many+NQ);
    rt43_expect(rt43_stats[10]==2 && nn==NQ);
    ClearOTag(table_a,NSLOT43);FreeMem(many,(NQ+1)*sizeof(CCB));
  }
#ifdef RT206_QPEAK
  {int at;for(at=1;at<20;at++)rt163[at]=0;}
#else
  {int at;for(at=1;at<24;at++)rt163[at]=0;}
#endif
#endif
  nq=nn=notabs=0; qgen8=1; st_lists=0; nobjc_frame=0;
  for(i=1;i<13;i++) rt43_stats[i]=0;
  st_direct=0;
}
#endif

#ifdef RT163_NATIVE_SUBMIT
#include "rt_submit163_draw.inc"
#endif
#include "rt_occlusion68.inc"
#include "rt_background67.inc"
#include "rt_grave131_oracle.inc"
#include "rt_floor133_oracle.inc"
#include "rt_shadow138_oracle.inc"
#include "rt_mixed138_oracle.inc"
#include "rt_ui140_oracle.inc"
#include "rt_bar151_oracle.inc"
#include "rt_state159_oracle.inc"
#include "rt_pool156_oracle.inc"

#ifdef RT47_PROFILE
static void r47_base_draw_from(u_long *ot)
#else
static void draw_from(u_long *ot)
#endif
{
#ifndef RT74_OFF
  u32 t0 = GetVBLCount();   /* v211: debug statistic only: two timer-device calls (~0.2 ms) a frame */
#endif
  unsigned long ph = rt_phase;
  int i, j, n, end;
  QEnt *v;
  OTab *tab = 0;
#ifdef RT_FPS
  u32 order_start = m_now(),order_elapsed;
#endif
  rt_phase_mark(7);
  for(i = 0; i < notabs; i++)
    if(ot >= otabs[i].base - 1 && ot < otabs[i].base + otabs[i].n) { tab = &otabs[i]; break; }
  {
    /* bucket by slot (q[] is in add order: prepending gives newest first) */
    #define NSLOT 320
#ifdef RT43_LEGACY_LISTS
    static short head[NSLOT], nxt[NQ + NNAT];
#endif
    u_long *lim = tab ? tab->base + tab->n : ot + NSLOT;
    int k, lo = NSLOT, hi = -1;
    if(lim > ot + NSLOT) lim = ot + NSLOT;
#ifdef RT43_LEGACY_LISTS
    for(i = 0; i < nq; i++)                       /* the slots in use */
      if(q[i].p && q[i].ot >= ot && q[i].ot < lim)
        { int sl = (int)(q[i].ot - ot); if(sl < lo) lo = sl; if(sl > hi) hi = sl; }
    for(i = 0; i < nn; i++)
      if(nott[i] >= ot && nott[i] < lim)
        { int sl = (int)(nott[i] - ot); if(sl < lo) lo = sl; if(sl > hi) hi = sl; }
    for(k = lo; k <= hi; k++) head[k] = -1;
    for(i = j = n = 0; i < nq || j < nn; )
      {
        int sl;
        if(j >= nn || (i < nq && qseq[i] < nseq[j]))
          {
            if(!q[i].p || q[i].ot < ot || q[i].ot >= lim) { i++; continue; }
            sl = (int)(q[i].ot - ot);
            if(floor_bottom(q[i].p)>=240 && floor8()) flr_top = ((FloorPrim*)q[i].p)->y0<0?0:((FloorPrim*)q[i].p)->y0;
            nxt[i] = head[sl]; head[sl] = (short)i; n++; i++;
          }
        else
          {
            if(nott[j] >= ot && nott[j] < lim)
              { sl = (int)(nott[j] - ot); nxt[NQ + j] = head[sl]; head[sl] = (short)(NQ + j); n++; }
            j++;
          }
      }
#endif
    frame_no++; stat_miss = stat_missbytes = stat_fail = stat_same = 0;
#ifdef RT166_VDL
    vdl166_drawn=vdl166_level;   /* this frame is drawn with the CLUTs of this fade level */
#endif
#ifdef RT138_FADE_BENCH
    grave138_force_fades();
#endif
    npool = 0;
    {
#if defined(RT163_NATIVE_SUBMIT) && !defined(RT67_CACHE) && !defined(RT_BGCOPY)
#ifdef RT212_QFAST
      submit212_floor(ot,lim);
#else
      submit163_floor(ot,lim);
#endif
#ifdef RT43_QUEUE_CHECK
      {static void *reference163[NQ];rt43_order(ot,lim,reference163);}
#endif
      rt43_stats[3]++;
#ifdef RT_FPS
      order_elapsed=m_now()-order_start;m_order+=order_elapsed;
#endif
      cur_tpage=0;
      submit163_draw(ot,lim);
      cel_flush();buffer_bgcopied=frame_bg=0;bg_last=0;
    }
#else
      /* the frame in draw order */
      static void *ord[NQ + NNAT];
      int no = 0, nbg, skip;
      u32 sig;
#ifdef RT67_CACHE
      int bg67_prefix;
#endif
#ifdef RT43_LEGACY_LISTS
      for(k = lo; k <= hi; k++)
        for(i = head[k]; i >= 0; i = nxt[i]) ord[no++] = i < NQ ? q[i].p : (void*)((u32)ncel[i - NQ] | 1);   /* bit 0: a queued cel */
#else
      no=rt43_order(ot,lim,ord);
#endif
      rt43_stats[3]++; rt43_stats[4]+=no;
#ifdef RT_FPS
      order_elapsed=m_now()-order_start;
      m_order+=order_elapsed;
#ifdef RT43_TIMING
      rt43_stats[5]+=order_elapsed;
      if(order_elapsed>rt43_stats[6]) rt43_stats[6]=order_elapsed;
#endif
#endif
      /* the background run: clear, stage tiles, floor (and the mode prims
         between them) up to the first other prim; its fingerprint */
#ifdef RT67_CACHE
#ifdef RT68_OCCLUDE
      occ68_prepare(ord,no);
#endif
      bg67_prefix=bg67_prepare(ord,no);
#endif
      nbg = bg_item >= 0 ? bg_prefix(ord, no, &sig) : 0; sig = nbg ? sig : 0;
      skip = nbg && sig == bg_baked && buffer_bgcopied;
      if(skip)
        {
          if(clear_queued) { WaitIO(clear_io); clear_queued = 0; }   /* the copy is in */
          st_bgskip++;
        }
      cur_tpage = 0;
      for(k = 0; k < no; k++)
        {
#ifdef RT67_CACHE
          if(k<bg67_prefix) {
            if(!((u32)ord[k]&1u) && prim_type(ord[k])==T_MODE)draw_prim(ord[k]);
            continue;
          }
#endif
          if(k < nbg && skip) { int t = prim_type(ord[k]); if(t == T_MODE || t == T_FLOOR) draw_prim(ord[k]); continue; }
          if((u32)ord[k] & 1)
            {
              CCB *c = (CCB*)((u32)ord[k] & ~1u);
              c->ccb_Flags &= ~CCB_LAST; c->ccb_NextPtr = 0;
              if(blast) blast->ccb_NextPtr = c; else bfirst = c;
              blast = c;
#ifdef RT_FPS
  m_cels++;
#endif
            }
          else draw_prim(ord[k]);
        }
      cel_flush();
      buffer_bgcopied = 0;
      frame_bg = skip || (nbg && sig == bg_baked);   /* next buffer: copy the background */
      /* camera still two frames running: bake this background into screen 2 */
      if(sig == bg_last) bg_still++; else bg_still = 0;
      if(nbg && sig != bg_baked && bg_still >= 2 && bg_item >= 0)
        {
          Item keep = cur_bitmap;
#ifdef RT_FPS
          u32 bake_start = m_now();
#endif
          cur_bitmap = bg_item;
          npool = 0; cur_tpage = 0;
          {
            GrafCon gc; Rect rc;
            cel_flush();
            SetFGPen(&gc, 0);
            rc.rect_XLeft = 0; rc.rect_YTop = 0; rc.rect_XRight = 320; rc.rect_YBottom = BG_ROWS;
            FillRect(bg_item, &gc, &rc);
          }
          baking = 1;
          for(k = 0; k < nbg; k++)
            {
              int t = prim_type(ord[k]);
              if(t == T_FLOOR || t == T_BLK) continue;   /* floor live; the bitmap is already black */
              draw_prim(ord[k]);
            }
          cel_flush();
          baking = 0;
          cur_bitmap = keep;
#ifdef RT_FPS
          m_bake += m_now() - bake_start;
#endif
          bg_baked = sig; st_bake++;
          frame_bg = 1;
        }
      bg_last = nbg ? sig : 0;
    }
#endif
#ifdef RT196_MEASURE
    {extern volatile u32 rt196[16];if(flr_top!=999){if(flr_top<=176)rt196[5]++;if(flr_top<(int)rt196[6])rt196[6]=flr_top;if(flr_top>(int)rt196[7])rt196[7]=flr_top;}}
#endif
    flr_top = 999;
  }
#ifdef RT59_FIXTURE
  loading59_fixture();
#endif
  nobjc_frame = 0;
#ifdef RT60_FIXTURE
  toasty60_fixture();
#endif
  st_draws++; st_nn += nn;
#ifdef RT43_LEGACY_LISTS
  st_nq += nq;
#else
#ifdef RT163_NATIVE_SUBMIT
#ifdef RT214_QTAB
  {int k;Q214_EACH(k)if(q[k].p && !q[k].tail)st_nq++;}
#else
  {int k;for(k=0;k<nq;k++)if(q[k].p && !q[k].tail)st_nq++;}
#endif
#else
  st_nq += nq-nn;
#endif
#endif
#ifndef RT74_OFF
  draw_ms += GetVBLCount() - t0;
#endif
  rt_phase_mark((int)ph);
}
#ifdef RT47_PROFILE
static void draw_from(u_long *ot)
{
  r47_enter(20); r47_base_draw_from(ot); r47_leave();
}
#endif


void DrawOTag(u_long *p) { draw_from(p); }
int  mod_DrawOTag(u_long *p) {
#ifdef RT201_PSEL
  g202_flush();
#endif
  draw_from(p); return 0; }
void DrawPrim(void *p) { draw_prim(p); cel_flush(); }
int  DrawSync(int mode) { (void)mode; return 0; }

/* ------------------------------------------------------------ misc PSX */

DRAWENV *SetDefDrawEnv(DRAWENV *env, int x, int y, int w, int h) { setRECT(&env->clip, x, y, w, h); return env; }
DISPENV *SetDefDispEnv(DISPENV *env, int x, int y, int w, int h) { setRECT(&env->disp, x, y, w, h); return env; }
DRAWENV *PutDrawEnv(DRAWENV *env) { return env; }
DISPENV *PutDispEnv(DISPENV *env) { return env; }
void SetDispMask(int mask) { (void)mask; }
int  ResetGraph(int mode) { (void)mode; return 0; }

#ifdef RT65_DEFER_PIT
/* New cache epoch: stop CEL reads, remove uploads/cache keys into the old
   overlay, then allow the loader to release it. Never free live objects. */
void rt_pit65_forget(const void *a,const void *b)
{
  int i,j;u32 lo=(u32)a,hi=(u32)b;
  cel_flush();tmemo_drop_all();
  for(i=j=0;i<nvram;i++) {
    if((u32)vram[i].src>=lo && (u32)vram[i].src<hi)vent_free(&vram[i]);
    else vram[j++]=vram[i];
  }
  nvram=j;grid_dirty=1;
  for(i=0;i<NC8;i++)if((u32)c8[i].src>=lo && (u32)c8[i].src<hi)c8_free(&c8[i]);
  for(i=0;i<NCC;i++)if(cc[i].ccb && (u32)cc[i].src>=lo && (u32)cc[i].src<hi)cc_free(i);
  for(i=0;i<NFC;i++)if(fc[i].blk && (u32)fc[i].key>=lo && (u32)fc[i].key<hi) {
    if(fc[i].ref)rt_fatal("Pit fatality frame still referenced");
    fc_drop(i);
  }
  if((u32)dec_src>=lo && (u32)dec_src<hi){dec_src=0;dec_out=0;}
  rt65_pit[14]++;
}
#ifdef RT65_LIFECYCLE
volatile u32 rt65_lifecycle_mem[20]={0x5636354d,0};
void rt_pit65_memory_snapshot(void)
{
  MemInfo d,v;u32 n=rt65_lifecycle_mem[1];
  if(n>=9)rt_fatal("Pit lifecycle sample overflow");
  AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
  rt65_lifecycle_mem[2+2*n]=d.minfo_SysFree+d.minfo_TaskFree;
  rt65_lifecycle_mem[3+2*n]=v.minfo_SysFree+v.minfo_TaskFree;
  rt65_lifecycle_mem[1]=n+1;
}
#endif
#endif
#ifdef RT201_FIGHT
#include "rt_cont243.inc"   /* v243: the one-player game's continue screen */
#endif
long rt252_field(void) { return (long)GrafBase->gf_VBLNumber; }
void *proc252_alloc(long n) { return AllocMem(n,MEMTYPE_DRAM|MEMTYPE_FILL); }   /* v252: rt_proc252.c */
#ifdef RT244_HEAP
/* v244: a program's memory comes in pages of 32 KB. Where these four caches (10.7 KB) are what puts a program over the edge of a
   page, tools/build_windows.py builds it with them on the heap: they cost their own size instead of the page. (v243's continue
   screen had put most programs over: Sindel and Kung Lao in the Soul Chamber were left with 1.4 KB.) */
void heap244_alloc(void)
{
  long a=A52_BANKS*sizeof(announce52_role[0]),b=C48_BANKS*sizeof(combo48_roles[0]),c=T60_POOL*sizeof(*toasty60_role),h=HUD45_ASSETS*sizeof(*hud45_cache);
  u8 *p=(u8*)AllocMem(a+b+c+h,MEMTYPE_ANY|MEMTYPE_FILL);
  if(!p)rt_fatal("v244 text caches");
  announce52_role=(void*)p;p+=a;combo48_roles=(void*)p;p+=b;toasty60_role=(Toasty60Role*)p;p+=c;hud45_cache=(Hud45Cache*)p;
}
#endif
