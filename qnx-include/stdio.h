#ifndef _QNX_STDIO_X_H
#define _QNX_STDIO_X_H
#include "_ns/stdio.h"
int fseeko(FILE *, off_t, int);
off_t ftello(FILE *);
FILE *fmemopen(void *, size_t, const char *);
int getc_unlocked(FILE *);
int putc_unlocked(int, FILE *);
void flockfile(FILE *);
void funlockfile(FILE *);
ssize_t getline(char **, size_t *, FILE *);
int dprintf(int, const char *, ...);
#define P_tmpdir "/tmp"
#endif
