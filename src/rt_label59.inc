/* Native preparation for already-converted control-panel labels. */
#ifdef RT59_NATIVE
#include "rt_native59.h"
extern void *hit_s[],*damage_s[],*DANGER[];
static int label59_view(const void *img,OHEADER *out)
{
    int id=0;const OBGHEADER *source=(const OBGHEADER*)img;
    if((unsigned long)img-(unsigned long)DANGER>(unsigned long)((const char*)hit_s+16)-(unsigned long)DANGER)return 0;
    if(img==(const char*)hit_s+16)id=1;
    else if(img==(const char*)damage_s+16)id=2;
    else if(img==(const char*)DANGER+16)id=3;
    if(!id)return 0;
    out->tpage=(source->tpage<<1)+control_floor_tpage;
    out->t_xoffset=source->t_xoffset;out->t_yoffset=source->t_yoffset;
    /* A legacy permanent cache hit returns its complete canonical header,
       including dimensions, even if the incoming view requests another size. */
    out->t_width=id==1?26:id==2?65:43;out->t_height=id==3?9:10;
    return id;
}
#ifdef RT59_CHECK
static int label59_testing;
static void label59_expect(int good)
{
    extern void rt_fatal(const char *);
    if(!good){rt59_native[9]++;rt_fatal("native label preparation mismatch");}
    rt59_native[11]++;
}
static void label59_check(void)
{
    static int done;static OHEADER view,before,old;
    static const void *images[3];int i,id;WORD entry,refs;
    extern unsigned char blood_anims[];
    if(done)return;done=1;label59_testing=1;
    images[0]=(const char*)hit_s+16;images[1]=(const char*)damage_s+16;images[2]=(const char*)DANGER+16;
    for(i=0;i<3;i++) {
        memset(&view,0,sizeof(view));view.t_width=i==0?26:i==1?65:43;view.t_height=i==2?9:10;
        before=view;label59_expect(!label59_view(0,&view) && !memcmp(&view,&before,sizeof(view)));
        label59_expect(!label59_view((const char*)images[i]+1,&view) && !memcmp(&view,&before,sizeof(view)));
        view.t_width=0;view.t_height=1;
        label59_expect(label59_view(images[i],&view)==i+1 && view.t_width==before.t_width && view.t_height==before.t_height);
        memset(&old,0,sizeof(old));old.t_width=2;old.t_height=5;
        entry=alloc_vram_legacy(blood_anims+960,&old,VCACHE_FAILED);label59_expect(entry<MAX_VRAMMEM);
        refs=vram_cache[entry].v_cnt;label59_expect(refs==1);
        id=alloc_vram_mem((void*)images[i],&view,entry);
        label59_expect(id==VCACHE_NATIVE && vram_cache[entry].v_cnt==0);
        label59_expect(view.t_width==before.t_width && view.t_height==before.t_height &&
            view.tpage==control_floor_tpage && view.t_xoffset==(i==0?65:i==1?0:139) && view.t_yoffset==(i==2?41:0));
        id=alloc_vram_mem((void*)images[i],&view,VCACHE_NATIVE);label59_expect(id==VCACHE_NATIVE);
        dealloc_vram_mem(VCACHE_NATIVE);
    }
    label59_testing=0;
}
#endif
#endif
