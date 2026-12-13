#ifndef _QNX_SYS_UTSNAME_H
#define _QNX_SYS_UTSNAME_H
#define _SYSNAME_SIZE 256
struct utsname { char sysname[_SYSNAME_SIZE], nodename[_SYSNAME_SIZE], release[_SYSNAME_SIZE],
                 version[_SYSNAME_SIZE], machine[_SYSNAME_SIZE]; };
int uname(struct utsname *);
#endif
