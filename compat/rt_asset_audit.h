#ifndef RT_ASSET_AUDIT_H
#define RT_ASSET_AUDIT_H

#ifdef RT44_AUDIT
unsigned long rt44_clock(void);
void rt44_event(unsigned long,const void *,int,int,int,int,int,int,int,
                unsigned long,unsigned long);
void rt44_file(const char *,const void *,unsigned long);
#else
#define rt44_clock() 0ul
#define rt44_event(op,src,stride,u,v,w,h,kind,clut,start,bytes) ((void)0)
#define rt44_file(name,src,bytes) ((void)0)
#endif

#endif
