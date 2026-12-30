/* v182: register the Subway's and the Street's scenery palettes in the order of
   their stage banks (kept apart from bkgdsbst.c, which declares some of the same
   palettes with another type). */
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#include "mkpal.h"
extern void rt127_set_palette(int,int);
#ifdef RT182_KNOCK
#include "subw182k_palette.h"
#include "strt182k_palette.h"
#define subw182_pal_sources subw182k_pal_sources
#define strt182_pal_sources strt182k_pal_sources
#endif
#if defined(RT182_SUBWAY) && !defined(RT182_KNOCK)
#include "subw182_palette.h"
#endif
#if defined(RT182_SUBWAY) || defined(RT182_KNOCK)
void rt182_subway_palettes(void)
{int i;for(i=0;i<sizeof(subw182_pal_sources)/sizeof(subw182_pal_sources[0]);i++)rt127_set_palette(i,get_back_pal((WORD *)subw182_pal_sources[i]));}
#endif
#if defined(RT182_STREET) && !defined(RT182_KNOCK)
#include "strt182_palette.h"
#endif
#if defined(RT182_STREET) || defined(RT182_KNOCK)
void rt182_street_palettes(void)
{int i;for(i=0;i<sizeof(strt182_pal_sources)/sizeof(strt182_pal_sources[0]);i++)rt127_set_palette(i,get_back_pal((WORD *)strt182_pal_sources[i]));}
#endif

#ifdef RT182_OBJPLANES
/* v182: the Subway's scenery objects that never move on their lists (rail
   gleams on lists 1 and 2, rails on list 3, the lit and the unlit platform
   lights that list 4 switches between) are composed offline into planes 1, 2,
   3, 4 (lit) and 6 (unlit). A list is drawn as its plane only while it holds
   exactly the objects the calla made. */
static OBJECT *rt182_heads[7];static int rt182_counts[7];
static int rt182_len(OBJECT *o){int n=0;while(o && n<64){n++;o=o->olink;}return n;}
void rt182_note_lists(OBJECT *lit,OBJECT *unlit)
{
  rt182_heads[1]=baklst1;rt182_counts[1]=rt182_len(baklst1);
  rt182_heads[2]=baklst2;rt182_counts[2]=rt182_len(baklst2);
  rt182_heads[3]=baklst3;rt182_counts[3]=rt182_len(baklst3);
  rt182_heads[4]=lit;rt182_counts[4]=rt182_len(lit);
  rt182_heads[6]=unlit;rt182_counts[6]=rt182_len(unlit);
}
/* the plane that stands for list n (1..4) as it is now, else 0 */
int rt182_objplane(int n)
{
  OBJECT *h=n==1?baklst1:n==2?baklst2:n==3?baklst3:baklst4;
  if(!h)return -1;                      /* an empty list: nothing to draw */
  if(n==4){
    if(h==rt182_heads[4] && rt182_len(h)==rt182_counts[4])return 4;
    if(h==rt182_heads[6] && rt182_len(h)==rt182_counts[6])return 6;
    return 0;
  }
  return h==rt182_heads[n] && rt182_len(h)==rt182_counts[n] ? n : 0;
}
/* The rails (list 3: two rows of fully opaque images, 322 texels wide at world x
   480, list 3 does not scroll) cover two bands of floor rows completely. Returns
   the bands as floor rows [b[0],b[1]) and [b[2],b[3]) for a floor whose top is at
   screen row y0, or 0 when the rails are not all there or do not span the screen. */
int rt182_floor_skip(int y0,int *b)
{
  int wy=worldtly.u.intpos,wx=worldtlx3.u.intpos;
  if(load_bkgd!=BKGD_SUBWAY_MOD || rt182_objplane(3)!=3 || wx<480 || wx>482)return 0;
  b[0]=176-wy-y0;b[1]=184-wy-y0;b[2]=195-wy-y0;b[3]=204-wy-y0;
  return 1;
}
#endif
