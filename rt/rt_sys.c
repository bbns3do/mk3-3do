/* MK3 3DO port runtime: system glue the Win95 build got from its (missing)
   port layer.  No MK3 headers here on purpose: these are plain stand-ins.

   - sound / CD audio / FMV: the 3DO port has no audio yet -> no-ops
   - files: texture binaries are disc files kept resident after first use;
     character files are read straight into the player heap they are
     loaded to
   - misc PSX/Win95 calls that have no meaning on the 3DO -> no-ops */
#include <string.h>
#include "rt.h"

/* ---------------------------------------------------------------- files */

#include "rt_fix_prog.h"   /* v228: rt/rt_fix.h's lines for this program's fighters (tools/fix228.py, by tools/build_windows.py) */
extern void rt_free(void *p, long size);   /* rt_gpu.c: FreeMem */        /* generated: program-data pointers inside character files */

/* Stage texture banks are read on first use and retained. Native-only
   UI banks use stable asset identities instead of redundant raw copies. */
#ifdef RT172_KNOCK
#include "knock179.h"
#endif
static RtFile files[] = {
  { "BKGDS\\CONTROLP.BIN", 0, 0 },
  { "BKGDS\\FONT.BIN",     0, 0 },
  { "BKGDS\\LOADING.BIN",  0, 0 },
#ifdef RT201_PSEL
  { "ATTRACT\\ARTPSEL.BIN", 0, 0 },   /* v201: the character select screen's bank (LVL_SELECT); freed after the pick (after the first three: RT140 serves those from the program) */
#endif
#if defined(RT182_SUBWAY) || defined(RT182_STREET) || defined(RT182_KNOCK)
  { "BKGDS\\ARTSBST.BIN", 0, 0 },   /* v182: the level file of the Subway and the Street (LVL_SUBWAY_STREET) */
#elif defined(RT179_BANK) || defined(RT179_ROOF) || defined(RT179_KNOCK)
  { "BKGDS\\ARTCITY.BIN", 0, 0 },   /* v179: the level file of the Bank and the Rooftop (LVL_CITY) */
#elif defined(RT198_PIT)
  { "BKGDS\\ARTPIT.BIN", 0, 0 },   /* v198: the Pit 3 bank */
#elif defined(RT199_PORTAL)
  { "BKGDS\\ARTPORTA.BIN", 0, 0 },   /* v199: the Hidden Portal bank (the game's level file name) */
#elif defined(RT245_KAHN)
  { "BKGDS\\ARTMOCK.BIN", 0, 0 },   /* v245: Shao Kahn's Pit */
#elif defined(RT193_TEMPLE)
  { "BKGDS\\ARTTEMP.BIN", 0, 0 },   /* v193: the Temple bank */
#elif defined(RT176_BELL)
  { "BKGDS\\ARTBELL.BIN", 0, 0 },   /* v176: the Bell Tower bank */
#elif defined(RT172_TOWER)
  { "BKGDS\\ARTSOUL.BIN", 0, 0 },   /* v172: the level file of the Soul and the Balcony (LVL_SOUL); here, the Balcony bank */
#elif defined(RT170_SOUL)
  { "BKGDS\\ARTSOUL.BIN", 0, 0 },
#elif defined(RT168_BRIDGE)
  { "BKGDS\\ARTBRIG.BIN", 0, 0 },
#elif defined(RT122_GRAVE)
  { "BKGDS\\ARTGRAV.BIN", 0, 0 },
#elif defined(RT64_PIT)
  { "BKGDS\\ARTPIT.BIN",   0, 0 },
#else
  { "BKGDS\\ARTSOUL.BIN",  0, 0 },
  { "BKGDS\\FLRSOUL.BIN",  0, 0 },
#endif
  { 0, 0, 0 }
};

static int dos_eq(const char *a, const char *b)
{
  for(;;)
    {
      char x = *a++, y = *b++;
      if(x == '/') x = '\\';
      if(y == '/') y = '\\';
      if(x >= 'a' && x <= 'z') x -= 32;
      if(y >= 'a' && y <= 'z') y -= 32;
      if(x != y) return 0;
      if(x == 0) return 1;
    }
}

