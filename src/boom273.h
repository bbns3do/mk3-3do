/* v273: a floor or ceiling breaking (TS_EXP_ST1 and 2, one recording, src/mksound.c tsound 0 and 1). The arenas that break have it
   in their events file (tools/fighter_snd225.py) under a number of its own, one that is played on the select screen only
   (TS_SK_CHOOSE): under the original's two it would stand in the way of the fighters' finisher banks, which bring it themselves */
#ifndef BOOM273_H
#define BOOM273_H
#define RT273_BOOM_ID 415
#define RT273_BOOM send_code_a3(RT273_BOOM_ID)
#endif
