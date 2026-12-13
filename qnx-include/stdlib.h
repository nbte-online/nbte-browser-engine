#ifndef _QNX_STDLIB_X_H
#define _QNX_STDLIB_X_H
#include "_ns/stdlib.h"
typedef struct { long long quot, rem; } lldiv_t;
ldiv_t ldiv(long, long);
lldiv_t lldiv(long long, long long);
long double strtold(const char *, char **);
int mblen(const char *, size_t);
int mbtowc(wchar_t *, const char *, size_t);
int wctomb(char *, wchar_t);
size_t mbstowcs(wchar_t *, const char *, size_t);
size_t wcstombs(char *, const wchar_t *, size_t);
int posix_memalign(void **, size_t, size_t);
void *memalign(size_t, size_t);
void *alloca(size_t);
#define alloca(n) __builtin_alloca(n)
/* C11 aligned_alloc is not in libc.so.3: memalign is */
static __inline__ void *aligned_alloc(size_t __a, size_t __n) { return memalign(__a, __n); }
int rand_r(unsigned *);
double drand48(void);
int mkstemp(char *);
char *realpath(const char *, char *);
long random(void);   /* not in libc.so.3: libqnxrt */
void srandom(unsigned);
#endif
