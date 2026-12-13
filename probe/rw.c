#include "qnxmini.h"
int pthread_rwlock_rdlock(void *); int pthread_rwlock_wrlock(void *); int pthread_rwlock_unlock(void *);
int pthread_rwlock_trywrlock(void *); int pthread_rwlock_tryrdlock(void *);
static unsigned int rw[12] = {0, 0, 0, 0, 0, 0x80000000u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xfffffffeu};
int main(void) {
    int a = pthread_rwlock_rdlock(rw), b = pthread_rwlock_tryrdlock(rw), c = pthread_rwlock_trywrlock(rw);
    int d = pthread_rwlock_unlock(rw), e = pthread_rwlock_unlock(rw), f = pthread_rwlock_wrlock(rw);
    int g = pthread_rwlock_tryrdlock(rw), h = pthread_rwlock_unlock(rw), i = pthread_rwlock_trywrlock(rw), j = pthread_rwlock_unlock(rw);
    printf("rd=%d tryrd=%d trywr=%d un=%d un=%d wr=%d tryrd=%d un=%d trywr=%d un=%d\n", a, b, c, d, e, f, g, h, i, j);
    for (int k = 0; k < 12; k++) printf("%08x ", rw[k]); printf("\n");
    return 0;
}
