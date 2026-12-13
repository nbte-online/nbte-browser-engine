#ifndef _QNX_FCNTL_X_H
#define _QNX_FCNTL_X_H
#include "_ns/fcntl.h"
#define F_DUPFD 0
#define O_LARGEFILE 0        /* off_t is 32-bit here; nothing to ask for */
#define O_NOCTTY 0x0800
#define O_DSYNC 0x0010
#define O_SYNC 0x0020
/* record locks: numbering and the 32-byte struct measured in the guest (probe/stack.c: F_GETLK fills 32 bytes) */
#define F_SETLK 6
#define F_SETLKW 7
#define F_GETLK 14
#define F_RDLCK 1
#define F_WRLCK 2
#define F_UNLCK 3
struct flock {
    short l_type;
    short l_whence;
    int l_zero1;
    off_t l_start;
    long l_start_hi;
    off_t l_len;
    long l_len_hi;
    pid_t l_pid;
    long l_sysid;
};
#endif
