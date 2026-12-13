#ifndef _QNX_REGEX_H
#define _QNX_REGEX_H
#include "_qnx.h"
/* QNX libc has no regex; nsq_compat.c gives a small subset (enough for NetSurf's internal uses) */
typedef long regoff_t;
typedef struct { size_t re_nsub; void *re_priv; } regex_t;
typedef struct { regoff_t rm_so, rm_eo; } regmatch_t;
#define REG_EXTENDED 1
#define REG_ICASE 2
#define REG_NOSUB 4
#define REG_NEWLINE 8
#define REG_NOMATCH 1
int regcomp(regex_t *, const char *, int);
int regexec(const regex_t *, const char *, size_t, regmatch_t[], int);
size_t regerror(int, const regex_t *, char *, size_t);
void regfree(regex_t *);
#endif
