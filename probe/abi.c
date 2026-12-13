/* abi.c - dump the QNX 6.5 libc ABI facts the libc++/WebKit headers need (run in the emulator guest). */
#include "qnxmini.h"
int pthread_mutex_init(void *, const void *); int pthread_cond_init(void *, const void *);
int pthread_attr_init(void *); int pthread_mutexattr_init(void *); int pthread_mutexattr_settype(void *, int);
int pthread_condattr_init(void *); int pthread_rwlock_init(void *, const void *); int pthread_rwlockattr_init(void *);
int pthread_self(void); int pthread_key_create(void *, void *); int clock_gettime(int, void *);
int pthread_mutex_lock(void *); int pthread_mutex_unlock(void *); int pthread_once(void *, void (*)(void));
int sysconf(int); int sched_yield(void); void *dlopen(const char *, int); void *dlsym(void *, const char *);
int pthread_mutex_destroy(void *); int pthread_cond_signal(void *); int pthread_cond_destroy(void *);
static void hex(const char *tag, const unsigned char *b, int n) {
    char line[600]; int o = snprintf(line, sizeof line, "%s:", tag);
    for (int i = 0; i < n; i++) o += snprintf(line + o, sizeof line - o, "%s%02x", (i % 4) ? "" : " ", b[i]);
    printf("%s\n", line);
}
static int used(const unsigned char *b, int n) { int u = 0; for (int i = 0; i < n; i++) if (b[i] != 0xee) u = i + 1; return u; }
static int hits;
static void once_fn(void) { hits++; }
int main(void) {
    unsigned char b[256];
#define DUMP(tag, call) memset(b, 0xee, sizeof b); { int r = call; printf("%s r=%d used=%d\n", tag, r, used(b, sizeof b)); hex(tag, b, used(b, sizeof b)); }
    DUMP("mutex", pthread_mutex_init(b, 0));
    DUMP("cond", pthread_cond_init(b, 0));
    DUMP("attr", pthread_attr_init(b));
    DUMP("mutexattr", pthread_mutexattr_init(b));
    DUMP("condattr", pthread_condattr_init(b));
    DUMP("rwlock", pthread_rwlock_init(b, 0));
    DUMP("rwlockattr", pthread_rwlockattr_init(b));
    DUMP("key", pthread_key_create(b, 0));
    DUMP("clock0", clock_gettime(0, b));
    DUMP("clock2", clock_gettime(2, b));
    { unsigned char a[64]; memset(a, 0xee, sizeof a); pthread_mutexattr_init(a);
      for (int t = 0; t < 4; t++) { int r = pthread_mutexattr_settype(a, t); memset(b, 0xee, sizeof b);
        pthread_mutex_init(b, a); printf("mtype%d r=%d\n", t, r); hex("mtyped", b, used(b, sizeof b)); } }
    /* static initializers: QNX {0x80000000, 0xffffffff} mutex, {0xfffffffd?, 0xffffffff} cond - test the mutex one */
    { unsigned int m[2] = {0x80000000u, 0xffffffffu};
      int r1 = pthread_mutex_lock(m), r2 = pthread_mutex_unlock(m); printf("static mutex lock=%d unlock=%d\n", r1, r2);
      hex("static-after", (unsigned char *)m, 8); }
    { unsigned int c[2] = {0xfffffffdu, 0xffffffffu}; int r = pthread_cond_signal(c);
      printf("static cond(-3) signal=%d\n", r); hex("cond-after", (unsigned char *)c, 8); }
    { unsigned int o[3] = {0, 0x80000000u, 0xffffffffu}; int r1 = pthread_once(o, once_fn), r2 = pthread_once(o, once_fn);
      printf("once r=%d,%d hits=%d\n", r1, r2, hits); hex("once-after", (unsigned char *)o, 12); }
    printf("self=%d\n", pthread_self());
    for (int n = 0; n < 16; n++) printf("sysconf(%d)=%d\n", n, sysconf(n));
    printf("dlopen(0)=%p\n", dlopen(0, 2));
    printf("errno-at-start ok\n");
    return 0;
}
