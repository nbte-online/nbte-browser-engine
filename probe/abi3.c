#include "qnxmini.h"
int pthread_mutex_init(void *, const void *); int pthread_mutexattr_init(void *); int pthread_mutexattr_settype(void *, int);
int pthread_mutex_lock(void *); int pthread_mutex_trylock(void *); int pthread_mutex_unlock(void *); int pthread_mutex_destroy(void *);
static void hex(const char *tag, const unsigned char *b, int n) {
    char line[200]; int o = snprintf(line, sizeof line, "%s:", tag);
    for (int i = 0; i < n; i++) o += snprintf(line + o, sizeof line - o, "%s%02x", (i % 4) ? "" : " ", b[i]);
    printf("%s\n", line);
}
int main(void) {
    unsigned int fills[] = {0xeeeeeeeeu, 0xffffffffu, 0};
    for (int f = 0; f < 3; f++) for (int t = 0; t < 4; t++) {
        unsigned int a[8] = {0}; pthread_mutexattr_init(a); pthread_mutexattr_settype(a, t);
        unsigned int m[2] = {fills[f], fills[f]}; int r = pthread_mutex_init(m, a);
        printf("fill%08x type%d init=%d", fills[f], t, r); hex("", (void *)m, 8);
        if (!r) { int l = pthread_mutex_lock(m), tl = pthread_mutex_trylock(m); printf("   lock=%d trylock=%d\n", l, tl);
                  if (!tl) pthread_mutex_unlock(m); pthread_mutex_unlock(m); printf("   destroy=%d\n", pthread_mutex_destroy(m)); }
    }
    unsigned int s[] = {0, 0xffffffffu}; printf("static {0,-1} trylock=%d\n", pthread_mutex_trylock(s));
    unsigned int s2[] = {0x80000000u, 0xffffffffu}; printf("static nonrec trylock=%d trylock=%d\n", pthread_mutex_trylock(s2), pthread_mutex_trylock(s2));
    unsigned int z[] = {0, 0}; printf("zero mutex trylock=%d\n", pthread_mutex_trylock(z)); hex("  z", (void *)z, 8);
    return 0;
}
