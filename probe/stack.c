/* stack.c - where QNX 6.5 keeps a thread's stack bounds: __tls() fields, F_GETLK numbering */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
void *__tls(void);
static void dump(const char *who) {
    int local = 0;
    unsigned *t = __tls();
    printf("%s: &local=%p tls=%p errno@%p self=%d\n", who, (void *)&local, (void *)t, (void *)&errno, (int)pthread_self());
    for (int i = 0; i < 16; i++) printf("  [%2d]=%08x\n", i * 4, t[i]);
}
static void *th(void *a) { (void)a; dump("thread"); return 0; }
int main(void) {
    dump("main");
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 * 1024);
    pthread_t p; pthread_create(&p, &at, th, 0); pthread_join(p, 0);
    int fd = open("/var/opt/qtwk/lk", O_RDWR | O_CREAT, 0644);
    unsigned char b[64]; memset(b, 0xAA, sizeof b);
    short ty = 2, wh = 0; memcpy(b, &ty, 2); memcpy(b + 2, &wh, 2); memset(b + 4, 0, 28);
    int r = fcntl(fd, 14, b);
    printf("F_GETLK r=%d errno=%d:", r, r ? errno : 0);
    for (int i = 0; i < 40; i++) printf(" %02x", b[i]);
    printf("\n");
    return 0;
}
