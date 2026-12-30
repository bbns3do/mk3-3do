/* Native data stays resident. Original fallback banks are acquired only by
   an actual legacy decoder/reference request and then retain stable storage. */
#include "rt.h"
#include "string.h"
volatile unsigned long rt160[24]={0x53313630,
#ifdef RT160_COLD
1
#else
0
#endif
};
#ifdef RT160_COLD
static const unsigned char *cold160_banks[3];
static long cold160_sizes[3];
static const char *cold160_names[3]={"COLD\\BLOOD.BIN","COLD\\EXPLODE.BIN","COLD\\FIGHT.BIN"};
#endif
const unsigned char *rt160_legacy_image(const void *image)
{
  const unsigned char *src=(const unsigned char*)image;
#ifdef RT160_COLD
  const unsigned long *tag;unsigned long bank,offset,bytes;
  if(!src || src[0]!='C' || src[1]!='1' || src[2]!='6' || src[3]!='0')return src;
  if((unsigned long)src&3){rt160[8]++;rt_fatal("unaligned fallback resource token");}
  tag=(const unsigned long*)src;bank=tag[1];offset=tag[2];bytes=tag[3];rt160[2]++;
  if(!bank || bank>3 || bytes<4){rt160[8]++;rt_fatal("invalid fallback resource token");}
  bank--;
  if(!cold160_banks[bank]){
    cold160_banks[bank]=rt_load_disc_file(cold160_names[bank],&cold160_sizes[bank]);
    if(!cold160_banks[bank] || cold160_sizes[bank]<=0){rt160[8]++;rt_fatal("fallback bank could not be loaded");}
    rt160[3]++;rt160[4]+=(unsigned long)cold160_sizes[bank];rt160[6]|=1u<<bank;
  }
  if(offset>(unsigned long)cold160_sizes[bank] || bytes>(unsigned long)cold160_sizes[bank]-offset){rt160[8]++;rt_fatal("fallback resource outside bank");}
  return cold160_banks[bank]+offset;
#else
  return src;
#endif
}
#if defined(RT160_COLD) && defined(RT156_CHECK)
#include "cold160_checks.h"
extern void rt157_need_image_buffer(void);
extern long *idcomp_base,*idcomp_ptr;
extern unsigned char *uncompress_image(unsigned char*);
static unsigned long cold160_hash(const unsigned char *src,unsigned long bytes)
{unsigned long h=2166136261u;while(bytes--){h^=*src++;h*=16777619u;}return h;}
void rt160_cold_selftest(void)
{
  const unsigned char *src,*decoded,*first=0;long *saved;
  unsigned long i,first_hash=0,first_bytes=0;
  if(rt160[10])return;
  rt157_need_image_buffer();saved=idcomp_ptr;
  for(i=0;i<sizeof(cold160_checks)/sizeof(cold160_checks[0]);i++){
    src=rt160_legacy_image(cold160_checks[i].token);
    if(src==cold160_checks[i].token || src!=rt160_legacy_image(cold160_checks[i].token) || cold160_hash(src,cold160_checks[i].raw_bytes)!=cold160_checks[i].raw_hash){rt160[8]++;rt_fatal("fallback bank identity or original bytes changed");}
    if(!i){first=src;first_hash=cold160_checks[i].raw_hash;first_bytes=cold160_checks[i].raw_bytes;}
    idcomp_ptr=idcomp_base;
    decoded=uncompress_image((unsigned char*)cold160_checks[i].token);
    if(cold160_hash(decoded,cold160_checks[i].decoded_bytes)!=cold160_checks[i].decoded_hash){rt160[8]++;rt_fatal("fallback decode differs from original pixels");}
    rt160[9]++;
  }
  if(rt160[3]!=3 || cold160_hash(first,first_bytes)!=first_hash){rt160[8]++;rt_fatal("fallback bank lifetime");}
  idcomp_ptr=saved;rt160[10]=1;
}
#endif
