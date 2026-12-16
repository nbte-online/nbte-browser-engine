/* How many bytes QNX fstatvfs/statvfs write: a 0xAA-filled buffer, the last changed byte. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
int fstatvfs(int, void *);
int statvfs(const char *, void *);
static void show(const char *what, unsigned char *b, int rc)
{
    int last = -1;
    for (int i = 0; i < 512; i++) if (b[i] != 0xAA) last = i;
    printf("%s rc=%d last=%d basetype@?", what, rc, last);
    for (int i = 0; i + 4 <= 512; i += 4) if (!memcmp(b + i, "qnx", 3) || !memcmp(b + i, "shm", 3)) printf(" %d:%.8s", i, b + i);
    printf("\n");
}
int main(int argc, char **argv)
{
    static unsigned char b[512];
    const char *p = argc > 1 ? argv[1] : "/dev/shmem";
    memset(b, 0xAA, sizeof b); show("statvfs", b, statvfs(p, b));
    int fd = open(argc > 2 ? argv[2] : "/var/opt/browser-wk/cacert.pem", O_RDONLY);
    memset(b, 0xAA, sizeof b); show("fstatvfs", b, fstatvfs(fd, b));
    return 0;
}
