/* _qnx.h - shared base of the QNX 6.5 ARM (NBT Evo) libc headers used to build NetSurf without the QNX SDP.
 * Values were checked against the firmware libc.so.3 (symbols) and in the emulator (struct stat, mmap). */
#ifndef _QNX_BASE_H
#define _QNX_BASE_H
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
typedef int ssize_t;
typedef long off_t;
typedef long long off64_t;
typedef unsigned int mode_t;
typedef int pid_t;
typedef long time_t;
typedef long clock_t;
typedef int uid_t;
typedef int gid_t;
typedef unsigned int ino_t;
typedef unsigned int dev_t;
typedef unsigned int nlink_t;
typedef long suseconds_t;
typedef unsigned int useconds_t;
typedef long blksize_t;
typedef long blkcnt_t;
typedef int clockid_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
#endif
