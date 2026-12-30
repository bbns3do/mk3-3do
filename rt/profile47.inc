/* Profile-only nested CPU preparation clocks. Units are NTSC scanlines. */
#ifdef RT47_PROFILE
#define R47_CATEGORIES 21
volatile u32 rt47_profile[86]={0x56343750};
static struct { u32 start,child; int category; } r47_stack[24];
static int r47_depth;
static void r47_enter(int category)
{
  int n=r47_depth++;
  if(n>=24) { rt47_profile[85]++; rt_fatal("renderer profile nesting overflow"); }
  r47_stack[n].category=category; r47_stack[n].child=0; r47_stack[n].start=m_now();
  rt47_profile[1+category*4]++;
}
static void r47_leave(void)
{
  u32 elapsed=m_now()-r47_stack[r47_depth-1].start;
  int n=--r47_depth,at=1+r47_stack[n].category*4;
  rt47_profile[at+1]+=elapsed;
  rt47_profile[at+2]+=elapsed-r47_stack[n].child;
  if(elapsed>rt47_profile[at+3]) rt47_profile[at+3]=elapsed;
  if(n) r47_stack[n-1].child+=elapsed;
}
#endif
