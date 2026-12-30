/* These four source views are already prebuilt into the active native stage bank. */
extern unsigned short SAW2_TPG[],SAW4_TPG[],SAW6_TPG[],THRONEWALL_TPG[];
extern volatile unsigned long rt64_pit[];
static int pit64_view(const void *image,OHEADER *out)
{
    const OBGHEADER *source=(const OBGHEADER*)image;
    if(image==SAW2_TPG){out->t_width=151;out->t_height=79;}
    else if(image==SAW4_TPG){out->t_width=155;out->t_height=74;}
    else if(image==SAW6_TPG){out->t_width=152;out->t_height=78;}
    else if(image==THRONEWALL_TPG){out->t_width=183;out->t_height=71;}
    else return 0;
#ifdef RT65_DEFER_PIT
    if(!rt65_fatal)rt_fatal("Pit fatality preparation before load");
#endif
    out->tpage=(source->tpage<<1)+bkgd_base_tpage;
    out->t_xoffset=source->t_xoffset;out->t_yoffset=source->t_yoffset;
    return 1;
}
