#include "qnxmini.h"
int pthread_cond_init(void *, const void *); int pthread_cond_signal(void *); int pthread_cond_broadcast(void *);
int pthread_cond_timedwait(void *, void *, const void *); int pthread_mutex_lock(void *); int pthread_mutex_unlock(void *);
int pthread_mutex_init(void *, const void *); int pthread_mutexattr_init(void *); int pthread_mutexattr_settype(void *, int);
int pthread_mutexattr_gettype(void *, int *); int pthread_mutex_trylock(void *);
int sysconf(int); int clock_gettime(int, void *);
static void hex(const char *tag, const unsigned char *b, int n) {
    char line[600]; int o = snprintf(line, sizeof line, "%s:", tag);
    for (int i = 0; i < n; i++) o += snprintf(line + o, sizeof line - o, "%s%02x", (i % 4) ? "" : " ", b[i]);
    printf("%s\n", line);
}
int main(void) {
    unsigned int c[4] = {0}; int r = pthread_cond_init(c, 0); printf("cond0 r=%d\n", r); hex("cond0", (void *)c, 16);
    int vals[] = {-1, -2, -3, -4, 0};
    for (int i = 0; i < 5; i++) { unsigned int s[2] = {(unsigned)vals[i], 0xffffffffu};
        int a = pthread_cond_signal(s), b2 = pthread_cond_broadcast(s); printf("cond static %d: signal=%d bcast=%d\n", vals[i], a, b2); hex("  after", (void *)s, 8); }
    { unsigned int m[2] = {0x80000000u, 0xffffffffu}; unsigned int s[2] = {0xfffffffeu, 0xffffffffu};
      struct { long s, n; } ts; clock_gettime(0, &ts); ts.n += 20000000; if (ts.n >= 1000000000) { ts.n -= 1000000000; ts.s++; }
      pthread_mutex_lock(m); int w = pthread_cond_timedwait(s, m, &ts); pthread_mutex_unlock(m); printf("timedwait(-2)=%d\n", w); hex("  cond", (void *)s, 8); }
    { unsigned int a[8] = {0}; pthread_mutexattr_init(a); hex("mattr", (void *)a, 12);
      for (int t = 0; t < 4; t++) { int r1 = pthread_mutexattr_settype(a, t); int g = -1; pthread_mutexattr_gettype(a, &g);
        unsigned int m[2] = {0}; int r2 = pthread_mutex_init(m, a); printf("type%d set=%d get=%d init=%d\n", t, r1, g, r2); hex("  m", (void *)m, 8);
        if (!r2) { pthread_mutex_lock(m); printf("  relock trylock=%d\n", pthread_mutex_trylock(m)); } } }
    { unsigned int m[2] = {0x80000000u - 0x80000000u, 0xffffffffu}; int a = pthread_mutex_lock(m); int b = pthread_mutex_trylock(m);
      printf("static {0,-1} lock=%d trylock=%d\n", a, b); hex("  m", (void *)m, 8); }
    for (int n = 0; n < 1200; n++) { int v = sysconf(n); if (v != -1) printf("sc%d=%d ", n, v); } printf("\n");
    return 0;
}
