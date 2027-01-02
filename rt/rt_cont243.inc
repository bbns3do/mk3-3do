/* v243: the continue screen (src/mkbuyin.c do_buyin) and the GAME OVER page (mkmain.c game_over) of the one-player game.
   Included by rt_gpu.c in the fight programs; src/mkmain.c play3 calls rt243_continue when the player has lost a match.

   The match's last picture stays, as in the original, while two stone doors close over it; then ten counts. Nothing of the
   fight is drawn again, so the fighters' pictures are given back and the doors, the letters and the two door sounds take their
   room; the tune comes from the disc as the arenas' do. The three frame buffers: one keeps the last picture, the doors are
   drawn in the other two in turn, each over a copy of it. Data: tools/make_cont243.py.

   Heights and places: the original's objects move 3 a tick for 66 ticks of its 64-tick, 192-pixel path (menu_monitor stops
   them at 67, before the 67th step), so they end 6 past their marks, where the doors' teeth meet; everything on them scrolls
   with the world, at (6, 4), which the slam's five shakes leave 3 higher. */
#include "cont243_ids.h"
#ifndef CCB_PXOR
#define CCB_PXOR 0
#endif
#ifdef RT172_KNOCK
void rt243_slot_free(void)
{
  long n=slot172_size;
#ifdef RT182_KNOCK
  if(tail184)n=(long)(tail184-slot172);   /* game processes may live in its end, this one too */
#endif
  if(slot172 && n>0){FreeMem(slot172,n);slot172=0;}
}
#endif
extern void rt243_bank_free(void),rt243_files_free(void);
extern void rt167_sound_tick(void),rt204_quiet(void);
extern void rt243_tune(int over),rt243_sample(const void *at,long bytes,long rate,int gain);
extern int rt243_tune_on(void);
/* tests: magic, step (1 loading 2 sliding 3 shut 4 counting 5 continue 6 game over 7 done), count, kredits, frames drawn, fields,
   result, error, bytes loaded, free memory after loading, GAME OVER's fields */