const RtFile *rt_find_file(const char *name)
{
  RtFile *f;
  if(name == 0 || (unsigned long)name < 0x100) return 0;
  for(f = files; f->name; f++)
    if(dos_eq(f->name, name))
      {
        if(!f->start)
          {
            long n = 0;
#ifdef RT140_NATIVE_FILES
            if(f-files<3){
              extern const unsigned char *rt_native_file140(int);
              f->start=rt_native_file140((int)(f-files)+1);f->end=f->start+4;
              rt_static_texture_range(f->start,f->end);return f;
            }
#endif
#ifdef RT172_KNOCK
            if(dos_eq(f->name, KNOCK_LEVEL_FILE))
              {
                extern const unsigned char *rt172_first_load(long *);
                f->start = rt172_first_load(&n);
              }
            else
#endif
            f->start = rt_load_disc_file(f->name, &n);
            if(!f->start) { rt_fatal("resident texture file allocation failed");return 0; }
            f->end = f->start + n;
            rt_static_texture_range(f->start, f->end);
          }
        return f;
      }
  rt_debug("no file: %s", name);
  return 0;
}

#ifdef RT201_PSEL
/* v201: give back a level file read with rt_find_file (the select screen's bank, once the
   player has picked). The caller makes sure nothing draws from it any more. */
void rt_release_file(const char *name)
{
  RtFile *f;
  for(f=files;f->name;f++)
    if(dos_eq(f->name,name) && f->start){rt_free((void*)f->start,(long)(f->end-f->start));f->start=f->end=0;return;}
}
#endif
#ifdef RT172_KNOCK
/* v172: the level file's range follows the bank in the shared slot (rt_gpu.c). */
const unsigned char *rt172_set_level_file(const unsigned char *start,long n)
{
  RtFile *f;
  for(f=files;f->name;f++)if(dos_eq(f->name,KNOCK_LEVEL_FILE))break;
  if(!f->name)rt_fatal("v172 level file");
  f->start=start;f->end=start+n;
  rt_static_texture_range(f->start,f->end);
  return f->start;
}
#endif

#ifdef RT201_FIGHT
/* v243: the match is over and nothing of it is drawn again (rt_cont243.inc): the arena's pictures give back their memory */
void rt243_files_free(void)
{
  RtFile *f;
  for(f=files;f->name;f++){
#ifdef RT140_NATIVE_FILES
    if(f-files<3)continue;   /* (in the program) */
#endif
#ifdef RT172_KNOCK
    if(dos_eq(f->name,KNOCK_LEVEL_FILE)){extern void rt243_slot_free(void);if(f->start)rt243_slot_free();f->start=f->end=0;continue;}   /* a part of the slot */
#endif
    if(f->start){rt_free((void*)f->start,(long)(f->end-f->start));f->start=f->end=0;}
  }
}
#endif

/* heap copies made by LoadOverlay: dest range -> linked source */
#define NCOPIES 16
static struct { unsigned char *dest; const unsigned char *src; long size; } copies[NCOPIES];
static int ncopies;

void rt_note_copy(void *dest, const unsigned char *src, long size)
{
  int i;
  for(i = 0; i < ncopies; i++)               /* replace an overlapping record */
    if(copies[i].dest == (unsigned char*)dest) break;
  if(i == ncopies)
    {
      if(ncopies == NCOPIES) i = 0;
      else ncopies++;
    }
  copies[i].dest = (unsigned char*)dest; copies[i].src = src; copies[i].size = size;
}

const unsigned char *rt_origin(const void *p)
{
  int i;
  const unsigned char *q = (const unsigned char*)p;
  for(i = 0; i < ncopies; i++)
    if(q >= copies[i].dest && q < copies[i].dest + copies[i].size)
      return copies[i].src + (q - copies[i].dest);
  return q;
}

/* ------------------------------------------------------------ player heaps */

unsigned char *rt_heaps[2];                 /* p1_heap, p2_heap (mksony.h) */
#define RT_HEAP_HALF 14336                  /* = compat/psxlib.h */

#if defined(RT61_CODED_METER) && defined(RT_FPS) && !defined(RT45_NO_METER)
/* Use two 16 KiB player heaps inside the current program reservation.
   Neither heap grows the measured task reservation in this fixed-match build.
   The previous single-heap layout reused the former 16-bit meter footprint.
   Reuse the existing static footprint for the boot
   player heap. Merely shrinking the image leaves this space inside the
   loader's existing page reservation. This heap already lives for the task's
   lifetime: boot_block is excluded from the block-replacement free path. */
static unsigned long meter61_boot_heap[RT_HEAP_HALF / 2];
#endif

