#ifndef RT_NATIVE_HUD45_H
#define RT_NATIVE_HUD45_H
extern volatile unsigned long rt45_hud[16];
#ifdef RT45_TIMING
unsigned long rt_hud45_clock(void);
#else
#define rt_hud45_clock() 0UL
#endif
#ifdef RT45_NATIVE_HUD
void rt_hud45_name(int,int);
int rt_hud45_name_asset(int);
void rt_hud45_draw(unsigned long *,int,int,int,int,int,int,int,int,int);
#endif
#endif
