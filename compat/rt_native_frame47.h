#ifndef RT_NATIVE_FRAME47_H
#define RT_NATIVE_FRAME47_H
extern volatile unsigned long rt47_hud[13];
extern volatile unsigned long rt147[32];
int rt147_hud_begin(unsigned long *,const void *,int,const int *,int,int,int);
void rt147_hud_end(int);
int rt147_hud_role(unsigned long *,int,const void *,int,int);
unsigned long rt147_clock(void);
void rt147_record(unsigned long);
#ifdef RT47_PERSISTENT_HUD
int rt_hud47_draw(unsigned long *,int,int,int,int,int,int,int,int,int,int);
#endif
#endif
