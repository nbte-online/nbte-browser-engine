#ifndef _QNX_SEMAPHORE_H
#define _QNX_SEMAPHORE_H
#include "_qnx.h"
#include <time.h>
typedef struct { int __count; unsigned __owner; } sem_t;
#define SEM_FAILED ((sem_t *)-1)
int sem_init(sem_t *, int, unsigned);
int sem_destroy(sem_t *);
int sem_wait(sem_t *);
int sem_trywait(sem_t *);
int sem_timedwait(sem_t *, const struct timespec *);
int sem_post(sem_t *);
int sem_getvalue(sem_t *, int *);
sem_t *sem_open(const char *, int, ...);
int sem_close(sem_t *);
int sem_unlink(const char *);
#endif
