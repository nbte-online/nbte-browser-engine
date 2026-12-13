/* attrs.c - how many bytes QNX 6.5 libc writes into each pthread object / attr (buffer pre-filled with 0xA5) */
#include <stdio.h>
#include <string.h>
#include <errno.h>
int pthread_condattr_init(void *); int pthread_condattr_setclock(void *, int); int pthread_condattr_setpshared(void *, int);
int pthread_mutexattr_init(void *); int pthread_mutexattr_settype(void *, int); int pthread_mutexattr_setpshared(void *, int);
int pthread_mutexattr_setprotocol(void *, int);
int pthread_rwlockattr_init(void *); int pthread_attr_init(void *);
int pthread_mutex_init(void *, void *); int pthread_cond_init(void *, void *); int pthread_rwlock_init(void *, void *);
int sem_init(void *, int, unsigned);
static unsigned char b[512];
static int used(void) { int n = 0; for (int i = 0; i < (int)sizeof b; i++) if (b[i] != 0xA5) n = i + 1; return n; }
#define T(name, call) do { memset(b, 0xA5, sizeof b); int rc = call; printf("%-28s rc=%d bytes=%d\n", name, rc, used()); } while (0)
int main(void)
{
    static unsigned char a[512];
    T("condattr_init", pthread_condattr_init(b));
    T("condattr_init+setclock(2)", (pthread_condattr_init(b), pthread_condattr_setclock(b, 2)));
    T("condattr_init+setpshared", (pthread_condattr_init(b), pthread_condattr_setpshared(b, 1)));
    T("mutexattr_init", pthread_mutexattr_init(b));
    T("mutexattr_init+settype(2)", (pthread_mutexattr_init(b), pthread_mutexattr_settype(b, 2)));
    T("mutexattr_init+protocol", (pthread_mutexattr_init(b), pthread_mutexattr_setprotocol(b, 1)));
    T("rwlockattr_init", pthread_rwlockattr_init(b));
    T("attr_init", pthread_attr_init(b));
    T("mutex_init", pthread_mutex_init(b, 0));
    T("cond_init", pthread_cond_init(b, 0));
    memset(a, 0, sizeof a); pthread_condattr_init(a); pthread_condattr_setclock(a, 2);
    T("cond_init(attr monotonic)", pthread_cond_init(b, a));
    T("rwlock_init", pthread_rwlock_init(b, 0));
    T("sem_init", sem_init(b, 0, 1));
    memset(b, 0, sizeof b); int rc = pthread_cond_init(b, a); printf("cond_init zeroed rc=%d\n", rc);
    memset(b, 0, sizeof b); rc = sem_init(b, 0, 1); printf("sem_init zeroed rc=%d\n", rc);
    memset(b, 0xA5, sizeof b); rc = sem_init(b, 0, 1); printf("sem_init garbage rc=%d errno=%d\n", rc, errno);
    return 0;
}
