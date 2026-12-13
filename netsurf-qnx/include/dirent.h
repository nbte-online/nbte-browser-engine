#ifndef _QNX_DIRENT_H
#define _QNX_DIRENT_H
#include "_qnx.h"
/* QNX 6.5: 64-bit ino/offset slots, name at byte 20 (see sdk qnxmini.h) */
struct dirent { ino_t d_ino, d_ino_hi; off_t d_offset, d_offset_hi; short d_reclen, d_namelen; char d_name[1]; };
typedef struct _dir DIR;
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int closedir(DIR *);
void rewinddir(DIR *);
int dirfd(DIR *);    /* nsq_compat.c */
int scandir(const char *, struct dirent ***, int (*)(const struct dirent *),
            int (*)(const struct dirent **, const struct dirent **));   /* nsq_compat.c */
int alphasort(const struct dirent **, const struct dirent **);
#endif
