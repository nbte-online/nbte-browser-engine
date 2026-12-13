#ifndef _QNX_SYS_STAT_H
#define _QNX_SYS_STAT_H
#include "../_qnx.h"
#include <time.h>
/* QNX 6.5, 32-bit offsets: 72 bytes, st_mode at 44 (checked in the emulator) */
struct stat {
    ino_t st_ino, st_ino_hi;
    off_t st_size, st_size_hi;
    dev_t st_dev, st_rdev;
    uid_t st_uid;
    gid_t st_gid;
    time_t st_mtime, st_atime, st_ctime;
    mode_t st_mode;
    nlink_t st_nlink;
    blksize_t st_blocksize;
    long st_nblocks;
    blksize_t st_blksize;
    blkcnt_t st_blocks, st_blocks_hi;
};
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_IFLNK 0120000
#define S_IFCHR 0020000
#define S_IFIFO 0010000
#define S_IFBLK 0060000
#define S_IFSOCK 0140000
#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
#define S_IXGRP 010
#define S_IXOTH 01
#define S_ISCHR(m) (((m) & S_IFMT) == S_IFCHR)
#define S_ISBLK(m) (((m) & S_IFMT) == S_IFBLK)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define S_ISLNK(m) (((m) & S_IFMT) == S_IFLNK)
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 070
#define S_IRGRP 040
#define S_IWGRP 020
#define S_IRWXO 07
#define S_IROTH 04
#define S_IWOTH 02
int stat(const char *, struct stat *);
int lstat(const char *, struct stat *);
int fstat(int, struct stat *);
int mkdir(const char *, mode_t);
int chmod(const char *, mode_t);
mode_t umask(mode_t);
int fchmod(int, mode_t);
int mkfifo(const char *, mode_t);
int mknod(const char *, mode_t, dev_t);
#endif
