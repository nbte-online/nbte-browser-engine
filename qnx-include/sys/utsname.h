#ifndef _QNX_SYS_UTSNAME_H
#define _QNX_SYS_UTSNAME_H
/* 5 x 257 bytes: measured (probe/posix2.txt, fields at 0/257/514/771/1028) */
#define _SYSNAME_SIZE 257
struct utsname { char sysname[_SYSNAME_SIZE], nodename[_SYSNAME_SIZE], release[_SYSNAME_SIZE],
                 version[_SYSNAME_SIZE], machine[_SYSNAME_SIZE]; };
int uname(struct utsname *);
#endif