static const struct { const char *file; long off; void *addr; } fixups[] = { RT_FIXUPS { 0, 0, 0 } };

static int is_char_file(const char *n)
{
  return !(n[0] == 'B' && n[1] == 'K' && n[2] == 'G' && n[3] == 'D');
}

static void rt_apply_fixups(const char *fname, unsigned char *dest)
{
  int i;
  for(i = 0; fixups[i].file; i++)
    if(dos_eq(fixups[i].file, fname))
      {
        unsigned char *w = dest + fixups[i].off;
        unsigned long a = (unsigned long)fixups[i].addr;
        w[0] = (unsigned char)(a >> 24); w[1] = (unsigned char)(a >> 16); w[2] = (unsigned char)(a >> 8); w[3] = (unsigned char)a;
      }
}
#ifdef RT216_FINISH
/* v216: a fighter's finisher overlay (SUBZEROF.BIN and so on): tables and frame stubs in a
   block of its own, its frames (FILE.CEL + chunks, a frame set of its own) and the
   finisher-only frames of both fighting banks (chunks 32 and up, left on the disc in a
   fight). They stay until the program ends: a fatality ends the match.
   [1] overlays loaded [2] their bytes [3] deferred chunks loaded [4] their bytes
   [5] free memory before [6] after */
volatile unsigned long rt216f[12]={0x46323136};   /* [8] banner loads [9] banners shown [10] bonus_count with a death blow */
extern void rt216_cels_deferred(const char *binname,int set);
extern unsigned long rt216_free_now(void);
static unsigned char *rt216_unpack(const char *fname, unsigned char *p, long n);
void *rt216_fatal_load(char *fname,const char *main1,int set1,const char *main2,int set2)
{
  long n = rt_disc_file_size(fname);
  unsigned char *p;
  if(!rt216f[5]) rt216f[5] = rt216_free_now();
#ifdef RT216_FATALTEST
  { extern volatile unsigned long rt216miss[36], rt63_bench[]; rt216miss[35] = rt63_bench[2]; }
#endif
#ifdef RT215_FRAMEUSE
  { extern volatile unsigned short rt215fu[2][512]; int i; for(i = 0; i < 1024; i++) (&rt215fu[0][0])[i] = 0; }   /* v216 test: frames drawn from here on */
#endif
  if(n <= 0) { rt_fatal("v216 finisher file missing"); return 0; }
  { extern void rt216_release_unused(void); rt216_release_unused(); }
#ifdef RT216_DEFERRED
  if(main1) rt216_cels_deferred(main1,set1);
  if(main2 && set2!=set1) rt216_cels_deferred(main2,set2);
#else
  (void)main1; (void)main2; (void)set1; (void)set2;
#endif
  { extern void *rt216_alloc(long n); p = (unsigned char*)rt216_alloc((n + 2047) & ~2047L); }   /* the reader fills whole blocks */
  if(!p) { rt_fatal("v216 finisher overlay memory"); return 0; }
  if(rt_read_disc_file(fname, p, (n + 2047) & ~2047L) != n) { rt_fatal("v216 finisher overlay read"); return 0; }
  { unsigned char *b = rt216_unpack(fname, p, n);   /* packed: the frames came in the same read */
    if(b) p = b; else { extern void rt_cels_load(const char *binname); rt_cels_load(fname); } }
  rt_apply_fixups(fname, p);
  rt216f[1]++; rt216f[2] += (unsigned long)n;
  rt216f[6] = rt216_free_now();
  return p;
}
/* v216: a packed fatality file (tools/pack216.py): the code part's address, its frames registered */
static unsigned char *rt216_unpack(const char *fname, unsigned char *p, long n)
{
  extern int rt216_cels_mem(const unsigned char *h, long n, const unsigned char **chunks, const long *sizes, int nch);
  const unsigned long *w = (const unsigned long *)p;
  const unsigned char *ch[48]; long cs[48]; unsigned long k, nch;
  if(n < 24 || w[0] != 0x46323136ul) return 0;   /* 'F216' */
  nch = w[5];
  if(nch > 48 || 24 + 8 * nch > (unsigned long)n || w[1] + w[2] > (unsigned long)n || w[3] + w[4] > (unsigned long)n) { rt_fatal("v216 packed finisher file"); return 0; }
  for(k = 0; k < nch; k++) { ch[k] = p + w[6 + 2 * k]; cs[k] = (long)w[7 + 2 * k]; }
  if(!rt216_cels_mem(p + w[3], (long)w[4], ch, cs, (int)nch)) { rt_fatal("v216 packed finisher frames"); return 0; }
  (void)fname;
  return p + w[1];
}
/* v216: a finisher banner (FXDATA\\FATAL.BIN: tables and frame stubs; frames in FATAL.CEL) */
/* v216: rt216_fatal_prepare loads the FATALITY banner as the fatality starts (inside its load
   pause); the request at the end of the fatality then takes it from here instead of stopping the
   game for its four files */
