#ifndef _QNX_LOCALE_H
#define _QNX_LOCALE_H
#include "_qnx.h"
/* Dinkumware numbering (QNX 6.5); only "C" is used on the head unit. */
#define LC_ALL 0
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 3
#define LC_NUMERIC 4
#define LC_TIME 5
#define LC_MESSAGES 6
struct lconv { char *decimal_point, *thousands_sep, *grouping; };   /* leading fields only */
char *setlocale(int, const char *);
struct lconv *localeconv(void);
#endif
