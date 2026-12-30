/* Only this small loader and animation descriptors are resident in a fight.
   The legacy pixels and four packed CEL streams are read on fatality entry. */
#include "rt.h"
#include "rt_pit65.h"
#ifdef RT65_DEFER_PIT
#include "pit65_bank.h"
extern unsigned long *pit65_fixups[],*pit65_fixups_end[];
extern unsigned char pit_anims[];
extern unsigned long pit65_stage_module[],pit65_fight_blocks[];
extern void rt_free(void *,long);
const unsigned char *rt65_fatal;
volatile unsigned long rt65_pit[20]={0x56363550,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

static void bad(const char *message,const unsigned char *p,long bytes)
{
    rt65_pit[7]++;
    /* LoadFile allocates with MEMTYPE_TRACKSIZE and rounds to disc blocks. */
    if(p)rt_free((void*)p,-1);
    rt_fatal(message);
}

int rt_pit65_load(void)
{
    const unsigned char *p;
    const unsigned long *h;
    unsigned long **slot,delta,offset,count;
    long bytes=0,start;
    if(rt65_fatal)return 0;
#ifdef RT67_CACHE
    rt67_background_release();
#endif
    rt65_pit[1]++;start=rt_msec();
    p=rt_load_disc_file("BKGDS\\PITFATAL.BIN",&bytes);
    if(!p){bad("Pit fatality file unavailable",0,0);return 0;}
    h=(const unsigned long*)p;
    if(bytes!=PIT65_BYTES || h[0]!=0x50363546 || h[1]!=2 || h[2]!=PIT65_BYTES ||
       h[3]!=PIT65_RAW_BEGIN || h[4]!=PIT65_RAW_BYTES || h[5]!=PIT65_CEL_BEGIN ||
       h[6]!=PIT65_CEL_BYTES || h[7]!=PIT65_FIXUPS || h[8]!=PIT65_GEOMETRY_BEGIN ||
       h[9]!=PIT65_GEOMETRY_BYTES || h[10]!=PIT65_FULL_BLOCKS || h[11]!=PIT65_FIGHT_BLOCKS) {
        bad("Pit fatality file invalid",p,bytes);return 0;
    }
    count=(unsigned long)(pit65_fixups_end-pit65_fixups);
    if(count!=PIT65_FIXUPS){bad("Pit fatality descriptor count",p,bytes);return 0;}
    /* Validate everything before publishing any pointer or patching a header. */
    for(slot=pit65_fixups;slot<pit65_fixups_end;slot++) {
        offset=**slot;
        if(offset<PIT65_RAW_BEGIN || offset>=PIT65_CEL_BEGIN) {
            bad("Pit fatality descriptor offset",p,bytes);return 0;
        }
    }
    delta=(unsigned long)p-(unsigned long)pit_anims;
    for(slot=pit65_fixups;slot<pit65_fixups_end;slot++)**slot+=delta;
    pit65_stage_module[0]=PIT65_FULL_DIMENSIONS;
    pit65_stage_module[1]=PIT65_FULL_BLOCKS;
    pit65_stage_module[2]=(unsigned long)(p+PIT65_GEOMETRY_BEGIN);
    rt_pit65_bind(p);rt65_fatal=p;rt65_pit[2]++;rt65_pit[4]=bytes;rt65_pit[5]=bytes;
    rt65_pit[6]=count;rt65_pit[12]=(unsigned long)(rt_msec()-start);rt65_pit[13]=(unsigned long)p;
    return 1;
}

/* Called at a new VRAM-cache initialization, after old game cache records
   are cleared. GPU references are purged before the allocation is freed. */
void rt_pit65_release(void)
{
    unsigned long **slot,delta;
    if(!rt65_fatal)return;
    rt_pit65_forget(rt65_fatal,rt65_fatal+PIT65_BYTES);
    rt_pit65_bind(0);
    delta=(unsigned long)rt65_fatal-(unsigned long)pit_anims;
    for(slot=pit65_fixups;slot<pit65_fixups_end;slot++)**slot-=delta;
    pit65_stage_module[0]=PIT65_FIGHT_DIMENSIONS;
    pit65_stage_module[1]=PIT65_FIGHT_BLOCKS;
    pit65_stage_module[2]=(unsigned long)pit65_fight_blocks;
    rt_free((void*)rt65_fatal,-1);rt65_fatal=0;
    rt65_pit[3]++;rt65_pit[4]=0;rt65_pit[6]=0;rt65_pit[13]=0;
#ifdef RT67_CACHE
    rt67_background_resume();
#endif
}
#endif
