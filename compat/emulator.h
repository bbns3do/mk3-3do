/* MK3 3DO port: stand-in for the Win95 PSX emulator header */
#ifndef __emulator_h__
#define __emulator_h__
#include "psxlib.h"
#define KLUDGE_DRAWPIC  1
#define KLUDGE_DRAWFLIC 2
typedef struct { int kludgeflags; void (*ConvertPalettePSX)(void*,void*,int); } EMU;
extern EMU Emu;
typedef struct { unsigned short *pclut; unsigned short *psxclut; } KludgePic;
#endif