volatile u32 rt243s[12]={0x43523433};
typedef struct {u32 off,bytes;u16 w,h;u32 rate;} Rec243;
typedef struct {Rec243 r[32];u8 *at[32];int n;} File243;
static CCB *c243;static int c243_n,c243_keep,c243_cur;static u32 c243_pixc;static int c243_starts,c243_action,c243_up;   /* held now: the button that pauses a fight, whatever the layout (rt217_cfg), and any other */
static void c243_free(File243 *f){int i;for(i=0;i<f->n;i++)if(f->at[i]){FreeMem(f->at[i],-1);f->at[i]=0;}f->n=0;}
static int r243_pic(File243 *f,int i){return f->r[i].h>0;}   /* (sounds have no height) */
static int c243_load(const char *name,File243 *f)
{
  BlockFile bf;Item rq;char path[48];u32 *hd;int i,k,ok=0;
  f->n=0;memset(&bf,0,sizeof(bf));rt228_path(name,path);
  if(!(hd=(u32*)AllocMem(2048,MEMTYPE_ANY)))return 0;
  if(OpenBlockFile(path,&bf)<0){FreeMem(hd,2048);return 0;}
  if((rq=CreateBlockFileIOReq(bf.fDevice,0))>=0){
    if(AsynchReadBlockFile(&bf,rq,hd,2048,0)>=0 && WaitIO(rq)>=0 && hd[0]==0x434E3433 && hd[1]<=32){
      f->n=(int)hd[1];memcpy(f->r,hd+2,f->n*sizeof(Rec243));memset(f->at,0,sizeof(f->at));ok=1;
      for(k=0;k<2*f->n && ok;k++){   /* v271: the sounds first: they need main memory, which the pictures used up (the Pit: no continue screen) */
        long len;i=k%f->n;
        if(r243_pic(f,i)==(k<f->n))continue;
        len=(long)((f->r[i].bytes+2047)&~2047u);
        f->at[i]=(u8*)AllocMem(len,MEMTYPE_DRAM|MEMTYPE_AUDIO|MEMTYPE_CEL|MEMTYPE_TRACKSIZE);
        if(!f->at[i] && r243_pic(f,i))f->at[i]=(u8*)AllocMem(len,MEMTYPE_VRAM|MEMTYPE_TRACKSIZE);   /* (the cel engine reads video memory as well) */
        if(!f->at[i] && k<f->n)continue;   /* (then without that sound) */
        if(!f->at[i] || AsynchReadBlockFile(&bf,rq,f->at[i],len,(long)f->r[i].off)<0 || WaitIO(rq)<0)ok=0;
        rt243s[8]+=(u32)len;
      }}
    DeleteItem(rq);
  }
  CloseBlockFile(&bf);FreeMem(hd,2048);
  if(!ok)c243_free(f);
  return ok;
}
static void c243_put(File243 *f,int i,int x,int y)
{
  CCB *c=&c243[c243_n++];const Rec243 *r=&f->r[i];int w=r->w,h=r->h;u8 *p=f->at[i];s32 row;
  if(r->rate==6)row=w*6/32;else row=(w+1)/2;
  if(y<0 && -y<h){p+=-y*row*4;h+=y;y=0;}   /* nothing above the screen is read */
  if(y>=240 || y+h<=0){c243_n--;return;}
  if(y+h>240)h=240-y;
  c->ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|(r->rate==6?CCB_LDPLUT:0);
  c->ccb_NextPtr=c+1;c->ccb_SourcePtr=(CelData*)p;c->ccb_PLUTPtr=(void*)(r->rate==6?f->at[C243_PAL]:0);
  c->ccb_XPos=(s32)x<<16;c->ccb_YPos=(s32)y<<16;
  c->ccb_HDX=1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=c->ccb_HDDY=0;
  c->ccb_PIXC=c243_pixc;
  c->ccb_PRE0=((u32)(h-1)<<6)|(r->rate==6?PRE0_BPP_6:(PRE0_LINEAR|PRE0_BPP_16));
  c->ccb_PRE1=(r->rate==6?(u32)(row-2)<<24:(u32)(row-2)<<16)|(u32)(w-1)|PRE1_TLLSB_PDC0;
}
/* one field: what was put, shown; then the next buffer made ready (under: over the kept picture), which waits for the field */
static void c243_show(int under)
{
  int other;
  if(c243_n){c243[c243_n-1].ccb_Flags|=CCB_LAST;DrawCels(sc.sc_BitmapItems[c243_cur],c243);}
  c243_n=0;DisplayScreen(sc.sc_Screens[c243_cur],0);
  other=3-c243_keep-c243_cur;c243_cur=other;
  if(under)CopyVRAMPages(clear_io,sc.sc_Bitmaps[other]->bm_Buffer,sc.sc_Bitmaps[c243_keep]->bm_Buffer,sc.sc_NumBitmapPages,~0);
  else WaitVBL(vbl_ioreq,1);
  {int k,c;c243_starts=c243_action=0;   /* v251: both controllers, each by its own layout; starts: 1 player 1's, 2 player 2's */
   for(c=0;c<2;c++){u32 b=0;if(DoControlPad(c+1,&b,~0)<0)b=0;if(!c)rt243s[11]=b;
    for(k=0;k<7;k++)if(b&rt219_phys[k]){if(S248_AT(rt248_set.btn[c],k)==6)c243_starts|=1<<c;else c243_action=1;}}
   if(!c243_action)c243_up=1;}   /* (a button still down from the fight hurries nothing) */
  rt167_sound_tick();rt243s[4]++;
}
/* v251: loser: 1 or 2, whose side has the count and the kredits; join: the other may come in (he does not play) */
static int c243_loser,c243_join;
static void c243_doors(File243 *f,int top,int bottom,int rim,int kred,int num)
{
  int d=bottom-(101-4);   /* how far the lower door's things are from their marks; they stand 4 up and 6 left, as the world does */
  c243_put(f,C243_BOTTOM,0,C243_BOTTOM_Y+bottom);
  if(rim)c243_put(f,C243_RIM,0,C243_RIM_Y+top);
  c243_put(f,C243_TOP,0,C243_TOP_Y+top);
  {int x=c243_loser==2?160-6:-6,o=160-12-x;
  c243_put(f,c243_loser==2?C243_MSG2:C243_MSG,C243_MSG_X+x,C243_MSG_Y-4+d);
  c243_put(f,C243_KRED0+kred,C243_KRED0_X+x,C243_KRED0_Y-4+d);
  c243_put(f,C243_NUM0+num,C243_NUM_X+x,C243_NUM_Y-4+d);
  if(c243_join)c243_put(f,c243_loser==2?C243_JOIN:C243_JOIN2,C243_JOIN_X+o,C243_JOIN_Y-4+d);}
}
static u32 c243_level(int n){u32 v=0x0300u|(u32)(n-1)<<10;return v<<16|v;}   /* n eighths */
/* the player (1 or 2) who pressed Start; 0: nobody, the game is over (its page has been shown). kred: kredits left.
   loser: whose count it is; two: v251: a match for two: the winner stays, so only the loser is asked and there is no GAME OVER */
