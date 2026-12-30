/* Test-only overlay: both loading views, scaling, mirroring, STP and live palettes. */
#ifdef RT59_FIXTURE
volatile u32 rt59_fixture[8]={0x56353946,0,0,0,0,0,0,0};
static void loading59_fixture(void)
{
    extern const u32 LOADING_P[];
    static u16 palette[123];static int last=-1;
    int phase=(frame_no/8)&3,i,level=phase==0?32:phase==1?16:phase==2?0:24;
    static GrafCon gc;static Rect rect;
    if(!loading59_source)return;
    cel_flush();
    before_draw();SetFGPen(&gc,MakeRGB15(10,3,8));
    rect.rect_XLeft=rect.rect_YTop=0;rect.rect_XRight=320;rect.rect_YBottom=155;
    FillRect(cur_bitmap,&gc,&rect);
    if(phase!=last) {
        const u16 *original=(const u16*)(LOADING_P+1);
        for(i=0;i<123;i++) {
            u16 c=original[i];int r=(c&31)*level/32,g=((c>>5)&31)*level/32,b=((c>>10)&31)*level/32;
            palette[i]=(u16)((c&0x8000)|(b<<10)|(g<<5)|r);
        }
        LoadMk3Palette(palette,123,0,511);last=phase;rt59_fixture[2]++;
    }
    draw_textured(load_tpage,GetClut(0,511),92,170,153,23,8,8,161,8,8,31,0);
    draw_textured(load_tpage,GetClut(0,511),92,200,92,14,190,12,282,12,190,26,0);
    draw_textured(load_tpage,GetClut(0,511),92,170,153,23,8,48,238,48,8,82,0);
    draw_textured(load_tpage,GetClut(0,511),92,200,92,14,280,100,188,100,280,114,0);
    draw_textured(load_tpage,GetClut(0,511),92,200,92,14,100,135,192,135,100,149,2);
    cel_flush();rt59_fixture[1]++;rt59_fixture[3]|=1u<<phase;rt59_fixture[4]=5;
}
#endif
