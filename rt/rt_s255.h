/* v255: counters only the bench builds read: left out of the discs' programs (about 100 places, some 2 KB of code) */
#ifndef RT_S255_H
#define RT_S255_H
#ifdef RT63_BENCH
#define S255(x) x
#else
#define S255(x) ((void)0)
#endif
#endif
