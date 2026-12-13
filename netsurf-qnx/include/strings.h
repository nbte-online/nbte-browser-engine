#ifndef _QNX_STRINGS_H
#define _QNX_STRINGS_H
#include "_qnx.h"
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, size_t);
void bzero(void *, size_t);
int ffs(int);
#endif
