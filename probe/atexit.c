/* atexit.c - how many __cxa_atexit registrations QNX 6.5 libc takes, and whether callee-saved registers survive */
#include <stdio.h>
int __cxa_atexit(void (*)(void *), void *, void *);
extern void *__dso_handle;
static void nop(void *p) { (void)p; }
static int run(void)
{
    for (int i = 0; i < 200; i++) {
        register int r4 __asm__("r4") = 0x1234 + i;
        __asm__ volatile("" : "+r"(r4));
        int rc = __cxa_atexit(nop, (void *)i, &__dso_handle);
        __asm__ volatile("" : "+r"(r4));
        if (rc != 0 || r4 != 0x1234 + i) { printf("i=%d rc=%d r4=%#x\n", i, rc, r4); return 1; }
    }
    printf("200 ok\n");
    return 0;
}
static int ctor_rc = -1;
__attribute__((constructor)) static void early(void) { ctor_rc = run(); }
int main(void) { printf("from ctor rc=%d\n", ctor_rc); return run(); }