int rt243_continue(int kred,int loser,int two)
{
  static File243 f;int k,s,n=9,blaze,go=0,was,top,bottom;
  c243_loser=loser;c243_join=!two;
  rt243s[1]=1;rt243s[3]=(u32)kred;
  if(clear_queued){WaitIO(clear_io);clear_queued=0;}
  cel_flush();
  if(flip_pending){WaitIO(flip_io);flip_pending=0;}
  WaitVBL(vbl_ioreq,1);
  c243_keep=sc.sc_curScreen==0?NSCR-1:sc.sc_curScreen-1;   /* the last one shown */
  c243_cur=(c243_keep+1)%3;
  rt204_quiet();
  for(s=0;s<NCSET;s++)if(cset[s])for(k=0;k<NCCH;k++)if(cset[s]->chunk[k]){FreeMem((void*)cset[s]->chunk[k],-1);cset[s]->chunk[k]=0;}
  for(k=0;k<NFC;k++)if(fc[k].blk)fc_drop(k);
  rt243_bank_free();rt243_files_free();
  if(!(c243=(CCB*)AllocMem(12*sizeof(CCB),MEMTYPE_DRAM|MEMTYPE_CEL))){rt243s[7]=1;return loser;}
  c243_pixc=c243_level(8);
  if(kred>8)kred=8;
  if(kred>0 || two){
    if(!c243_load("CONT\\CONT.BIN",&f)){rt243s[7]=2;return loser;}   /* (a disc without it: on with the game, as before v243) */
    rt243s[9]=(u32)rt216_free_now();
    for(k=0;k<2;k++)CopyVRAMPages(clear_io,sc.sc_Bitmaps[(c243_keep+1+k)%3]->bm_Buffer,sc.sc_Bitmaps[c243_keep]->bm_Buffer,sc.sc_NumBitmapPages,~0);
    /* the doors: 66 steps of 3 */
    rt243s[1]=2;rt243_sample(f.at[C243_CLOSE],(long)f.r[C243_CLOSE].bytes,(long)f.r[C243_CLOSE].rate,C243_GAIN);
    top=-19-4-192;bottom=101-4+192;
    for(k=0;k<66;k++){top+=3;bottom-=3;c243_doors(&f,top,bottom,1,kred,9);c243_show(1);rt243s[5]++;}
    /* the slam: the world moves 3 down, 3 up ... every three ticks, five times; half a second */
    rt243s[1]=3;rt243_sample(f.at[C243_SLAM],(long)f.r[C243_SLAM].bytes,(long)f.r[C243_SLAM].rate,C243_GAIN);   /* v257: with the rest of the closing in it */
    for(k=0;k<32;k++){int j=k/3;if(k%3==0 && j<5){s=j&1?-3:3;top+=s;bottom+=s;}c243_doors(&f,top,bottom,0,kred,9);c243_show(0);rt243s[5]++;}
    rt243s[1]=4;rt243_tune(0);was=3;
    for(n=9;n>=0 && !go;n--){
      rt243s[2]=(u32)n;
      for(blaze=0x60/2;blaze>0 && !go;blaze--){
        for(k=0;k<2;k++){
          c243_doors(&f,top,bottom,0,kred,n);c243_show(0);rt243s[5]++;
          {int hit=c243_starts&~was;if(two)hit&=loser;if(hit)go=hit&loser?loser:3-loser;}   /* (1 and 2 are both the player and his bit) */
          was=c243_starts;
        }

        if(c243_up && c243_action && blaze>5)blaze=5;
      }
    }
    if(n<0)n=0;
    /* out: a quarter of a second to go on, half a second to the end of the game (fast_fadeout_jsrp) */
    for(k=go?15:31,s=go?2:4;k>=0;k--){c243_pixc=c243_level(k/s+1>8?8:k/s+1);c243_doors(&f,top,bottom,0,kred,n);c243_show(0);}
  }
  rt204_quiet();
  for(k=0;k<3;k++)SetVRAMPages(clear_io,sc.sc_Bitmaps[k]->bm_Buffer,0,sc.sc_NumBitmapPages,~0);
  c243_free(&f);rt243s[6]=(u32)go;
  if(go || two){rt243s[1]=5;return go;}
  /* GAME OVER over the Pit: until its tune ends (the original goes on to its next page after 6.4 of the 10 seconds), or Start */
  rt243s[1]=6;
  if(!c243_load("CONT\\OVER.BIN",&f)){rt243s[7]=3;return 0;}
  rt243_tune(1);was=3;
  for(n=0;n<60*15;n++){
    c243_pixc=c243_level(8);
    for(k=0;k<f.n;k++)c243_put(&f,k,0,60*k);
    c243_show(0);rt243s[10]++;
    if(c243_starts&~was)break;
    was=c243_starts;
    if(n>384 && !rt243_tune_on())break;
  }
  for(k=15;k>=0;k--){c243_pixc=c243_level(k/2+1);for(s=0;s<f.n;s++)c243_put(&f,s,0,60*s);c243_show(0);}
  for(k=0;k<3;k++)SetVRAMPages(clear_io,sc.sc_Bitmaps[k]->bm_Buffer,0,sc.sc_NumBitmapPages,~0);
  rt243s[1]=7;return 0;
}

