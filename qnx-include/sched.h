#ifndef _QNX_SCHED_H
#define _QNX_SCHED_H
#include "_qnx.h"
struct sched_param { int sched_priority; int sched_curpriority; int __spare[8]; };
#define SCHED_FIFO 1
#define SCHED_RR 2
#define SCHED_OTHER 3
int sched_yield(void);
int sched_get_priority_min(int);
int sched_get_priority_max(int);
#endif
