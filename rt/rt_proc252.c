/* v252: the first twenty process records (24 KB). A program's memory comes in pages of 32 KB: tools/build_windows.py links the
   programs that end just over the edge of a page with -DRT252_PROCHEAP, and they take the records from the heap instead. */
#include <win_port.h>
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#ifdef RT161_GAMEPLAY
#ifdef RT252_PROCHEAP
extern void *proc252_alloc(long);   /* rt_gpu.c */
extern void rt_fatal(const char *);
void proc252(void)
{
  if(!process_ram && !(process_ram=(PROCESS *)proc252_alloc(PROCESS161_HOT*sizeof(PROCESS))))rt_fatal("v252 process records");
}
#else
static PROCESS records[PROCESS161_HOT];
void proc252(void) { process_ram=records; }
#endif
#endif
