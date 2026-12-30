#ifndef RT_NATIVE_COMBO48_H
#define RT_NATIVE_COMBO48_H
extern volatile unsigned long rt48_combo[22];
unsigned long rt_combo48_clock(void);
void rt_combo48_setup(unsigned long);
int rt_combo48_draw(unsigned long *,const void *,int,int,int,int,int,int,int,int,int,int,int,const void *);
#endif
