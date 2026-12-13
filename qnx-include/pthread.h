#ifndef _QNX_PTHREAD_H
#define _QNX_PTHREAD_H
/* QNX 6.5 pthreads (libc.so.3). Sizes and static initializers measured in the emulator (probe/abi*.c):
 * mutex/cond are an 8-byte sync_t {count, owner}; owner -1 = "initialize on first use". */
#include "_qnx.h"
#include <time.h>
#include <sched.h>
typedef int pthread_t;
typedef int pthread_key_t;
typedef struct { int __count; unsigned __owner; } pthread_mutex_t;
typedef struct { int __count; unsigned __owner; } pthread_cond_t;
typedef struct { int __once; pthread_mutex_t __mutex; } pthread_once_t;
typedef struct { int __w[12]; } pthread_rwlock_t;             /* 48 bytes */
typedef struct { int __w[20]; } pthread_attr_t;               /* init writes 76 bytes */
typedef struct { int __w[8]; } pthread_mutexattr_t;          /* libc writes 12 bytes; room to spare */
typedef struct { int __w[8]; } pthread_condattr_t;           /* setclock writes 16 bytes (probe/attrs.c) */
typedef struct { int __w[8]; } pthread_rwlockattr_t;
#define PTHREAD_MUTEX_INITIALIZER { (int)0x80000000, 0xffffffffu }
#define PTHREAD_RECURSIVE_MUTEX_INITIALIZER { 0, 0xffffffffu }
#define PTHREAD_COND_INITIALIZER { -1, 0xffffffffu }
#define PTHREAD_ONCE_INIT { 0, PTHREAD_MUTEX_INITIALIZER }
/* 5 ints, mutex, cond, cond, owner -2; checked with probe/rw.c (rd, tryrd, trywr EBUSY, wr, unlock) */
#define PTHREAD_RWLOCK_INITIALIZER { { 0, 0, 0, 0, 0, (int)0x80000000, -1, -1, -1, -1, -1, -2 } }
#define PTHREAD_MUTEX_NORMAL 0
#define PTHREAD_MUTEX_DEFAULT 0
#define PTHREAD_MUTEX_RECURSIVE 2
#define PTHREAD_MUTEX_ERRORCHECK 3
#define PTHREAD_CREATE_JOINABLE 0x00
#define PTHREAD_CREATE_DETACHED 0x01
#define PTHREAD_CANCEL_ENABLE 0
#define PTHREAD_CANCEL_DISABLE 1
int pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
int pthread_join(pthread_t, void **);
int pthread_detach(pthread_t);
void pthread_exit(void *) __attribute__((noreturn));
pthread_t pthread_self(void);
int pthread_equal(pthread_t, pthread_t);
int pthread_cancel(pthread_t);
int pthread_kill(pthread_t, int);
int pthread_setcancelstate(int, int *);
int pthread_once(pthread_once_t *, void (*)(void));
int pthread_atfork(void (*)(void), void (*)(void), void (*)(void));
int pthread_key_create(pthread_key_t *, void (*)(void *));
int pthread_key_delete(pthread_key_t);
void *pthread_getspecific(pthread_key_t);
int pthread_setspecific(pthread_key_t, const void *);
int pthread_attr_init(pthread_attr_t *);
int pthread_attr_destroy(pthread_attr_t *);
int pthread_attr_setdetachstate(pthread_attr_t *, int);
int pthread_attr_getdetachstate(const pthread_attr_t *, int *);
int pthread_attr_setstacksize(pthread_attr_t *, size_t);
int pthread_attr_getstacksize(const pthread_attr_t *, size_t *);
int pthread_attr_getstackaddr(const pthread_attr_t *, void **);
int pthread_attr_setschedparam(pthread_attr_t *, const struct sched_param *);
int pthread_attr_getschedparam(const pthread_attr_t *, struct sched_param *);
int pthread_attr_setschedpolicy(pthread_attr_t *, int);
int pthread_attr_setinheritsched(pthread_attr_t *, int);
int pthread_getschedparam(pthread_t, int *, struct sched_param *);
int pthread_setschedparam(pthread_t, int, const struct sched_param *);
int pthread_mutexattr_init(pthread_mutexattr_t *);
int pthread_mutexattr_destroy(pthread_mutexattr_t *);
int pthread_mutexattr_settype(pthread_mutexattr_t *, int);
int pthread_mutexattr_gettype(const pthread_mutexattr_t *, int *);
int pthread_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *);
int pthread_mutex_destroy(pthread_mutex_t *);
int pthread_mutex_lock(pthread_mutex_t *);
int pthread_mutex_trylock(pthread_mutex_t *);
int pthread_mutex_unlock(pthread_mutex_t *);
int pthread_mutex_timedlock(pthread_mutex_t *, const struct timespec *);
int pthread_condattr_init(pthread_condattr_t *);
int pthread_condattr_destroy(pthread_condattr_t *);
int pthread_condattr_setclock(pthread_condattr_t *, clockid_t);
int pthread_cond_init(pthread_cond_t *, const pthread_condattr_t *);
int pthread_cond_destroy(pthread_cond_t *);
int pthread_cond_signal(pthread_cond_t *);
int pthread_cond_broadcast(pthread_cond_t *);
int pthread_cond_wait(pthread_cond_t *, pthread_mutex_t *);
int pthread_cond_timedwait(pthread_cond_t *, pthread_mutex_t *, const struct timespec *);
int pthread_rwlock_init(pthread_rwlock_t *, const pthread_rwlockattr_t *);
int pthread_rwlock_destroy(pthread_rwlock_t *);
int pthread_rwlock_rdlock(pthread_rwlock_t *);
int pthread_rwlock_wrlock(pthread_rwlock_t *);
int pthread_rwlock_tryrdlock(pthread_rwlock_t *);
int pthread_rwlock_trywrlock(pthread_rwlock_t *);
int pthread_rwlock_unlock(pthread_rwlock_t *);
int pthread_setname_np(pthread_t, const char *);
int pthread_getname_np(pthread_t, char *, int);
void pthread_testcancel(void);
/* nothing here cancels threads: push/pop only run the handler when pop is asked to */
#define pthread_cleanup_push(f, a) { void (*__qrt_cf)(void *) = (f); void *__qrt_ca = (a);
#define pthread_cleanup_pop(ex) if (ex) __qrt_cf(__qrt_ca); }
#endif
