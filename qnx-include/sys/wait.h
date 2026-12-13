#ifndef _QNX_SYS_WAIT_H
#define _QNX_SYS_WAIT_H
#include "../_qnx.h"
#define WNOHANG 0x0040
#define WUNTRACED 0x0004
#define WEXITED 0x0001
#define WNOWAIT 0x0080
#define WIFEXITED(s) (((s) & 0xff) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WIFSIGNALED(s) (((s) & 0xff) != 0 && ((s) & 0xff00) == 0)
#define WTERMSIG(s) ((s) & 0x7f)
#define WIFSTOPPED(s) (((s) & 0xff) == 0x7f)
#define WSTOPSIG(s) (((s) >> 8) & 0xff)
pid_t wait(int *);
pid_t waitpid(pid_t, int *, int);
#endif
