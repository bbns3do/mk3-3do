/* v179: the uppercut knock-through between two arenas that share a texture
   level but whose banks cannot both be resident (RT172_KNOCK machinery).
   A = the lower room (where the match starts), B = the room above.
     RT179_KNOCK: the Bank -> the Rooftop (LVL_CITY)
     otherwise:   the Soul Chamber -> the Balcony (LVL_SOUL, v172) */
#ifndef KNOCK179_H
#define KNOCK179_H
#ifdef RT182_KNOCK
/* v182: the Subway -> the Street (LVL_SUBWAY_STREET) */
#define KNOCK_MOD_A 0x00                  /* BKGD_SUBWAY_MOD */
#define KNOCK_MOD_B 0x01                  /* BKGD_STREET_MOD */
#define KNOCK_DESC_A subw182k_desc
#define KNOCK_DESC_B strt182k_desc
#define KNOCK_DESC_A_H "subw182k_desc.h"
#define KNOCK_DESC_B_H "strt182k_desc.h"
#define KNOCK_LEVEL_FILE "BKGDS\\ARTSBST.BIN"
#define KNOCK_B_FILE "BKGDS\\ARTSTRT.BIN"
#define KNOCK_ANIMS_A bkgd_subway_anims   /* the ceiling blocks' images */
#define KNOCK_STBREAK1 STBREAK1
#define KNOCK_ART_TOP (-108)              /* top world row of the Subway's art (the front plane's ceiling) */
#define KNOCK_TILE_CAP 80                 /* Street: 74 tiles */
#define KNOCK_TRK_THRU 143                /* TRK_THRUSUB, apart from TRK_STREET (both 43 in the Win95 table) */
#elif defined(RT179_KNOCK)
#define KNOCK_MOD_A 0x02                  /* BKGD_BANK_MOD */
#define KNOCK_MOD_B 0x03                  /* BKGD_ROOF_MOD */
#define KNOCK_DESC_A bank179k_desc
#ifdef RT179_LOCK
#define KNOCK_DESC_B roof179l_desc
#define KNOCK_DESC_B_H "roof179l_desc.h"
#else
#define KNOCK_DESC_B roof179_desc
#define KNOCK_DESC_B_H "roof179_desc.h"
#endif
#define KNOCK_DESC_A_H "bank179k_desc.h"
#define KNOCK_LEVEL_FILE "BKGDS\\ARTCITY.BIN"
#define KNOCK_B_FILE "BKGDS\\ARTROOF.BIN"
#define KNOCK_ANIMS_A bank_anims          /* the ceiling blocks' images */
#define KNOCK_STBREAK1 BANK_STBREAK1
#define KNOCK_ART_TOP (-1)                /* top world row of the Bank's art */
#define KNOCK_TILE_CAP 72                 /* Rooftop: 65 tiles */
#define KNOCK_TRK_THRU 134                /* TRK_THRUBANK, apart from TRK_ROOF (both 34 in the Win95 table) */
#else
#define KNOCK_MOD_A 0x06                  /* BKGD_SOUL_MOD */
#define KNOCK_MOD_B 0x04                  /* BKGD_TOWER_MOD */
#define KNOCK_DESC_A soul172k_desc
#define KNOCK_DESC_B balc172_desc
#define KNOCK_DESC_A_H "soul172k_desc.h"
#define KNOCK_DESC_B_H "balc172_desc.h"
#define KNOCK_LEVEL_FILE "BKGDS\\ARTSOUL.BIN"
#define KNOCK_B_FILE "BKGDS\\ARTBALC.BIN"
#define KNOCK_ANIMS_A soul_anims
#define KNOCK_STBREAK1 SOUL_STBREAK1
#define KNOCK_ART_TOP (-38)               /* the skull wall reaches 38 rows above the ceiling */
#define KNOCK_TILE_CAP 64
#define KNOCK_TRK_THRU 34
#endif
#endif
