/* posix2.c - signal numbers (strsignal), utsname layout, statvfs, poll on a refused/closed socket, stat sizes. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
typedef unsigned u32;
char *strsignal(int); int uname(void *); int statvfs(const char *, void *); int poll(void *, unsigned, int);
int socket(int, int, int); int connect(int, const void *, unsigned); int ioctl(int, int, ...); int *__get_errno_ptr(void);
int socketpair(int, int, int, int *); int shutdown(int, int);
int main(void)
{
    setvbuf(stdout, 0, 2, 0);
    for (int i = 1; i < 65; i++) { const char *s = strsignal(i); if (s && strncmp(s, "Unknown", 7)) printf("sig %d %s\n", i, s); }
    static char u[4096]; memset(u, 0xee, sizeof u); printf("uname rc=%d\n", uname(u));
    for (int i = 0; i < 4096; i++) if (u[i] && u[i] != (char)0xee && (i == 0 || !u[i - 1] || u[i - 1] == (char)0xee)) printf("uname @%d %s\n", i, u + i);
    for (int i = 4095; i > 0; i--) if (u[i] != (char)0xee) { printf("uname last written byte %d\n", i); break; }
    u32 b[64]; memset(b, 0xee, sizeof b); int r = statvfs("/tmp", b); printf("statvfs(/tmp) rc=%d errno=%d\n", r, *__get_errno_ptr());
    for (int i = 0; i < 40; i++) printf("%08x%c", b[i], i % 8 == 7 ? '\n' : ' ');
    int sv[2]; printf("socketpair rc=%d\n", socketpair(1, 1, 0, sv));
    close(sv[1]); struct { int fd; short ev, rev; } p = { sv[0], 0x7fff, 0 }; poll(&p, 1, 0); printf("poll peer-closed=%04x\n", p.rev);
    int s = socket(2, 1, 0); int one = 1; ioctl(s, (int)0x8004667e, &one);
    unsigned char sa[16] = { 16, 2, 0, 1, 127, 0, 0, 1 };   /* 127.0.0.1:1, nothing listens */
    r = connect(s, sa, 16); printf("connect rc=%d errno=%d\n", r, *__get_errno_ptr());
    usleep(200000); struct { int fd; short ev, rev; } q = { s, 0x7fff, 0 }; poll(&q, 1, 100); printf("poll refused=%04x\n", q.rev);
    return 0;
}
