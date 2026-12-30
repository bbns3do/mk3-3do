/* v236: Smoke's rings: one game object a fighter carries them all (src/mkfx.c rt228_smoker), drawn by rt236_rings
   (rt/rt_sprite46.inc). x, y: the ring's animation point in the world, 16.16; age in ticks, -1: none */
typedef struct { long x,y,vx,vy; short age,flip; } RING236;
typedef struct { const void *img; short w,h,ox,oy; } PUFF236;
extern RING236 rt236_ring[2][5];
extern PUFF236 rt236_puff[5];
int rt236_rings(unsigned long *ot,int side,int dx,int dy,int clut);