static unsigned char *rt216_fx_pre; static const char *rt216_fx_prename;
static int rt216_dos_same(const char *a, const char *b){while(*a && *a == *b){a++;b++;}return *a == *b;}
void rt216_fx_preload(char *fname)
{
  extern unsigned char *rt216_fx_load(char *fname);
  if(rt216_fx_pre || !fname || (unsigned long)fname < 0x100) return;
  rt216_fx_pre = rt216_fx_load(fname); rt216_fx_prename = fname; rt216f[8]--;   /* counted when it is asked for */
}
unsigned char *rt216_fx_load(char *fname)
{
  long n;
  unsigned char *p;
  if(rt216_fx_pre && fname && (unsigned long)fname >= 0x100 && rt216_dos_same(fname, rt216_fx_prename)) { rt216f[8]++; return rt216_fx_pre; }
  n = (fname && (unsigned long)fname >= 0x100) ? rt_disc_file_size(fname) : 0;
  if(n <= 0) return 0;
  { extern void *rt216_alloc(long n); p = (unsigned char*)rt216_alloc((n + 2047) & ~2047L); }
  if(!p) { rt_fatal("v216 finisher banner memory"); return 0; }
  if(rt_read_disc_file(fname, p, (n + 2047) & ~2047L) != n) { rt_fatal("v216 finisher banner read"); return 0; }
  { unsigned char *b = rt216_unpack(fname, p, n);
    if(b) p = b; else { extern void rt_cels_load(const char *binname); rt_cels_load(fname); } }
  rt_apply_fixups(fname, p);
  rt216f[8]++;
  return p;
}
#endif
static long load_char_file(char *fname, unsigned char *dest)
{
  long n = rt_read_disc_file(fname, dest, RT_HEAP_HALF);
  int i;
  if(n <= 0) { rt_fatal("character file missing or exceeds heap capacity");return 0; }
  for(i = 0; fixups[i].file; i++)
    if(dos_eq(fixups[i].file, fname))
      {
        unsigned char *w = dest + fixups[i].off;
        unsigned long a = (unsigned long)fixups[i].addr;
        w[0] = (unsigned char)(a >> 24); w[1] = (unsigned char)(a >> 16); w[2] = (unsigned char)(a >> 8); w[3] = (unsigned char)a;
      }
  return n;
}

/* a character file loaded to a player heap.  Heaps are backed by at most two
   blocks; a heap whose file is already in a block just points at it (the
   character data is read-only during a fight), so Kano and Noob Saibot
   (both KANO\\KANO.BIN) share one block. */
static unsigned char *block[2];
static char block_file[2][32];
static long block_size[2], block_cap[2];
static unsigned char *boot_block;
static unsigned char *boot_block2;

static long load_to_heap(char *fname, unsigned char *dest)
{
  int h = dest == rt_heaps[0] ? 0 : dest == rt_heaps[1] ? 1 : -1;
  int b, other_b = -1;
  long n;
  if(h < 0) return load_char_file(fname, dest);
  for(b = 0; b < 2; b++)
    if(block[b] && block_file[b][0] && dos_eq(block_file[b], fname))
      {
        rt_heaps[h] = block[b];
#ifdef RT63_BENCH
        rt_debug("heap %d -> block %d (%s already loaded)", h + 1, b, fname);
#endif
        return block_size[b];
      }
  for(b = 0; b < 2; b++)
    if(block[b] && rt_heaps[1 - h] == block[b] && block_file[b][0]) other_b = b;
  b = other_b == 0 ? 1 : 0;
  {
    /* blocks are sized to the file (character files are small: tables and stubs) */
    long need = RT_HEAP_HALF;   /* (v256: 14 KB; the largest file is 13,088 bytes and nothing is written past it: a finisher has its own block) */
    if(block[b] && block_cap[b] < need) { if(block[b] != boot_block && block[b] != boot_block2) rt_free(block[b], block_cap[b]); block[b] = 0; }   /* (the boot block stays: player_heap points at it) */
    if(!block[b]) { block[b] = rt_player_heap(need); block_cap[b] = need; }
  }
  n = load_char_file(fname, block[b]);
  strncpy(block_file[b], fname, 31); block_size[b] = n;
  rt_heaps[h] = block[b];
#ifdef RT63_BENCH
  rt_debug("heap %d -> block %d: loaded %s (%ld bytes)", h + 1, b, fname, n);
#endif
  { extern void rt_cels_load(const char *binname); rt_cels_load(fname); }   /* its frames: FILE.CEL + chunks */
  return n;
}

