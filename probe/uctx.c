/* uctx.c - QNX 6.5 ARM ucontext layout as a SA_SIGINFO handler sees it: find sp/pc of the interrupted thread */
#include <stdio.h>
#include <signal.h>
#include <pthread.h>
#include <string.h>
static volatile unsigned got[48];
static volatile int done;
static void h(int s, siginfo_t *i, void *u) { (void)s; (void)i; memcpy((void *)got, u, sizeof got); done = 1; }
static volatile unsigned tsp;
static void *th(void *a) {
    (void)a; int local; tsp = (unsigned)&local;
    for (;;) { __asm__ volatile("mov r8, #0x88\n mov r11, r11\n" ::: "r8"); if (done) break; }
    return 0;
}
int main(void) {
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = h; sa.sa_flags = SA_SIGINFO; sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR2, &sa, 0);
    pthread_t p; pthread_create(&p, 0, th, 0);
    while (!tsp) ;
    for (volatile int i = 0; i < 1000000; i++) ;
    pthread_kill(p, SIGUSR2);
    pthread_join(p, 0);
    printf("thread &local=%08x loop=%p\n", tsp, (void *)th);
    for (int i = 0; i < 48; i++) printf("[%3d]=%08x%s", i * 4, got[i], i % 4 == 3 ? "\n" : "  ");
    return 0;
}
