#ifndef _QNX_TIME_X_H
#define _QNX_TIME_X_H
#include "_ns/time.h"
#define CLOCK_SOFTTIME 1
#define CLOCK_PROCESS_CPUTIME_ID 3
#define CLOCK_THREAD_CPUTIME_ID 4
#define TIME_UTC 1
int clock_getres(clockid_t, struct timespec *);
int clock_settime(clockid_t, const struct timespec *);
extern long timezone;      /* exported by the firmware libc.so.3 (data) */
extern int daylight;
extern char *tzname[2];
int clock_nanosleep(clockid_t, int, const struct timespec *, struct timespec *);
time_t timegm(struct tm *);   /* not in libc.so.3: libqnxrt */
#endif
