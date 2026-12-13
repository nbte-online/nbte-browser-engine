#ifndef _QNX_SYS_STATVFS_H
#define _QNX_SYS_STATVFS_H
/* QNX 6.5 layout as remembered (64-bit block counts); not measured: statvfs() failed in the guest. Only QStorageInfo. */
#include <sys/types.h>
struct statvfs { unsigned long f_bsize, f_frsize; fsblkcnt_t f_blocks, f_bfree, f_bavail; fsfilcnt_t f_files, f_ffree, f_favail;
                 unsigned long f_fsid; char f_basetype[16]; unsigned long f_flag, f_namemax; unsigned f_spare[6]; };
#define statvfs64 statvfs
#define fstatvfs64 fstatvfs
#define ST_RDONLY 0x01
#define ST_NOSUID 0x04
int statvfs(const char *, struct statvfs *);
int fstatvfs(int, struct statvfs *);
#endif
