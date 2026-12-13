#ifndef _QNX_UNISTD_X_H
#define _QNX_UNISTD_X_H
#include "_ns/unistd.h"
/* sysconf names measured in the emulator (probe/abi2.c): 11 = page size 4096, 90/91 = 2 (CPU count) */
#define _SC_ARG_MAX 1
#define _SC_CHILD_MAX 2
#define _SC_CLK_TCK 3
#define _SC_NGROUPS_MAX 4
#define _SC_OPEN_MAX 5
#define _SC_PAGESIZE 11
#define _SC_PAGE_SIZE _SC_PAGESIZE
#define _SC_NPROCESSORS_CONF 90
#define _SC_NPROCESSORS_ONLN 91
#define _POSIX_THREADS 200112L
#define _POSIX_TIMERS 200112L
#define _POSIX_MONOTONIC_CLOCK 200112L
int getpagesize(void);
pid_t getppid(void);
int execv(const char *, char *const[]);
int execvp(const char *, char *const[]);
pid_t fork(void);
gid_t getgid(void);
gid_t getegid(void);
int setsid(void);
int fsync(int);
int fdatasync(int);
int truncate(const char *, off_t);
int lockf(int, int, off_t);
int chown(const char *, uid_t, gid_t);
int fchmod(int, mode_t);
int fchown(int, uid_t, gid_t);
int nice(int);
int execve(const char *, char *const[], char *const[]);
char *ttyname(int);
int getgroups(int, gid_t[]);
#define F_ULOCK 0
#define F_LOCK 1
#define F_TLOCK 2
#define F_TEST 3
long pathconf(const char *, int);
long fpathconf(int, int);
#define _PC_LINK_MAX 1
#define _PC_MAX_CANON 2
#define _PC_MAX_INPUT 3
#define _PC_NAME_MAX 4
#define _PC_PATH_MAX 5
#define _PC_PIPE_BUF 6
#endif
