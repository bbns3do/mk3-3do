#ifndef RT_NATIVE_EFFECT44_H
#define RT_NATIVE_EFFECT44_H

#ifdef RT44_NATIVE_EFFECTS
extern void *fight_fx_anims[];
extern volatile unsigned long rt44_effects[6];
int rt_effect44_source(const void *,int,int);
int rt_effect44_draw(unsigned long *,const void *,int,int,int,int,int,int,int,int);
#endif

#endif
