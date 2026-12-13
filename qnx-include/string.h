#ifndef _QNX_STRING_X_H
#define _QNX_STRING_X_H
#include "_ns/string.h"
int strerror_r(int, char *, size_t);       /* POSIX (int) form */
size_t strxfrm(char *, const char *, size_t);
char *strsignal(int);
void *memrchr(const void *, int, size_t);
#endif
