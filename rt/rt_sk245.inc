/* v245: Shao Kahn's death outside his arena (src/mkend.c rt245_death): his fortress over the city, the city without it, and
   the messages at the end. Included by rt_gpu.c in his programs. The original loads another background module for each cut
   between the fortress and the arena; here the arena stays and rt245_scene says what is drawn in its place: the pictures of
   SKEND.BIN (tools/make_skend245.py), read while the screen flashes, so that no cut waits for the disc. */
#include "skend245_ids.h"
volatile u32 rt245s[10]={0x534B3435};   /* tests: magic, step, bytes read, fields until the last read was done, fields waited for it, free before, free after, most cels, error */
static u32 sk245_now(void){return (u32)GrafBase->gf_VBLNumber;}   /* fields */
int rt245_scene;                        /* -1 nothing behind the fighters, 0 the arena, 1 the fortress, 2 the city */
static u8 *sk245_at[SK245_PARTS+1];static Item sk245_rq[SK245_PARTS+1];static BlockFile sk245_f;
static int sk245_state;                 /* 0 nothing, 1 reading, 2 here */
static u32 sk245_t0,sk245_t,sk245_say[3],sk245_wt;static int sk245_wn,sk245_dim=32;
static Grave135Prim sk245_prim[2];static u16 *sk245_plut;static int sk245_white;
typedef struct {u32 at,plut;s16 x,y;u16 w,h,group,bits;u32 zero;} Sk245;
/* the last blow: what no picture needs any more is let go, the file's parts are asked for all at once */
void rt245_fetch(int winner)
{
  char path[48];int i;
  if(sk245_state)return;
  sk245_t0=sk245_now();rt245s[1]=1;rt245s[5]=(u32)rt216_free_now();
  rt228_winner=winner;rt216_release_unused();
  memset(&sk245_f,0,sizeof(sk245_f));rt228_path("BKGDS\\SKEND.BIN",path);
  if(OpenBlockFile(path,&sk245_f)<0){rt245s[8]=1;return;}
  for(i=0;i<=SK245_PARTS;i++){
    int k=i<SK245_PARTS?i:SK245_PARTS+winner;long n=(long)sk245_file[k].n<<11;
    sk245_at[i]=(u8*)AllocMem(n,MEMTYPE_DRAM|MEMTYPE_CEL);
    if(!sk245_at[i])sk245_at[i]=(u8*)AllocMem(n,MEMTYPE_VRAM);
    if(!sk245_at[i] || (sk245_rq[i]=CreateBlockFileIOReq(sk245_f.fDevice,0))<0 ||
       AsynchReadBlockFile(&sk245_f,sk245_rq[i],sk245_at[i],n,(long)sk245_file[k].at<<11)<0){rt245s[8]=2;rt_fatal("v245 pictures memory");return;}
    rt245s[2]+=(u32)n;
  }
  rt245s[6]=(u32)rt216_free_now();sk245_state=1;
}
static void sk245_wait(void)
{
  int i;const u8 *h;
  if(sk245_state!=1)return;
  {u32 t=sk245_now();
  for(i=0;i<=SK245_PARTS;i++){if(WaitIO(sk245_rq[i])<0){rt245s[8]=3;rt_fatal("v245 pictures read");}DeleteItem(sk245_rq[i]);}
  CloseBlockFile(&sk245_f);rt245s[4]=sk245_now()-t;rt245s[3]=sk245_now()-sk245_t0;}
  h=sk245_at[0];
  sk245_plut=(u16*)AllocMem((((const u16*)h)[1]+256)*2,MEMTYPE_DRAM|MEMTYPE_CEL);
  if(!sk245_plut){rt245s[8]=4;rt_fatal("v245 colours");}
  sk245_white=-1;sk245_state=2;
}
void rt245_enter(int scene){if(scene>0)sk245_wait();rt245_scene=scene;sk245_t=sk245_now();rt245s[1]=2+scene;}
void rt245_fade(int fields){sk245_wn=fields;sk245_wt=sk245_now();}      /* fadein_white */
void rt245_level(int n){sk245_dim=n;}                                     /* 32: as they are; 0: black */
void rt245_msg(int k){sk245_say[k]=sk245_now();}
int rt245_layer(u_long *ot,int worldy)
{
  Grave135Prim *p=&sk245_prim[frame_no&1];
  p->r0=p->g0=p->b0=0;p->code=0xf5;p->plane=1;p->worldx=0;p->worldy=worldy;p->stamp=frame_no;AddPrim(ot,p);return 1;
}
static int sk245_is_prim(const void *p){return (u32)p>=(u32)sk245_prim && (u32)p<(u32)(sk245_prim+2);}
static void sk245_colours(u16 *d,const u16 *s,int n,int white)
{
  int i;
  for(i=0;i<n;i++){
    int c=s[i],r=c>>10&31,g=c>>5&31,b=c&31;
    if(!c){d[i]=0;continue;}
    r=r*white>>7;g=g*white>>7;b=b*white>>7;c=(r>31?31:r)<<10|(g>31?31:g)<<5|(b>31?31:b);d[i]=(u16)(c?c:1);
  }
}
static int sk245_part(const u8 *part,int first,int last,int dy,u16 *plut)
{
  int i,n=((const u16*)part)[0],m=0;u32 base=((const u32*)part)[1];const Sk245 *r=(const Sk245*)(part+8);
  for(i=0;i<n;i++,r++){
    CCB *c;int y=r->y+dy;const u8 *px;
    if(r->group<first || r->group>last || y>=240 || y+r->h<=0 || nobjc_frame>=NOBJC)continue;
    px=r->group==18?part+r->at:sk245_at[r->at>>24]+(r->at&0xffffff);
    c=&objc[nobjc];nobjc=(nobjc+1)&(NOBJC-1);nobjc_frame++;memset(c,0,sizeof(*c));
    c->ccb_Flags=CEL_FLAGS&~CCB_LAST;c->ccb_SourcePtr=(CelData*)px;c->ccb_PLUTPtr=(void*)((u8*)plut+(r->plut-base));
    c->ccb_PRE0=((u32)(r->h-1)<<6)|(r->bits==4?PRE0_BPP_4:PRE0_BPP_6);c->ccb_PRE1=(r->w-1)|PRE1_TLLSB_PDC0;
    grave135_place(c,r->x,y);c->ccb_PIXC=sk245_dim>=32?0x1f001f00u:grave138_pixc(sk245_dim*4);
    if(blast)blast->ccb_NextPtr=c;else bfirst=c;blast=c;m++;
  }
  return m;
}
static void sk245_draw(const void *vp)
{
  const Grave135Prim *p=(const Grave135Prim*)vp;u32 now=sk245_now(),t=now-sk245_t;int dy=-p->worldy,m=0,w=128,k;
  static const u8 rise[3]={0x19,0x13,0xe};
  if(sk245_state!=2 || rt245_scene<1 || sk245_dim<2)return;
  if(sk245_wn){u32 d=now-sk245_wt;if(d>=(u32)sk245_wn)sk245_wn=0;else w=700-8*(int)(d+1);}   /* fadein_white_tab: times 700/128, 8 less each field */
  if(w!=sk245_white){sk245_white=w;sk245_colours(sk245_plut,(const u16*)(sk245_at[0]+((const u32*)sk245_at[0])[1]),((const u16*)sk245_at[0])[1],w);}
  if(rt245_scene==1){
    k=2+(int)(t/7%6);m+=sk245_part(sk245_at[0],k,k,dy,sk245_plut);           /* shao_storm_proc: the storm, a picture every 7 */
    k=8+(int)(t/5%8);m+=sk245_part(sk245_at[0],k,k,dy,sk245_plut);           /* skdie_ani_table: the funnel, every 5 */
  }
  m+=sk245_part(sk245_at[0],0,rt245_scene==1?1:0,dy,sk245_plut);
  for(k=0;k<3;k++)if(sk245_say[k]){
    int up=(int)rise[k]-(int)(now-sk245_say[k]);if(up<0)up=0;
    if(k)m+=sk245_part(sk245_at[0],15+k,15+k,8*up,sk245_plut);
    else m+=sk245_part(sk245_at[SK245_PARTS],18,18,8*up,(u16*)(sk245_at[SK245_PARTS]+((const u32*)sk245_at[SK245_PARTS])[1]));
  }
  if((u32)m>rt245s[7])rt245s[7]=(u32)m;
}