/* Win95 overlay loader API (mkfile.c, USE_OVERLAY_LOADER) */
int SizeOverlay(char *fname)
{
  const RtFile *f;
  if(is_char_file(fname)) return (int)rt_disc_file_size(fname);
  f = rt_find_file(fname);
  return f ? (int)(f->end - f->start) : 0;
}

long LoadOverlay(char *fname, void *dest)
{
  const RtFile *f;
  long n;
  if(fname && (unsigned long)fname >= 0x100 && dest && is_char_file(fname)) return load_to_heap(fname, (unsigned char*)dest);
  f = rt_find_file(fname);
  if(!f || !dest) return 0;
  n = f->end - f->start;
  memcpy(dest, f->start, n);
  rt_note_copy(dest, f->start, n);
  return n;
}

/* resident file data (texture binaries are used in place, not copied) */
char *rt_file_data(char *fname)
{
  const RtFile *f = rt_find_file(fname);
  return f ? (char*)f->start : 0;
}

/* loads so that the file ends at dest (fatality/fx overlays) */
long LoadOverlayBelow(char *fname, void *dest)
{
  const RtFile *f;
  long n;
  unsigned char *d;
  if(fname && (unsigned long)fname >= 0x100 && is_char_file(fname))
    {
      n = rt_disc_file_size(fname);
      if(n <= 0) return 0;   /* v176: the FATALITY banners (FXDATA) are not on this disc: the caller skips them */
      d = (unsigned char*)dest - n;
      d -= ((unsigned long)d & 3);
      return load_char_file(fname, d);
    }
  f = rt_find_file(fname);
  if(!f) return 0;
  n = f->end - f->start;
  d = (unsigned char*)dest - n;
  d -= ((unsigned long)d & 3);
  memcpy(d, f->start, n);
  rt_note_copy(d, f->start, n);
  return n;
}

int AllocLoadOverlay(char *fname, void **pbuf) { (void)fname; *pbuf = 0; return 0; }

/* PSX-style module file io (only reached by non-Win95 paths) */
void *module_os_open(char *name) { return (void*)rt_find_file(name); }
int module_os_size(void *f) { const RtFile *r = (const RtFile*)f; return r ? (int)(r->end - r->start) : 0; }
int module_os_read(void *dest, int n, void *f)
{
  const RtFile *r = (const RtFile*)f;
  if(!r) return 0;
  memcpy(dest, r->start, n);
  rt_note_copy(dest, r->start, n);
  return n;
}
int module_os_seek(void *f, int pos, int mode) { (void)f; (void)pos; (void)mode; return 0; }
int module_os_close(void *f) { (void)f; return 0; }
int read(int fd, void *p, int n) { (void)fd; (void)p; (void)n; return 0; }
int write(int fd, const void *p, int n) { (void)fd; (void)p; (void)n; return n; }

