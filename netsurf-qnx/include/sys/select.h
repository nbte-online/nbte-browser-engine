#ifndef _QNX_SYS_SELECT_H
#define _QNX_SYS_SELECT_H
#include "../_qnx.h"
struct timeval;
#define FD_SETSIZE 256
typedef struct { unsigned int fds_bits[FD_SETSIZE / 32]; } fd_set;
#define FD_SET(n, p) ((p)->fds_bits[(n) / 32] |= (1u << ((n) % 32)))
#define FD_CLR(n, p) ((p)->fds_bits[(n) / 32] &= ~(1u << ((n) % 32)))
#define FD_ISSET(n, p) (((p)->fds_bits[(n) / 32] & (1u << ((n) % 32))) != 0)
#define FD_ZERO(p) __builtin_memset((p), 0, sizeof(*(p)))
int select(int, fd_set *, fd_set *, fd_set *, struct timeval *);
#endif
