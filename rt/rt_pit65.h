#ifndef RT_PIT65_H
#define RT_PIT65_H
#ifdef RT122_GRAVE
#define rt65_fatal ((const unsigned char*)0)
#endif
#ifdef RT67_CACHE
void rt67_background_release(void);
void rt67_background_resume(void);
#endif
#ifdef RT65_DEFER_PIT
extern const unsigned char *rt65_fatal;
extern volatile unsigned long rt65_pit[20];
int rt_pit65_load(void);
void rt_pit65_release(void);
void rt_pit65_forget(const void *,const void *);
void rt_pit65_bind(const void *);
#endif
#if defined(RT65_DEFER_PIT) && defined(RT41_COMPARE)
void rt_pit65_geometry_check(void);
#endif
#if defined(RT65_FORCE_FATAL) || defined(RT65_LIFECYCLE)
extern volatile unsigned long rt65_fixture[10];
void rt_pit65_fixture(unsigned long);
#endif
#endif
