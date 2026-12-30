typedef struct {signed char set,count;char dir[9],name[8];u32 keep,lose,run;u16 kb;} Fight228;
static const Fight228 combat112_specs[]={
{4,3,"SUBZERO","SUBZERO",0,0,0,370},
{9,1,"LAO","LAO",0,0,0,398},
#ifdef RT225_ROSTER
#include "fight228.h"
#endif
};
#ifdef RT225_ROSTER
static const Fight228 *fight228(int set)
{
  int i;for(i=0;i<(int)(sizeof(combat112_specs)/sizeof(combat112_specs[0]));i++)if(combat112_specs[i].set==set)return &combat112_specs[i];
  return 0;
}
#endif
#ifdef RT225_ROSTER
/* the memory a fighter's pictures take in a fight (his files' sizes) */
long rt228_need(int ch){const Fight228 *f=fight228(ch==17?0:ch);return f?(long)f->kb<<10:0;}
#endif
