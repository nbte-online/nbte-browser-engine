/* attrs2.c - cond/sem init each on its own fresh memory (QNX tracks sync objects by address) */
#include <stdio.h>
#include <string.h>
#include <errno.h>
int pthread_condattr_init(void *); int pthread_condattr_setclock(void *, int);
int pthread_cond_init(void *, void *); int sem_init(void *, int, unsigned);
static unsigned char c1[64], c2[64], s1[64], a[64];
int main(void)
{
    memset(c1, 0xA5, sizeof c1);
    printf("cond garbage rc=%d\n", pthread_cond_init(c1, 0));
    pthread_condattr_init(a); pthread_condattr_setclock(a, 2);
    printf("cond monotonic rc=%d\n", pthread_cond_init(c2, a));
    int used = 0; for (int i = 0; i < 64; i++) if (c2[i]) used = i + 1;
    printf("cond bytes=%d\n", used);
    int rc = sem_init(s1, 0, 1);
    used = 0; for (int i = 0; i < 64; i++) if (s1[i]) used = i + 1;
    printf("sem rc=%d errno=%d bytes=%d\n", rc, errno, used);
    return 0;
}
