/* MK3 3DO port: sprite frames (images replaced by 'MK3C' stubs at build time).
   First-light version: draws the frame rectangle outline. */
#include "types.h"
#include "graphics.h"
#include "../compat/psxlib.h"
#include "../compat/rt_fallback57.h"

int rt_draw_stub(int id, u_short clutid, int x0, int y0, int x1, int y1, int x2, int y2,
                 int sw, int sh, int semi, Item bitmap)
{
  GrafCon gc; Rect r;
  int l = x0 < x1 ? x0 : x1, rr = x0 < x1 ? x1 : x0, t = y0 < y2 ? y0 : y2, b = y0 < y2 ? y2 : y0;
  rt57_event(RT57_STUB,0,0,0,0,sw,sh,id,clutid);
  (void)clutid; (void)sw; (void)sh; (void)semi;
  SetFGPen(&gc, MakeRGB15(31, (id * 7) & 31, 31));
  if(l < 0) l = 0;
  if(t < 0) t = 0;
  if(rr > 319) rr = 319;
  if(b > 239) b = 239;
  if(l >= rr || t >= b) return 0;
  r.rect_XLeft = l; r.rect_XRight = rr; r.rect_YTop = t; r.rect_YBottom = t + 1; FillRect(bitmap, &gc, &r);
  r.rect_YTop = b - 1; r.rect_YBottom = b; FillRect(bitmap, &gc, &r);
  r.rect_YTop = t; r.rect_XRight = l + 1; FillRect(bitmap, &gc, &r);
  r.rect_XLeft = rr - 1; r.rect_XRight = rr; FillRect(bitmap, &gc, &r);
  return 1;
}