/* ------------------------------------------------------- sound / cd / fmv */
/* No audio in this port yet: every sound/CD/FMV entry point is a no-op. */
#ifndef RT167_SOUND /* v167: sound effects live in rt_snd167.c */
unsigned long PsxSoundInit(char *p) { (void)p; return 0; }
void PsxSoundLoadClear(void) {}
void PsxSoundLoadData(int a) { (void)a; }
void PsxSoundLoadDataLoadPerm(int a) { (void)a; }
void PsxSoundLoadFighter1(int a) { (void)a; }
void PsxSoundLoadFighter2(int a) { (void)a; }
void PsxSoundLoadFighter1Animality(int a) { (void)a; }
void PsxSoundLoadFighter2Animality(int a) { (void)a; }
void PsxSoundLoadFighter1Babality(int a) { (void)a; }
void PsxSoundLoadFighter2Babality(int a) { (void)a; }
void PsxSoundLoadFighter1Fatality(int a) { (void)a; }
void PsxSoundLoadFighter2Fatality(int a) { (void)a; }
void DoSoundBlockClear(int a) { (void)a; }
void wess_master_mus_vol_set(int a) { (void)a; }
void wess_master_sfx_vol_set(int a) { (void)a; }
void wess_pan_mode_set(int a) { (void)a; }
void wess_seq_stop(int a) { (void)a; }
void wess_seq_stopall(void) {}
void wess_seq_trigger(int a) { (void)a; }
void wess_seq_trigger_special(int a, void *b) { (void)a; (void)b; }
#endif
void psxcd_init(void) {}
void psxcd_loop_callback(void) {}
int  psxcd_async_on(void) { return 0; }
#ifndef RT167_SOUND /* v167: music streaming lives in rt_snd167.c */
int  psxcd_elapsed_sectors(void) { return 0; }
void psxcd_pause(void) {}
void psxcd_restart(int a) { (void)a; }
void psxcd_play_at(int t, int v, int s) { (void)t; (void)v; (void)s; }
void psxcd_play_at_andloop(int a,int b,int c,int d,int e,int f,int g,int h) { (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h; }
#endif
int  psxcd_seeking_for_play(void) { return 0; }
void psxcd_set_loop_volume(int a) { (void)a; }
void psxcd_set_stereo(int a) { (void)a; }
#ifndef RT167_SOUND
void psxcd_stop(void) {}
#endif
int  psxcd_waiting_for_pause(void) { return 0; }
int  psxspu_get_cd_fade_status(void) { return 0; }
#ifndef RT167_SOUND
void psxspu_set_cd_vol(int a) { (void)a; }
void psxspu_start_cd_fade(int a, int b) { (void)a; (void)b; }
#endif
void CdFlush(void) {}
void play_flic_and_sound(char *a, int b) { (void)a; (void)b; }
void close_kludgeflic(void) {}
int  Load8BitPicture(char *a, void *b) { (void)a; (void)b; return 0; }

/* ------------------------------------------------------------- PSX / Win95 */
typedef struct { int kludgeflags; void (*ConvertPalettePSX)(void*,void*,int); } EMU;
EMU Emu;
int iWinExit = 0;
int iWinActiveState = 1;
int f_block_flip = 0;

extern unsigned char *player_heap;     /* loadaddr.c */
extern char *pheap_loadaddr;
void ResetCallback(void)
{
  rt_platform_init();
  if(!rt_heaps[0])
    {
#if defined(RT61_CODED_METER) && defined(RT_FPS) && !defined(RT45_NO_METER)
      rt_heaps[0] = block[0] = boot_block = (unsigned char*)meter61_boot_heap;
      block[1]=boot_block2=boot_block+RT_HEAP_HALF;block_cap[1]=RT_HEAP_HALF;
#else
      rt_heaps[0] = block[0] = boot_block = rt_player_heap(RT_HEAP_HALF);
#endif
      block_cap[0] = RT_HEAP_HALF;
      rt_heaps[1] = rt_heaps[0] + RT_HEAP_HALF;     /* placeholder until p2 loads */
      player_heap = rt_heaps[0]; pheap_loadaddr = (char*)player_heap;
    }
}
void VSyncCallback(void (*f)(void)) { (void)f; }
void SetGraphDebug(int a) { (void)a; }
void EnterCriticalSection_PSX(void) {}
void ExitCriticalSection_PSX(void) {}
void FlushCache(void) {}
long SetRCnt(long a, unsigned short b, long c) { (void)a; (void)b; (void)c; return 1; }
long StartRCnt(long a) { (void)a; return 1; }
long GetRCnt(long a) { (void)a; return 0; }
int  Win95_Pump(void) { return 0; }
long Win95_timeGetTime() { return rt_msec(); }   /* real time, ms (3DO timer) */
void Win95_OUT(char *s) { rt_debug("%s", s); }
void Win95_Blast_Frame(void) { rt_present(); }
char *MapStartKeyToString(void) { return "START"; }
void opt_main(void) {}           /* options menu: not part of this port */
int abs(int x) { return x < 0 ? -x : x; }

/* the Win95 build ran a few calls on a larger stack; ours just calls through */
int CallOnBigStack(int (*f)(), int a, int b, int c, int d) { return f(a, b, c, d); }

/* a process function returned instead of calling process_suicide() */
extern void process_suicide(void);
void rt_process_returned(void) { process_suicide(); }
