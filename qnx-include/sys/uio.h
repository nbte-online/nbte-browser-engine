#ifndef _QNX_SYS_UIO_H
#define _QNX_SYS_UIO_H
#include "../_qnx.h"
struct iovec { void *iov_base; size_t iov_len; };
ssize_t readv(int, const struct iovec *, int);
ssize_t writev(int, const struct iovec *, int);
#define IOV_MAX 1024
#endif
