#include "win_port.h"
#include "system.h"
#include "mksony.h"
#include "mkbkgd.h"
#include "mkobj.h"
#include "mkos.h"
#include "mkreact.h"
volatile unsigned long rt114[8]={0x53313443};
void rt114_unavailable(void){rt114[1]++;reaction_exit(current_proc->pa8);}
void rt114_unused_fx(void){rt114[2]++;process_suicide();}
