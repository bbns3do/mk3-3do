/* MK3 3DO port runtime: interface between the game-side glue (rt_sys.c, built
   with the MK3 headers) and the 3DO side (rt_gpu.c, built with 3DO headers).
   Only plain C types cross this boundary. */
#ifndef __rt_h__
#define __rt_h__

/* static "files" (overlays / texture binaries linked into the executable) */
typedef struct RtFile {
  const char *name;            /* DOS path as used by the game, e.g. "KANO\\KANO.BIN" */
  const unsigned char *start;
  const unsigned char *end;
} RtFile;

const RtFile *rt_find_file(const char *name);
const unsigned char *rt_load_disc_file(const char *dosname, long *size);  /* 3DO side */
long rt_read_disc_file(const char *dosname, void *dest, long max);         /* 3DO side */
long rt_disc_file_size(const char *dosname);                               /* 3DO side */
extern unsigned char *rt_player_heap(unsigned long size);              /* 3DO side */

/* provenance: heap copies made by LoadOverlay, so texture uploads made from
   the heap can be traced back to the linked data */
void rt_note_copy(void *dest, const unsigned char *src, long size);
const unsigned char *rt_origin(const void *p);

/* 3DO side */
void rt_platform_init(void);
void rt_present(void);
void rt_static_texture_range(const void *a, const void *b);  /* resident texture data */
long rt_msec(void);                          /* milliseconds since boot */                       /* show the frame, wait for vblank */
unsigned long rt_read_pad(void);             /* PSX-layout pad bits, P2:P1 */
void rt_debug(const char *fmt, ...);         /* on-screen / log debug text */
void rt_fatal(const char *msg);
const unsigned char *rt160_legacy_image(const void *image);

#endif
