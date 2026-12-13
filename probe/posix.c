/* posix.c - measure QNX 6.5 struct layouts and constants for the qnx-include headers (sockets, DNS, signals, poll,
 * ifaddrs, passwd, statvfs, rlimit, tms, utsname, ioctl numbers). Dumps raw words; read with probe/posix.txt. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
typedef unsigned u32;
static void dump(const char *what, const void *p, int n)
{
    const u32 *w = p; printf("%-10s", what);
    for (int i = 0; i < n; i++) printf(" %08x", w[i]);
    printf("\n");
}
int getaddrinfo(const char *, const char *, const void *, void **);
void freeaddrinfo(void *);
const char *gai_strerror(int);
int getnameinfo(const void *, unsigned, char *, unsigned, char *, unsigned, int);
int signal_(int); void (*signal(int, void (*)(int)))(int);
int sigaction(int, const void *, void *);
int sigemptyset(void *); int sigaddset(void *, int); int sigprocmask(int, const void *, void *);
int poll(void *, unsigned, int);
int socket(int, int, int); int getsockopt(int, int, int, void *, unsigned *); int setsockopt(int, int, int, const void *, unsigned);
int getifaddrs(void **); void *getpwuid(int); int statvfs(const char *, void *); int getrlimit(int, void *);
long times(void *); int uname(void *); int ioctl(int, int, ...);
static void h(int s) { (void)s; }
int main(void)
{
    u32 buf[64];
    setvbuf(stdout, 0, 2, 0);
    void *ai = 0;
    int r = getaddrinfo("127.0.0.1", 0, 0, &ai);
    printf("gai rc=%d\n", r);
    if (!r) { dump("addrinfo", ai, 8); printf("   +5=%s\n", ((u32 *)ai)[5] ? "ptr" : "null"); u32 *w = ai; for (int i = 4; i < 8; i++) if (w[i] > 0x1000) dump("  ptr", (void *)w[i], 8); }
    for (int e = 1; e <= 15; e++) printf("gai %d %s\n", e, gai_strerror(e));
    for (int f = 1; f <= 0x2000; f <<= 1) {   /* hints: flags first */
        memset(buf, 0, sizeof buf); buf[0] = f; void *x = 0;
        int rr = getaddrinfo("127.0.0.1", 0, buf, &x);
        printf("flag %04x rc=%d\n", f, rr);
        if (x) freeaddrinfo(x);
    }
    /* getnameinfo flags */
    if (ai) { u32 *w = ai; char host[64], serv[16];
        for (int f = 0; f <= 16; f = f ? f << 1 : 1) { int rr = getnameinfo((void *)w[6], w[4], host, 64, serv, 16, f);
            printf("ni %02x rc=%d %s %s\n", f, rr, rr ? "" : host, rr ? "" : serv); } }
    /* sigaction */
    signal(2, h); memset(buf, 0xee, sizeof buf); sigaction(2, 0, buf);
    printf("handler=%p\n", (void *)h); dump("sigaction", buf, 6);
    memset(buf, 0, sizeof buf); sigemptyset(buf); sigaddset(buf, 16); sigaddset(buf, 33); dump("sigset", buf, 3);
    memset(buf, 0, sizeof buf); sigprocmask(0, 0, buf); dump("procmask", buf, 3);
    /* poll */
    int p[2]; pipe(p); write(p[1], "abc", 3);
    struct { int fd; short ev, rev; } pf[2] = { { p[0], 0x7fff, 0 }, { p[1], 0x7fff, 0 } };
    printf("poll rc=%d rd.rev=%04x wr.rev=%04x\n", poll(pf, 2, 0), pf[0].rev, pf[1].rev);
    { int q[2]; pipe(q);
      for (int b = 1; b <= 0x4000; b <<= 1) { struct { int fd; short ev, rev; } x[2] = { { q[0], b, 0 }, { q[1], b, 0 } };
        poll(x, 2, 0); printf("pollbit %04x emptyrd=%04x wr=%04x\n", b, x[0].rev, x[1].rev); }
      close(q[1]); struct { int fd; short ev, rev; } y = { q[0], 0x7fff, 0 }; poll(&y, 1, 0); printf("poll closed-writer rd=%04x\n", y.rev);
      struct { int fd; short ev, rev; } z = { 999, 1, 0 }; poll(&z, 1, 0); printf("poll badfd=%04x\n", z.rev); }
    int n = -1; printf("FIONREAD rc=%d n=%d\n", ioctl(p[0], 0x4004667f, &n), n);
    /* sockets */
    int s = socket(2, 1, 0); unsigned l = 4; int v = -1;
    printf("socket=%d SO_TYPE rc=%d v=%d\n", s, getsockopt(s, 0xffff, 0x1008, &v, &l), v);
    v = -1; l = 4; printf("SO_ERROR rc=%d v=%d\n", getsockopt(s, 0xffff, 0x1007, &v, &l), v);
    v = -1; l = 4; printf("SO_RCVBUF rc=%d v=%d\n", getsockopt(s, 0xffff, 0x1002, &v, &l), v);
    v = 1; printf("TCP_NODELAY rc=%d\n", setsockopt(s, 6, 1, &v, 4));
    v = 1; printf("SO_REUSEADDR rc=%d SO_KEEPALIVE rc=%d\n", setsockopt(s, 0xffff, 4, &v, 4), setsockopt(s, 0xffff, 8, &v, 4));
    int s6 = socket(24, 2, 0); v = 1; printf("socket6=%d V6ONLY rc=%d\n", s6, setsockopt(s6, 41, 27, &v, 4));
    v = 1; printf("FIONBIO rc=%d\n", ioctl(s, (int)0x8004667e, &v));
    /* ifaddrs */
    void *ifa = 0; printf("getifaddrs rc=%d\n", getifaddrs(&ifa));
    for (u32 *w = ifa; w; w = (u32 *)w[0]) { dump("ifaddrs", w, 7); printf("   name=%s\n", (char *)w[1]); if (w[3]) dump("   addr", (void *)w[3], 4); if (!w[0]) break; }
    /* passwd */
    u32 *pw = getpwuid(0); if (pw) dump("passwd", pw, 12);
    memset(buf, 0xee, sizeof buf); printf("statvfs rc=%d\n", statvfs("/", buf)); dump("statvfs", buf, 32);
    for (int i = 0; i < 8; i++) { u32 rl[4] = { 0xeeeeeeee, 0xeeeeeeee, 0xeeeeeeee, 0xeeeeeeee }; int rr = getrlimit(i, rl); printf("rlimit %d rc=%d %08x %08x %08x %08x\n", i, rr, rl[0], rl[1], rl[2], rl[3]); }
    memset(buf, 0xee, sizeof buf); times(buf); dump("tms", buf, 6);
    { static char u[2048]; memset(u, 0xee, sizeof u); uname(u);
      for (int i = 0; i < 2048; i++) if (u[i] && u[i] != (char)0xee && (i == 0 || !u[i - 1])) printf("uname @%d %s\n", i, u + i); }
    return 0;
}
