#ifdef RT60_FIXTURE
volatile u32 rt60_fixture[8]={0x56363046,0,0,0,0,0,0,0};
static void toasty60_fixture(void)
{
    extern const u32 LOADING_P[];static u16 palette[123];static int last=-1;
    static GrafCon gc;static Rect rect;int phase=(frame_no/8)&3,i,level=phase==0?32:phase==1?16:phase==2?0:24;
    if(!loading59_source)return;cel_flush();before_draw();SetFGPen(&gc,MakeRGB15(10,3,8));
    rect.rect_XLeft=rect.rect_YTop=0;rect.rect_XRight=320;rect.rect_YBottom=165;FillRect(cur_bitmap,&gc,&rect);
    if(phase!=last) {
        const u16 *original=(const u16*)(LOADING_P+1);
        for(i=0;i<123;i++){u16 c=original[i];palette[i]=(u16)((c&0x8000)|((((c>>10)&31)*level/32)<<10)|((((c>>5)&31)*level/32)<<5)|((c&31)*level/32));}
        LoadMk3Palette(palette,123,0,511);last=phase;rt60_fixture[2]++;
    }
    draw_textured(load_tpage,GetClut(0,511),0,170,78,70,4,4,82,4,4,74,0);
    draw_textured(load_tpage,GetClut(0,511),0,170,78,70,95,4,212,4,95,109,0);
    draw_textured(load_tpage,GetClut(0,511),0,170,78,70,310,74,232,74,310,4,0);
    draw_textured(load_tpage,GetClut(0,511),0,170,78,70,232,90,310,90,232,160,2);
    cel_flush();rt60_fixture[1]++;rt60_fixture[3]|=1u<<phase;rt60_fixture[4]=4;
}
#endif
