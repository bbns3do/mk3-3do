#ifndef RT_FALLBACK57_H
#define RT_FALLBACK57_H
#define RT57_RAW16 1
#define RT57_VRAM 2
#define RT57_STUB 3
#define RT57_ANNOUNCE 4
#define RT57_CODED_TEXT 5
#define RT57_CODED_BUILD 6
#ifdef RT57_AUDIT
void rt57_file(const char *,const void *,unsigned long);
void rt57_event(unsigned long,const void *,int,int,int,int,int,int,int);
void rt57_panel(void);
void rt57_probe(void);
extern unsigned long rt57_raw_reason,rt57_c8_reason;
#define RT57_RAW_REASON(n) (rt57_raw_reason=(unsigned long)(n))
#define RT57_C8_REASON(n) (rt57_c8_reason=(unsigned long)(n))
#else
#define rt57_file(a,b,c) ((void)0)
#define rt57_event(a,b,c,d,e,f,g,h,i) ((void)0)
#define rt57_panel() ((void)0)
#define RT57_RAW_REASON(n) ((void)0)
#define RT57_C8_REASON(n) ((void)0)
#endif
#endif
