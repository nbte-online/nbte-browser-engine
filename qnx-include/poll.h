#ifndef _QNX_POLL_H
#define _QNX_POLL_H
/* POLLIN 1 / POLLOUT 2 / POLLNVAL 0x1000 checked in the guest (probe/posix.txt); the others are the QNX values as
 * remembered, the guest never reported them (a closed peer reads as POLLIN|POLLOUT). */
#include <sys/types.h>
struct pollfd { int fd; short events; short revents; };
#define POLLRDNORM 0x0001
#define POLLWRNORM 0x0002
#define POLLRDBAND 0x0004
#define POLLWRBAND 0x0008
#define POLLPRI 0x0010
#define POLLERR 0x0020
#define POLLHUP 0x0040
#define POLLNVAL 0x1000
#define POLLIN POLLRDNORM
#define POLLOUT POLLWRNORM
int poll(struct pollfd *, nfds_t, int);
#endif
