#ifndef RT_NATIVE_ANNOUNCE52_H
#define RT_NATIVE_ANNOUNCE52_H
#define ANNOUNCE52_ASSETS 32
typedef struct { const char *text; unsigned short w,h; short dx,dy,advance; unsigned short refw,refh; unsigned long offset,bytes,mask; short font,spacing,space; } Announce52Asset;
extern volatile unsigned long rt52_announce[22];
#ifdef RT52_STATIC_ANNOUNCE
extern const Announce52Asset rt52_assets[ANNOUNCE52_ASSETS];
int rt_fixed53_lookup(const char *,int,int,int);
int rt_announce52_lookup(const char *,int,int,int);
int rt_announce52_draw(unsigned long *,int,int,int,int,int);
#ifdef RT52_CHECK
void rt_announce52_verify(int,const void *,int,int);
#endif
#endif
#ifdef RT52_TIMING
unsigned long rt_announce52_clock(void);
void rt_announce52_record(unsigned long);
#else
#define rt_announce52_clock() 0UL
#define rt_announce52_record(x) ((void)0)
#endif
#endif
