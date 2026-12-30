/* Persistent HUD roles. Each active OT owns one bank; queued nodes and
   palettes are never edited by a different list or a duplicate role. */
/* magic, requests, templates, palette copies, geometry updates, full reuse,
   fallbacks, checks, failures, bank clears, peak banks, submissions, assertions */
volatile u32 rt47_hud[13]={0x56343748,0,0,0,0,0,0,0,0,0,0,0,0};
#ifdef RT47_PERSISTENT_HUD
#define H47_BANKS 2
#define H47_ROLES 22
typedef struct { CCB cel; u16 colors[32]; u32 version; int asset,clut,semi,W,H,flip,valid; } Hud47Role;
#ifdef RT166_HUD
/* v166: the persistent HUD roles (7 KiB) live on the heap so the program
   stays inside 19 pages; allocated once by rt_platform_init. */
static Hud47Role (*h47_role)[H47_ROLES];
void hud166_alloc(void)
{
  if(h47_role)return;
  h47_role=(Hud47Role(*)[H47_ROLES])AllocMem(sizeof(Hud47Role)*H47_BANKS*H47_ROLES,MEMTYPE_ANY);
  if(!h47_role)rt_fatal("HUD role allocation");
  memset(h47_role,0,sizeof(Hud47Role)*H47_BANKS*H47_ROLES);
}
#else
static Hud47Role h47_role[H47_BANKS][H47_ROLES];
#endif
static struct { u_long *owner,*last; u32 used; } h47_bank[H47_BANKS];
static int h47_owned;
#ifdef RT47_CHECK
static void hud47_selftest(int,int);
#endif
static void hud47_clear(u_long *ot,int n)
{
  int b;
  for(b=0;b<H47_BANKS;b++)
    if(h47_bank[b].owner && (u32)h47_bank[b].owner-(u32)ot<(u32)n*sizeof(*ot))
      { if(hud147_active==b)hud147_active=-1; h47_bank[b].owner=0; h47_bank[b].used=0; h47_owned--; S255(rt47_hud[9]++); }
}
#ifdef RT47_CHECK
static void hud47_check(Hud47Role *role,const Hud45Asset *a,Clut *pal,
                         int x,int y,int W,int H,int flip,int semi)
{
  CCB reference,*c=&role->cel;
  int i,good;
#ifdef RT164_MONO_TEXT
  if(HUD164_MONO(role->asset))
    {
      const Text164Mask *m=&text164_masks[hud164_mask(role->asset)];
      const Text164Group *g=&text164_groups[m->group];
      u16 expected=hud45_color(pal,g->face,semi);
      text164_ccb(&reference,m,role->colors);
      reference.ccb_PIXC=HUD207_PIXC(semi);
      if(flip) text164_place(&reference,m,x+W,y,x,y,x+W,y+H,a->w,a->h,0);
      else text164_place(&reference,m,x,y,x+W,y,x,y+H,a->w,a->h,0);
      good=(c->ccb_Flags&~CCB_LAST)==reference.ccb_Flags && c->ccb_SourcePtr==reference.ccb_SourcePtr &&
        c->ccb_PRE0==reference.ccb_PRE0 && c->ccb_PRE1==reference.ccb_PRE1 && c->ccb_PIXC==reference.ccb_PIXC &&
        c->ccb_XPos==reference.ccb_XPos && c->ccb_YPos==reference.ccb_YPos &&
        c->ccb_HDX==reference.ccb_HDX && c->ccb_HDY==reference.ccb_HDY &&
        c->ccb_VDX==reference.ccb_VDX && c->ccb_VDY==reference.ccb_VDY &&
        c->ccb_HDDX==reference.ccb_HDDX && c->ccb_HDDY==reference.ccb_HDDY && c->ccb_PLUTPtr==role->colors &&
        !g->shadow && role->colors[0]==0 && role->colors[TEXT187_FACE_IX(m)]==expected;
      if(!good) { S255(rt47_hud[8]++); rt_fatal("persistent HUD 1-bit reference mismatch"); }
      S255(rt47_hud[7]++);
      return;
    }
#endif
  memset(&reference,0,sizeof(reference));
  reference.ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_PACKED;
  reference.ccb_Flags|=coded143_pmode(role->colors,semi,a->bpp);
  reference.ccb_SourcePtr=(CelData*)((const u8*)hud45_words+a->offset);
  reference.ccb_PRE0=((u32)(a->h-1)<<6)|(a->bpp==4?PRE0_BPP_4:PRE0_BPP_6);
  reference.ccb_PRE1=(a->w-1)|PRE1_TLLSB_PDC0;
  reference.ccb_PIXC=HUD207_PIXC(semi);
  hud151_place(&reference,role->asset,x,y,W,H,flip);
  good=(c->ccb_Flags&~CCB_LAST)==reference.ccb_Flags && c->ccb_SourcePtr==reference.ccb_SourcePtr &&
    c->ccb_PRE0==reference.ccb_PRE0 && c->ccb_PRE1==reference.ccb_PRE1 && c->ccb_PIXC==reference.ccb_PIXC &&
    c->ccb_XPos==reference.ccb_XPos && c->ccb_YPos==reference.ccb_YPos &&
    c->ccb_HDX==reference.ccb_HDX && c->ccb_HDY==reference.ccb_HDY &&
    c->ccb_VDX==reference.ccb_VDX && c->ccb_VDY==reference.ccb_VDY &&
    c->ccb_HDDX==reference.ccb_HDDX && c->ccb_HDDY==reference.ccb_HDDY && c->ccb_PLUTPtr==role->colors;
  if(good) for(i=0;i<32;i++)
    {
      u16 pc=(i && a->rep[i])?CLUT_C(pal,a->rep[i]):0;
      u16 expected=0;
      if(pc) { expected=psx2rgb(pc); if(!(expected&0x7fff)) expected|=1; if(!semi) expected&=0x7fff; }
      if(role->colors[i]!=expected) { good=0; break; }
    }
  if(!good) { S255(rt47_hud[8]++); rt_fatal("persistent HUD reference mismatch"); }
  S255(rt47_hud[7]++);
}
#endif
#ifdef RT47_PROFILE
static int r47_base_rt_hud47_draw(u_long *ot,int index,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
#else
int rt_hud47_draw(u_long *ot,int index,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
#endif
{
  const Hud45Asset *a;
  Hud47Role *role;
  Clut *pal;
  CCB *c;
  int b,free_=-1,fresh,copy,shape;u32 mode=0;
  S255(rt47_hud[1]++);
#ifdef RT47_FORCE_FALLBACK
  S255(rt47_hud[6]++); return 0;
#endif
#ifdef RT47_CHECK
  hud47_selftest(tp,clut);
#endif
  if(W<=0 || H<=0) { S255(rt45_hud[15]++); return 1; }
  if(index<0 || index>=H47_ROLES || asset<=0 || asset>=HUD45_ASSETS) return 0;
  if(hud147_active>=0 && hud147_ot==ot && hud147_clut==clut) {b=hud147_active;pal=hud147_palette;goto hud147_bank_ready;}
  for(b=0;b<H47_BANKS;b++) if(h47_bank[b].owner==ot) break;
  if(b==H47_BANKS)
    {
      for(b=0;b<H47_BANKS;b++) if(!h47_bank[b].owner)
        { if(free_<0) free_=b; if(h47_bank[b].last==ot) { free_=b; break; } }
      if(free_<0) { S255(rt47_hud[6]++); return 0; }
      b=free_; h47_bank[b].owner=h47_bank[b].last=ot; h47_bank[b].used=0;
      h47_owned++; if((u32)h47_owned>rt47_hud[10]) rt47_hud[10]=h47_owned;
    }
  if(h47_bank[b].used&(1u<<index)) { S255(rt47_hud[6]++); return 0; }
  pal=find_clut((u_short)clut);
  if(!pal || CLUT_C(pal,0)) { S255(rt47_hud[6]++); return 0; }
hud147_bank_ready:
  if(hud147_active!=b)hud147_cache[b].valid=0;
  if(h47_bank[b].used&(1u<<index)) { S255(rt47_hud[6]++); return 0; }
  h47_bank[b].used|=1u<<index;
  role=&h47_role[b][index]; a=&hud45_assets[asset]; c=&role->cel;
  fresh=!role->valid || role->asset!=asset;
  copy=fresh || role->version!=pal->ver || role->clut!=clut || role->semi!=semi;
  shape=fresh || role->W!=W || role->H!=H || role->flip!=flip;
#ifdef RT164_MONO_TEXT
  if(HUD164_MONO(asset))
    {
      const Text164Mask *m=&text164_masks[hud164_mask(asset)];
      const Text164Group *g=&text164_groups[m->group];
      /* shadowed labels use the two-CCB fallback pool */
      if(g->shadow){h47_bank[b].used&=~(1u<<index);S255(rt47_hud[6]++);return 0;}
      if(fresh){text164_ccb(c,m,role->colors);memset(role->colors,0,sizeof(role->colors));S255(rt47_hud[2]++);}
      if(copy)
        {
#define H187C(i) hud45_color(pal,(i),semi)
          TEXT187_FACE(role->colors,m,g,H187C);
#undef H187C
          c->ccb_PIXC=HUD207_PIXC(semi);
          role->version=pal->ver; role->clut=clut; role->semi=semi;
          S255(rt47_hud[3]++);
        }
      else S255(rt45_hud[4]++);
      if(flip) text164_place(c,m,x+W,y,x,y,x+W,y+H,a->w,a->h,0);
      else text164_place(c,m,x,y,x+W,y,x,y+H,a->w,a->h,0);
      if(shape){role->W=W; role->H=H; role->flip=flip; S255(rt47_hud[4]++);}
      c->ccb_Flags&=~CCB_LAST; c->ccb_NextPtr=0;
      role->asset=asset; role->valid=1;
      if(!copy && !shape) S255(rt47_hud[5]++);
#ifdef RT47_CHECK
      hud47_check(role,a,pal,x,y,W,H,flip,semi);
#endif
      queue_cel(ot,c); S255(rt47_hud[11]++); S255(rt45_hud[2]++); rt164[1]++;
      if(asset<32) rt45_hud[11]|=1u<<asset; else rt45_hud[12]|=1u<<(asset-32);
      if(flip) S255(rt45_hud[13]++);
      if(semi) S255(rt45_hud[14]++);
      return 1;
    }
#endif
  if(copy && semi && a->bpp==6){
    mode=coded143_pmode(hud45_plut(asset,tp,clut,semi),semi,6);
    if(mode==0xffffffffu){h47_bank[b].used&=~(1u<<index);S255(rt47_hud[6]++);return 0;}
  }
  if(fresh)
    {
      memset(c,0,sizeof(*c));
      c->ccb_Flags=CCB_NPABS|CCB_SPABS|CCB_PPABS|CCB_LDSIZE|CCB_LDPRS|CCB_LDPPMP|CCB_LDPLUT|CCB_CCBPRE|CCB_YOXY|CCB_ACW|CCB_ACCW|CCB_ACE|CCB_PACKED;
      c->ccb_SourcePtr=(CelData*)((const u8*)hud45_words+a->offset); c->ccb_PLUTPtr=role->colors;
      c->ccb_PRE0=((u32)(a->h-1)<<6)|(a->bpp==4?PRE0_BPP_4:PRE0_BPP_6);
      c->ccb_PRE1=(a->w-1)|PRE1_TLLSB_PDC0;
      S255(rt47_hud[2]++);
    }
  if(copy)
    {
      memcpy(role->colors,hud45_plut(asset,tp,clut,semi),sizeof(role->colors));
      c->ccb_Flags=(c->ccb_Flags&~CCB_POVER_MASK)|mode;
      c->ccb_PIXC=HUD207_PIXC(semi);
      role->version=pal->ver; role->clut=clut; role->semi=semi;
      S255(rt47_hud[3]++);
    }
  else S255(rt45_hud[4]++);
  if(shape)
    {
      hud151_place(c,asset,x,y,W,H,flip);
      role->W=W; role->H=H; role->flip=flip; S255(rt47_hud[4]++);
    }
  c->ccb_XPos=(x+(flip?W:0))*65536; c->ccb_YPos=y*65536;
  c->ccb_Flags&=~CCB_LAST; c->ccb_NextPtr=0;
  role->asset=asset; role->valid=1;
  if(!copy && !shape) S255(rt47_hud[5]++);
#ifdef RT47_CHECK
  hud47_check(role,a,pal,x,y,W,H,flip,semi);
#endif
  queue_cel(ot,c); S255(rt47_hud[11]++); S255(rt45_hud[2]++);
  if(asset<32) rt45_hud[11]|=1u<<asset; else rt45_hud[12]|=1u<<(asset-32);
  if(flip) S255(rt45_hud[13]++);
  if(semi) S255(rt45_hud[14]++);
  return 1;
}
#ifdef RT47_PROFILE
int rt_hud47_draw(u_long *ot,int index,int asset,int tp,int clut,int x,int y,int W,int H,int flip,int semi)
{
  int result; r47_enter(4); result=r47_base_rt_hud47_draw(ot,index,asset,tp,clut,x,y,W,H,flip,semi); r47_leave(); return result;
}
#endif
#ifdef RT47_CHECK
static void h47_expect(int condition)
{
  if(!condition) { S255(rt47_hud[8]++); rt_fatal("persistent HUD lifetime assertion failed"); }
  S255(rt47_hud[12]++);
}
static void hud47_selftest(int tp,int clut)
{
  static int done;
  static u_long a[4],b[4],c[4];
  OTab tables[4];
  CCB saved_a,saved_b;
  u16 colors_a[32],colors_b[32];
  int old_count,old_objc;
  if(done) return;
  done=1; old_count=notabs; old_objc=nobjc_frame; memcpy(tables,otabs,sizeof(tables));
  /* Coded-six mixed P-mode deliberately takes the two-pass fallback. Use
     opaque art here so this fixture specifically tests persistent owners. */
  h47_expect(rt_hud47_draw(a+1,0,2,tp,clut,11,12,134,13,0,0));
  saved_a=h47_role[0][0].cel; memcpy(colors_a,h47_role[0][0].colors,sizeof(colors_a));
  h47_expect(rt_hud47_draw(b+1,0,2,tp,clut,77,33,100,7,1,0));
  saved_b=h47_role[1][0].cel; memcpy(colors_b,h47_role[1][0].colors,sizeof(colors_b));
  h47_expect(memcmp(&saved_a,&h47_role[0][0].cel,sizeof(saved_a))==0 &&
             memcmp(colors_a,h47_role[0][0].colors,sizeof(colors_a))==0);
  h47_expect(rt_hud47_draw(a+1,1,27,tp,clut,13,15,48,7,0,0));
  h47_expect(!rt_hud47_draw(a+1,0,5,tp,clut,99,99,74,11,0,0));
  h47_expect(memcmp(&saved_a,&h47_role[0][0].cel,sizeof(saved_a))==0 &&
             memcmp(colors_a,h47_role[0][0].colors,sizeof(colors_a))==0);
  h47_expect(!rt_hud47_draw(c+1,0,26,tp,clut,3,4,9,13,0,0));
  ClearOTag(a+2,1);
  h47_expect(h47_bank[0].owner==a+1 && h47_bank[1].owner==b+1);
  ClearOTag(a+1,1);
  h47_expect(!h47_bank[0].owner && h47_bank[1].owner==b+1);
  h47_expect(rt_hud47_draw(c+1,0,26,tp,clut,3,4,9,13,0,0));
  h47_expect(memcmp(&saved_b,&h47_role[1][0].cel,sizeof(saved_b))==0 &&
             memcmp(colors_b,h47_role[1][0].colors,sizeof(colors_b))==0);
  ClearOTag(c+1,1); ClearOTag(b+1,1);
  h47_expect(h47_owned==0);
  memcpy(otabs,tables,sizeof(tables)); notabs=old_count; nobjc_frame=old_objc;
  memset(h47_role,0,sizeof(h47_role)); memset(h47_bank,0,sizeof(h47_bank));
}
#endif
#endif
