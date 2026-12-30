/* This section follows the persistent-role definitions. Reuse is permitted
   only for nodes whose storage and palettes belong to the selected bank. */
static int rt147_owned_cel(CCB *c)
{
  u32 lo=(u32)&h47_role[hud147_active][0];
  u32 offset=(u32)c-lo;
  if(offset<sizeof(h47_role[0]) && offset%sizeof(Hud47Role)==0){
    hud147_cache[hud147_active].row[offset/sizeof(Hud47Role)].valid=1;
    return 1;
  }
  return 0;
}

int rt147_hud_role(u_long *ot,int index,const void *state,int bytes,int key)
{
  Hud147Row *r;
  Hud47Role *role;
  u32 bit;
  int bank=hud147_active;
  if(!(rt147[1]&4) || bank<0 || ot!=hud147_ot || index<0 || index>=22 || bytes>8)return 0;
  r=&hud147_cache[bank].row[index];role=&h47_role[bank][index];bit=1u<<index;
  if(r->valid && r->bytes==bytes && r->key==key && rt_same(r->state,state,bytes) &&
     role->valid && role->clut==hud147_clut && role->version==hud147_palette->ver &&
     !(h47_bank[bank].used&bit)){
    h47_bank[bank].used|=bit;
    queue_cel(ot,&role->cel);S255(rt147[20]++);return 1;
  }
  r->valid=0;r->bytes=bytes;r->key=key;memcpy(r->state,state,bytes);
  S255(rt147[21]++);return 0;
}

int rt147_hud_begin(u_long *ot,const void *state,int bytes,const int *keys,
                    int nkeys,int tp,int clut)
{
  int b,free_=-1;
  Hud147Cache *h;
  Clut *pal;
  if(hud147_active>=0 || bytes<0 || bytes>256 || nkeys<0 || nkeys>8){S255(rt147[13]++);return -1;}
#ifdef RT47_CHECK
  hud47_selftest(tp,clut);
#endif
  for(b=0;b<H47_BANKS;b++)if(h47_bank[b].owner==ot)break;
  if(b==H47_BANKS){
    for(b=0;b<H47_BANKS;b++)if(!h47_bank[b].owner){
      if(free_<0)free_=b;
      if(h47_bank[b].last==ot){free_=b;break;}
    }
    if(free_<0){S255(rt147[13]++);return -1;}
    b=free_;h47_bank[b].owner=h47_bank[b].last=ot;h47_bank[b].used=0;
    h47_owned++;if((u32)h47_owned>rt47_hud[10])rt47_hud[10]=h47_owned;
  }
  if(h47_bank[b].used){S255(rt147[13]++);return -1;}
  pal=find_clut((u_short)clut);S255(rt147[15]++);
  if(!pal || CLUT_C(pal,0)){S255(rt147[13]++);return -1;}
  h=&hud147_cache[b];
#ifdef RT166_HUD
  /* v166: only bar lengths changed (keys 0..3). The caller may move the bar
     CELs already in the cached chain and commit, instead of rebuilding the
     whole HUD. Nothing changes here until rt166_hud_commit. */
  if(h->valid && h->bytes==bytes && h->nkeys==nkeys && nkeys>=4 && h->tp==tp &&
     h->clut==clut && h->version==pal->ver && rt_same(h->state,state,bytes) &&
     rt_same(h->keys+4,keys+4,(nkeys-4)*sizeof(int)) && !rt_same(h->keys,keys,4*sizeof(int))){
    hud166_bank=b;hud166_pal=pal;rt166_hud[1]++;
    return -2;
  }
#endif
  if(h->valid && h->bytes==bytes && h->nkeys==nkeys && h->tp==tp &&
     h->clut==clut && h->version==pal->ver &&
     rt_same(h->state,state,bytes) && rt_same(h->keys,keys,nkeys*sizeof(int))){
    h47_bank[b].used=h->used;
    if(h->prim.count){AddPrim(ot,&h->prim);S255(rt147[6]++);}
    S255(rt147[4]++);S255(rt147[9]+=h->logical);
    return h->logical+1;
  }
  h->valid=0;h->safe=1;h->bytes=bytes;h->nkeys=nkeys;
  h->tp=tp;h->clut=clut;h->version=pal->ver;
  memcpy(h->state,state,bytes);memcpy(h->keys,keys,nkeys*sizeof(int));
  h->prim.head=h->prim.tail=0;h->prim.count=0;h->prim.code=0xf6;
  hud147_active=b;hud147_ot=ot;hud147_clut=clut;hud147_palette=pal;
  S255(rt147[5]++);return 0;
}

#ifdef RT166_HUD
/* Move one bar CEL of the pending cached chain. Fails unless the row's CEL is
   in the chain (row valid) and stays drawn (W>0), so the chain keeps its links. */
int rt166_hud_bar(int index,int asset,int x,int y,int W,int H,int key)
{
  Hud147Cache *h;Hud147Row *r;Hud47Role *role;CCB *c;int b=hud166_bank;
  if(b<0 || index<0 || index>=22 || W<=0 || H<=0){rt166_hud[3]++;return 0;}
  h=&hud147_cache[b];r=&h->row[index];role=&h47_role[b][index];c=&role->cel;
  if(r->key==key)return 1;   /* this bar did not change */
  if(!r->valid || !role->valid || role->asset!=asset || role->flip || role->semi || role->clut!=h->clut ||
     role->version!=hud166_pal->ver || HUD164_MONO(asset)){rt166_hud[3]++;return 0;}
  if(role->W!=W || role->H!=H){hud151_place(c,asset,x,y,W,H,0);role->W=W;role->H=H;}
  c->ccb_XPos=x*65536;c->ccb_YPos=y*65536;
  r->key=key;rt166_hud[4]++;
  return 1;
}
/* Commit the moved bars: reuse the chain exactly like a cache hit. */
int rt166_hud_commit(u_long *ot,const int *keys)
{
  Hud147Cache *h;int b=hud166_bank;
  if(b<0)return -1;
  h=&hud147_cache[b];hud166_bank=-1;
  memcpy(h->keys,keys,h->nkeys*sizeof(int));
  h47_bank[b].used=h->used;
  if(h->prim.count){AddPrim(ot,&h->prim);S255(rt147[6]++);}
  S255(rt147[4]++);S255(rt147[9]+=h->logical);rt166_hud[2]++;
  return h->logical+1;
}
/* A bar could not move in place: drop the chain so begin rebuilds it. */
void rt166_hud_abort(void)
{
  if(hud166_bank>=0)hud147_cache[hud166_bank].valid=0;
  hud166_bank=-1;rt166_hud[5]++;
}
#endif
void rt147_hud_end(int logical)
{
  Hud147Cache *h;
  if(hud147_active<0)return;
  h=&hud147_cache[hud147_active];
  h->logical=logical;h->used=h47_bank[hud147_active].used;
  h->valid=h->safe;
  if(!h->safe)S255(rt147[10]++);
  if(h->prim.count){AddPrim(hud147_ot,&h->prim);S255(rt147[6]++);}
  S255(rt147[9]+=logical);
  if((u32)h->prim.count>rt147[11])rt147[11]=h->prim.count;
  hud147_active=-1;hud147_ot=0;hud147_palette=0;
}