/* v252: the kombat kode's message (src/mkr1.c), a picture of its own: CONT/KODE.BIN, a block for each kode: width, height, words a
   row, 0; sixteen colours; coded 4-bit rows. It is read before the first round and stays: the message comes in each round */
#include "sting273.h"
static u8 *msg252,*sting273;
static u8 *msg252_read(int k,long n)
{
  u8 *at;
  BlockFile bf;Item rq;char path[48];int ok=0;
  memset(&bf,0,sizeof(bf));rt228_path("CONT\\KODE.BIN",path);
  if(OpenBlockFile(path,&bf)<0)return 0;
  if((at=(u8*)AllocMem(n,MEMTYPE_DRAM|MEMTYPE_CEL|MEMTYPE_AUDIO))!=0 && (rq=CreateBlockFileIOReq(bf.fDevice,0))>=0){
    ok=AsynchReadBlockFile(&bf,rq,at,n,(long)(k-1)*2048)>=0 && WaitIO(rq)>=0;DeleteItem(rq);
  }
  CloseBlockFile(&bf);
  if(!ok && at){FreeMem(at,n);at=0;}
  return at;
}
void rt252_msg_load(int k){msg252=msg252_read(k,2048);}
/* v273: "PLAYER n HAS ENTERED" (blocks 30 and 31) and its sting, after them, in the room of the arena's sounds */
void rt273_load(int player)
{
  rt204_quiet();rt243_bank_free();
  rt252_msg_load(29+player);sting273=msg252_read(32,(STING273_BYTES+2047)&~2047L);
}
void rt273_sting(void){rt243_sample(sting273,STING273_BYTES,STING273_RATE,256);}
int rt252_msg_size(void){const u16 *m=(const u16*)msg252;return m?m[0]<<16|m[1]:0;}
void rt273_msg_colour(int c){if(msg252)((u16*)msg252)[6]=(u16)c;}   /* v273: the letters of "PLAYER n HAS ENTERED", blocks 30 and 31, two bits a pixel */
void rt252_msg_draw(u_long *ot,int x,int y)
{
  const u16 *m=(const u16*)msg252;CCB *c;
  if(!m || y>=240 || y<-16 || nobjc_frame>=NOBJC || !cel_ready())return;
  c=&objc[nobjc];BG67_MARK(c,0);nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;
  c->ccb_Flags=CEL_FLAGS&~CCB_PACKED;c->ccb_SourcePtr=(CelData*)(msg252+40);c->ccb_PLUTPtr=(void*)(m+4);
  c->ccb_PRE0=((u32)(m[1]-1)<<6)|(m[3]?PRE0_BPP_2:PRE0_BPP_4);c->ccb_PRE1=((u32)(m[2]-2)<<PRE1_WOFFSET8_SHIFT)|(u32)(m[0]-1)|PRE1_TLLSB_PDC0;
  c->ccb_PIXC=0x1F001F00u;c->ccb_XPos=x<<16;c->ccb_YPos=y<<16;c->ccb_HDX=1<<20;c->ccb_HDY=0;c->ccb_VDX=0;c->ccb_VDY=1<<16;c->ccb_HDDX=0;c->ccb_HDDY=0;
  queue_cel(ot,c);
}
