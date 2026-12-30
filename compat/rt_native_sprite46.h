#ifndef RT_NATIVE_SPRITE46_H
#define RT_NATIVE_SPRITE46_H
extern volatile unsigned long rt46_sprite[12];
#ifdef RT46_NATIVE_SPRITES
int rt_sprite46_source(const void *,int,int);
int rt_sprite46_size(const void *,int *,int *);
int rt_sprite46_draw(unsigned long *,const void *,int,int,int,int,int,int,int,int);
#endif
#endif
