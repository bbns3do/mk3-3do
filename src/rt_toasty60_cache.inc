#ifdef RT60_NATIVE
#include "rt_native60.h"
extern void *TOASTY[];
static int toasty60_view(const void *img,OHEADER *out)
{
    const OBGHEADER *source=(const OBGHEADER*)img;
    if(img!=(const char*)TOASTY+16)return 0;
    out->tpage=(source->tpage<<1)+load_tpage;out->t_xoffset=source->t_xoffset;out->t_yoffset=source->t_yoffset;
    out->t_width=78;out->t_height=70;return 1;
}
#ifdef RT60_CHECK
static int toasty60_cache_testing;
static void toasty60_cache_expect(int good)
{extern void rt_fatal(const char *);if(!good){rt60_toasty[11]++;rt_fatal("TOASTY preparation mismatch");}rt60_toasty[12]++;}
static void toasty60_cache_check(void)
{
    static int done;static OHEADER view,before,old;WORD entry;
    extern unsigned char blood_anims[];
    if(done)return;done=1;toasty60_cache_testing=1;
    memset(&view,0,sizeof(view));before=view;
    toasty60_cache_expect(!toasty60_view(0,&view) && !memcmp(&view,&before,sizeof(view)));
    toasty60_cache_expect(!toasty60_view((const char*)TOASTY+17,&view) && !memcmp(&view,&before,sizeof(view)));
    toasty60_cache_expect(toasty60_view((const char*)TOASTY+16,&view) && view.t_width==78 && view.t_height==70);
    memset(&old,0,sizeof(old));old.t_width=2;old.t_height=5;
    entry=alloc_vram_legacy(blood_anims+960,&old,VCACHE_FAILED);toasty60_cache_expect(entry<MAX_VRAMMEM);
    toasty60_cache_expect(vram_cache[entry].v_cnt==1);
    toasty60_cache_expect(alloc_vram_mem((char*)TOASTY+16,&view,entry)==VCACHE_NATIVE && !vram_cache[entry].v_cnt);
    toasty60_cache_expect(view.tpage==load_tpage && !view.t_xoffset && view.t_yoffset==170 && view.t_width==78 && view.t_height==70);
    toasty60_cache_expect(alloc_vram_mem((char*)TOASTY+16,&view,VCACHE_NATIVE)==VCACHE_NATIVE);dealloc_vram_mem(VCACHE_NATIVE);
    toasty60_cache_testing=0;
}
#endif
#endif
