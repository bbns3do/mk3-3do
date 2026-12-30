#ifndef SAVE248_H
#define SAVE248_H
#include "io.h"
#include "string.h"
#include "filesystem.h"
#include "filefunctions.h"
#include "set248.h"
/* v248: the save file, in the console's own memory: 48 bytes. The title program reads it when the
   disc starts (launch/title247.c) and writes it when the options are left; the pause menu writes it when it closes (launch/pause248.c) */
#define L248_FILE "/NVRAM/MK3"
#define L270_FILE "/NVRAM/MK3WINS"        /* the winning streaks (launch/streak270.h), as many bytes; only the title program has them */
static s32 l248_io(Item f, u8 cmd, void *p, s32 n, s32 off)
{
  IOInfo io; Item rq = CreateIOReq(0, 0, f, 0); s32 e;
  if (rq < 0) return rq;
  memset(&io, 0, sizeof(io)); io.ioi_Command = cmd; io.ioi_Offset = off;
  if (cmd == CMD_WRITE) { io.ioi_Send.iob_Buffer = p; io.ioi_Send.iob_Len = n; } else if (p) { io.ioi_Recv.iob_Buffer = p; io.ioi_Recv.iob_Len = n; }
  e = DoIO(rq, &io); DeleteIOReq(rq); return e;
}
static u32 l248_buf[128];
static volatile s32 l248_info[4];         /* test runs: read, written, last error */
static s32 l248_blocks(Item f, s32 *size, s32 *have)
{
  FileStatus st; s32 e = l248_io(f, CMD_STATUS, &st, sizeof(st), 0); if (e < 0) return e;
  *size = st.fs.ds_DeviceBlockSize; *have = st.fs.ds_DeviceBlockCount; return *size < 1 || *size > sizeof(l248_buf) ? -1 : 0;
}
#define L248_ROUND(size) ((s32)((sizeof(Set248) + (size) - 1) / (size) * (size)))
static int l248_read(const char *name)        /* -> 1: it is in l248_buf */
{
  Item f = OpenDiskFile((char *)name); s32 bs, n, e = f; int ok = 0;
  if (f >= 0) {
    if ((e = l248_blocks(f, &bs, &n)) >= 0 && (e = l248_io(f, CMD_READ, l248_buf, L248_ROUND(bs), 0)) >= 0) ok = 1;
    CloseDiskFile(f);
  }
  l248_info[2] = e; return ok;
}
static int l248_load(Set248 *s)        /* -> 1 read; else the block is left as it is */
{
  if (!l248_read(L248_FILE) || !set248_ok((Set248 *)l248_buf)) return 0;
  *s = *(Set248 *)l248_buf; l248_info[0]++; return 1;
}
static int l248_write(const char *name, const void *s)
{
  Item f = OpenDiskFile((char *)name); s32 bs, n, e;
  if (f < 0) { if ((e = CreateFile((char *)name)) < 0 || (f = OpenDiskFile((char *)name)) < 0) { l248_info[2] = e < 0 ? e : f; return 0; } }
  if ((e = l248_blocks(f, &bs, &n)) >= 0) {
    s32 want = L248_ROUND(bs);
    if (n * bs < want) e = l248_io(f, FILECMD_ALLOCBLOCKS, 0, 0, want / bs - n);
    if (e >= 0) { memset(l248_buf, 0, sizeof(l248_buf)); memcpy(l248_buf, s, sizeof(Set248)); e = l248_io(f, CMD_WRITE, l248_buf, want, 0); }
    if (e >= 0) e = l248_io(f, FILECMD_SETEOF, 0, 0, sizeof(Set248));
    if (e >= 0) l248_info[1]++;
  }
  l248_info[2] = e; CloseDiskFile(f); return e >= 0;
}
static int l248_save(const Set248 *s) { return l248_write(L248_FILE, s); }
#endif
