static u_long *submit163_first,*submit163_end;
#if !defined(RT214_QTAB) || defined(RT67_CACHE) || defined(RT_BGCOPY) || defined(RT43_QUEUE_CHECK)
static void submit163_floor(u_long *ot,u_long *lim)
{
  int i;u_long *first=lim,*last=ot;
  /* Only visit occupied layer range; gameplay normally uses a small prefix
     of the reserved 250-slot table. Floor geometry is finalized after enqueue. */
#if defined(RT166_FLOOR_CACHE) && defined(RT56_FIXED_FLOOR) && !defined(RT56_SWEEP)
  /* v166: only the two floor prims (or the legacy one) can set flr_top, so a
     pointer test replaces a floor_bottom() call for every queued prim. */
  const u8 *f0=(const u8*)&floor56_prim[0],*f1=(const u8*)&floor56_prim[2];
  for(i=0;i<nq;i++){
    u_long *o=q[i].ot;const u8 *p=(const u8*)q[i].p;
    if(!p || o<ot || o>=lim)continue;
    if(o<first)first=o;if(o>=last)last=o+1;
    if(((p>=f0 && p<f1) || p==(const u8*)&flr_prim) && !q[i].tail && floor_bottom(q[i].p)>=240 && floor8())
      flr_top=((FloorPrim*)q[i].p)->y0<0?0:((FloorPrim*)q[i].p)->y0;
  }
#else
  for(i=0;i<nq;i++)if(q[i].p && q[i].ot>=ot && q[i].ot<lim) {
    if(q[i].ot<first)first=q[i].ot;if(q[i].ot>=last)last=q[i].ot+1;
    if(!q[i].tail && floor_bottom(q[i].p)>=240 && floor8())
      flr_top=((FloorPrim*)q[i].p)->y0<0?0:((FloorPrim*)q[i].p)->y0;
  }
#endif
  submit163_first=first;submit163_end=last;
}
#endif
static void submit163_draw(u_long *ot,u_long *lim)
{
  u_long *slot;int at;
  for(slot=submit163_first;slot<submit163_end;slot++)for(at=(int)*slot-1;at>=0;at=(int)(q[at].link&65535u)-1)if(q[at].p) {
    if(q[at].tail) {
      CCB *head=(CCB*)((u32)q[at].p&~1u),*tail=q[at].tail;
      tail->ccb_Flags&=~CCB_LAST;tail->ccb_NextPtr=0;
      if(blast)blast->ccb_NextPtr=head;else bfirst=head;blast=tail;
#ifdef RT_FPS
      m_cels+=q[at].link>>16;
#endif
      rt43_stats[4]+=q[at].link>>16;rt163[7]++;rt163[8]+=q[at].link>>16;
    } else {draw_prim(q[at].p);rt43_stats[4]++;rt163[9]++;}
  }
}
#ifdef RT214_QTAB
/* v214: the floor prims' entries are found through their tag marks (per pool generation), the slot
   range is the drawn table's pool's */
static void submit212_floor(u_long *ot,u_long *lim)
{
  int best=-1,k,pool=q214_pool(ot);
  void *cand[3];
  cand[0]=&floor56_prim[0];cand[1]=&floor56_prim[1];cand[2]=&flr_prim;
  for(k=0;k<3;k++){
    u32 t=*(u32*)cand[k];int j=(int)(t&0xffff),pk;
    if(j>=NQ)continue;
    pk=Q214_POOL_OF(j);
    if(((t>>16)&0xff)==(u32)q214_gen[pk] && j-q214_base[pk]<q214_n[pk] && q[j].p==cand[k] && !q[j].tail && q[j].ot>=ot && q[j].ot<lim && j>best &&
       floor_bottom(q[j].p)>=240 && floor8())best=j;
  }
  if(best>=0)flr_top=((FloorPrim*)q[best].p)->y0<0?0:((FloorPrim*)q[best].p)->y0;
  {
    u_long *first=lim,*last=ot;
    if(q214_lo[pool]<lim && q214_hi[pool]>=ot){first=q214_lo[pool]<ot?ot:q214_lo[pool];last=q214_hi[pool]+1>lim?lim:q214_hi[pool]+1;}
    if(q214_n[Q214_ORPHAN] && q214_lo[Q214_ORPHAN]<lim && q214_hi[Q214_ORPHAN]>=ot){
      if(q214_lo[Q214_ORPHAN]<first)first=q214_lo[Q214_ORPHAN]<ot?ot:q214_lo[Q214_ORPHAN];
      if(q214_hi[Q214_ORPHAN]+1>last)last=q214_hi[Q214_ORPHAN]+1>lim?lim:q214_hi[Q214_ORPHAN]+1;}
    submit163_first=first;submit163_end=last;
  }
}
#elif defined(RT212_QFAST)
/* v212: the used slot range is kept as entries are made (rt_submit163.inc) and the floor top
   comes from the floor primitives' own queue entries, instead of a pass over the whole queue */
static void submit212_floor(u_long *ot,u_long *lim)
{
  int best=-1,k;
  void *cand[3];
  cand[0]=&floor56_prim[0];cand[1]=&floor56_prim[1];cand[2]=&flr_prim;
  for(k=0;k<3;k++){
    u32 t=*(u32*)cand[k];int j=(int)(t&0xffff);
    if(((t>>16)&0xff)==(u32)qgen8 && j<nq && q[j].p==cand[k] && !q[j].tail && q[j].ot>=ot && q[j].ot<lim && j>best &&
       floor_bottom(q[j].p)>=240 && floor8())best=j;
  }
  if(best>=0)flr_top=((FloorPrim*)q[best].p)->y0<0?0:((FloorPrim*)q[best].p)->y0;
  {
    u_long *first=lim,*last=ot;
    if(q212_lo<lim && q212_hi>=ot){first=q212_lo<ot?ot:q212_lo;last=q212_hi+1>lim?lim:q212_hi+1;}
    for(k=0;k<q212_kept && k<nq;k++){u_long *o=q[k].ot;if(q[k].p && o>=ot && o<lim){if(o<first)first=o;if(o>=last)last=o+1;}}
    submit163_first=first;submit163_end=last;
  }
}
#endif
