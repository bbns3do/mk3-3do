/* MK3 3DO port: stand-in for the Win95 port header (not in the archive).
   The BLOCK_* switches disable the same PSX subsystems the Win95 port did. */
#ifndef __win_port_h__
#define __win_port_h__
#include "psxlib.h"
#include "emulator.h"
#define USE_OVERLAY_LOADER 1
#define USE_LINKED_DATA 1
#define BLOCK_FILE_IO 1
#define BLOCK_IRQ_TIMER 1
#define BLOCK_VBLANK_INTERUPT 1
#define BLOCK_MKBT_ADDITIONAL_ASSEMBLY 1
#define BLOCK_SOUND_WESS 1
#define BLOCK_FPS 1
extern int iWinExit, iWinActiveState;
void Win95_OUT(char *buff);
int  Win95_Pump(void);
long Win95_timeGetTime();
int  SizeOverlay(char *fname);
long LoadOverlay(char *fname, void *dest);


#endif
