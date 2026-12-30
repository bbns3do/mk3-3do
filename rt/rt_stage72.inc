/* Persistent CELs for stable background objects; no image/frame copies. */
#ifdef RT72_STAGE
typedef struct {
  const void *object;const u8 *bank;Clut *cl;const T8Tile *tile;
  u32 k0,k1,k2,ver,used;u16 palette[32];
} Stage72Entry;
static Stage72Entry stage72_entries[32];
static CCB stage72_cels[32];
volatile u32 rt72_stage[16]={0x53373243};
static u32 stage75_all_revision,stage75_far_revision;
volatile u32 rt75_stats[16]={0x53373543};
#ifdef RT75_KEYS
#define S75_CHANGE(c) do {stage75_all_revision++;if(GRAVE123_FAR((c)->ccb_Width))stage75_far_revision++;} while(0)
#else
#define S75_CHANGE(c)
#endif
int rt_stage72(u_long *ot,const void *object,int x,int y,int flip,int u,int v,int w,int h,int tpage,int clut)
{
  u32 k0,k1,k2;int hash,j,at,slot=-1,before,ret;Stage72Entry *e;CCB *c;
  rt72_stage[1]++;
  if(rt65_fatal || ((tpage>>7)&3)!=1 || nobjc_frame>=NOBJC || (u|v)&~255)goto fallback;
  if(rt66_outside(x,y,w,h)){rt72_stage[4]++;return 1;}
  k0=(u32)tpage|((u32)u<<16)|((u32)v<<24);k1=(u32)w|((u32)h<<16);k2=(u32)flip|((u32)clut<<8);
  hash=(int)((((u32)object>>4)^((u32)object>>10))&31);
  for(j=0,at=hash;j<32;j++,at=(at==31?0:at+1)) {
    e=&stage72_entries[at];
    if(e->object==object && e->bank==t8_blob && e->k0==k0 && e->k1==k1 && e->k2==k2 && e->used!=frame_no) {
      c=&stage72_cels[at];
      if(!e->cl || !e->cl->used)goto fallback;
#ifdef RT75_KEYS
      if(e->ver!=e->cl->ver || c->ccb_XPos!=(x+((flip&1)?w:0))*65536 || c->ccb_YPos!=(y+((flip&2)?h:0))*65536)S75_CHANGE(c);
#endif
      if(e->ver!=e->cl->ver) {
        build_plut(e->palette,e->tile->rep,e->cl,1);e->ver=e->cl->ver;c->ccb_Height=e->ver;rt72_stage[6]++;
      }
      c->ccb_XPos=(x+((flip&1)?w:0))*65536;c->ccb_YPos=(y+((flip&2)?h:0))*65536;
      c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
#ifdef RT72_VERIFY
      if((u32)c->ccb_SourcePtr!=(u32)t8_pixels(e->tile) || !rt_same(c->ccb_PLUTPtr,t8_plut(c->ccb_Width,e->tile->rep,(u_short)clut),64)) {
        rt72_stage[9]++;rt_fatal("persistent stage CEL mismatch");
      }
      rt72_stage[8]++;
#endif
      e->used=frame_no;nobjc_frame++;queue_cel(ot,c);
      rt68_stage[1]++;rt68_stage[3]++;rt72_stage[2]++;return 1;
    }
    if(slot<0 && (!e->object || e->used!=frame_no))slot=at;
    if(!e->object)break;
    if(j)rt72_stage[7]++;
  }
  before=nobjc_frame;ret=rt_stage68(ot,x,y,flip,u,v,w,h,tpage,clut);
  if(!ret || nobjc_frame!=before+1 || slot<0)return ret;
  c=&objc[(nobjc-1)&(NOBJC-1)];e=&stage72_entries[slot];
  S75_CHANGE(c);
  e->object=object;e->bank=t8_blob;e->cl=find_clut((u_short)clut);e->k0=k0;e->k1=k1;e->k2=k2;
  e->tile=&t8_tile[c->ccb_Width];e->ver=c->ccb_Height;e->used=frame_no;
  stage72_cels[slot]=*c;memcpy(e->palette,c->ccb_PLUTPtr,64);stage72_cels[slot].ccb_PLUTPtr=e->palette;
  rt72_stage[3]++;rt72_stage[10]=sizeof(stage72_entries)+sizeof(stage72_cels);return ret;
fallback:
  rt72_stage[5]++;return rt_stage68(ot,x,y,flip,u,v,w,h,tpage,clut);
}
#ifdef RT75_FAST
void rt75_forget(const void *object)
{
  int i;for(i=0;i<32;i++)if(stage72_entries[i].object==object)stage72_entries[i].bank=0;
  rt75_stats[3]++;
}
int rt75_try(u_long *ot,const void *object,int x,int y)
{
  int hash,j,at,w,h,flip;Stage72Entry *e;CCB *c;
  rt75_stats[1]++;
  if(rt65_fatal || nobjc_frame>=NOBJC)return 0;
  hash=(int)((((u32)object>>4)^((u32)object>>10))&31);
  for(j=0,at=hash;j<32;j++,at=(at==31?0:at+1)) {
    e=&stage72_entries[at];
    if(!e->object)return 0;
    if(e->object!=object || e->bank!=t8_blob || e->used==frame_no)continue;
    c=&stage72_cels[at];w=e->k1&65535;h=e->k1>>16;flip=e->k2&3;
    if(rt66_outside(x,y,w,h)){rt72_stage[4]++;return 1;}
    if(!e->cl || !e->cl->used)return 0;
#ifdef RT75_KEYS
    if(e->ver!=e->cl->ver || c->ccb_XPos!=(x+((flip&1)?w:0))*65536 || c->ccb_YPos!=(y+((flip&2)?h:0))*65536)S75_CHANGE(c);
#endif
    if(e->ver!=e->cl->ver) {build_plut(e->palette,e->tile->rep,e->cl,1);e->ver=e->cl->ver;c->ccb_Height=e->ver;rt72_stage[6]++;}
    c->ccb_XPos=(x+((flip&1)?w:0))*65536;c->ccb_YPos=(y+((flip&2)?h:0))*65536;
    c->ccb_Flags&=~CCB_LAST;c->ccb_NextPtr=0;
#ifdef RT72_VERIFY
    if((u32)c->ccb_SourcePtr!=(u32)t8_pixels(e->tile) || !rt_same(c->ccb_PLUTPtr,t8_plut(c->ccb_Width,e->tile->rep,(u_short)(e->k2>>8)),64)){rt72_stage[9]++;rt_fatal("stage lifetime cache mismatch");}
    rt72_stage[8]++;
#endif
    e->used=frame_no;nobjc_frame++;queue_cel(ot,c);rt75_stats[2]++;rt72_stage[2]++;
    rt68_stage[1]++;rt68_stage[3]++;return 1;
  }
  return 0;
}
#endif
#endif

#if defined(RT75_FAST) && defined(RT72_VERIFY)
void rt75_verify_key(const void *object,int flip,int u,int v,int w,int h,int tpage,int clut)
{
  int j;Stage72Entry *e;
  if(rt65_fatal)return;
  for(j=0;j<32;j++) {
    e=&stage72_entries[j];
    if(e->object==object && e->bank==t8_blob && e->used!=frame_no) {
      if(e->k0!=((u32)tpage|((u32)u<<16)|((u32)v<<24)) ||
         e->k1!=((u32)w|((u32)h<<16)) || e->k2!=((u32)flip|((u32)clut<<8))) {
        rt75_stats[7]++;rt_fatal("stage lifetime source properties changed");
      }
      rt75_stats[8]++;return;
    }
  }
}
#endif
