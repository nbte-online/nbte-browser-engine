/* QNX 6.5 statvfs()/fstatvfs() write a 168-byte struct (measured in the guest: the f_basetype at byte 60 and data up
 * to byte 167), but Qt and its SQLite were built against a 108-byte struct statvfs. SQLite keeps one on the stack in
 * setDeviceCharacteristics(), so the extra 60 bytes overwrote the saved return address: the engine crashed with pc=0
 * when a page opened localStorage (weather.com, pravda.com.ua, facebook.com...). The link wraps both calls
 * (-Wl,--wrap=statvfs,--wrap=fstatvfs): the libc call fills a full-size buffer, the caller gets its 108 bytes. */
#include <string.h>

enum { kQnxStatvfsSize = 168, kBuiltStatvfsSize = 108 };

int __real_statvfs(const char *path, void *out);
int __real_fstatvfs(int fd, void *out);

int __wrap_statvfs(const char *path, void *out)
{
    unsigned char full[kQnxStatvfsSize + 64];
    int rc = __real_statvfs(path, full);
    memcpy(out, full, kBuiltStatvfsSize);
    return rc;
}

int __wrap_fstatvfs(int fd, void *out)
{
    unsigned char full[kQnxStatvfsSize + 64];
    int rc = __real_fstatvfs(fd, full);
    memcpy(out, full, kBuiltStatvfsSize);
    return rc;
}
