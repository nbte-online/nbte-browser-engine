#ifndef _QNX_SYS_STATVFS_H
#define _QNX_SYS_STATVFS_H
/* QNX 6.5 layout: 64-bit block counts, f_basetype at byte 60, 168 bytes in all (measured in the guest on qnx6). */
#include <sys/types.h>
struct statvfs { unsigned long f_bsize, f_frsize; fsblkcnt_t f_blocks, f_bfree, f_bavail; fsfilcnt_t f_files, f_ffree, f_favail;
                 unsigned long f_fsid; char f_basetype[16]; unsigned long f_flag, f_namemax; unsigned f_spare[21]; };  /* 168 bytes, measured in the guest */
#define statvfs64 statvfs
#define fstatvfs64 fstatvfs
#define ST_RDONLY 0x01
#define ST_NOSUID 0x04
int statvfs(const char *, struct statvfs *);
int fstatvfs(int, struct statvfs *);
#endif
