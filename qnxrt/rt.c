/* rt.c - the bits of a C/C++ runtime that the QNX 6.5 libc does not give a clang-built program. */
#include <stddef.h>
#include <time.h>
typedef void (*qrt_fn)(void);
extern qrt_fn __init_array_start[] __attribute__((weak, visibility("hidden")));
extern qrt_fn __init_array_end[] __attribute__((weak, visibility("hidden")));
void qrt_run_constructors(void)
{
    for (qrt_fn *f = __init_array_start; f && f < __init_array_end; f++)
        (*f)();
}
void *__dso_handle __attribute__((visibility("hidden"))) = &__dso_handle;
/* Static destructors: our own list instead of the QNX libc __cxa_atexit (a Qt program crashed right after a libc
 * __cxa_atexit call in its static initializers). Grows by doubling; runs newest first from one atexit hook. */
#include <stdlib.h>
struct qrt_dtor { void (*fn)(void *); void *obj; };
static struct qrt_dtor *qrt_dtors;
static int qrt_ndtors, qrt_cap;
static void qrt_run_dtors(void)
{
    while (qrt_ndtors > 0) {
        struct qrt_dtor d = qrt_dtors[--qrt_ndtors];
        d.fn(d.obj);
    }
}
int __cxa_atexit(void (*fn)(void *), void *obj, void *dso)
{
    (void)dso;
    if (qrt_ndtors == qrt_cap) {
        int cap = qrt_cap ? qrt_cap * 2 : 256;
        struct qrt_dtor *n = realloc(qrt_dtors, cap * sizeof *n);
        if (!n)
            return -1;
        if (!qrt_dtors)
            atexit(qrt_run_dtors);
        qrt_dtors = n;
        qrt_cap = cap;
    }
    qrt_dtors[qrt_ndtors].fn = fn;
    qrt_dtors[qrt_ndtors].obj = obj;
    qrt_ndtors++;
    return 0;
}
int __aeabi_atexit(void *obj, void (*dtor)(void *), void *dso) { return __cxa_atexit(dtor, obj, dso); }

/* QNX 6.5 dl_iterate_phdr reports a wrong dlpi_addr for the executable itself (0xffffecc8 for a non-PIE program
 * loaded at its link address, probe/phdr.c). libunwind adds dlpi_addr to p_vaddr to find .ARM.exidx, so exceptions
 * could not be caught. libunwind is built with -Ddl_iterate_phdr=qrt_dl_iterate_phdr: the load bias is recomputed
 * from PT_PHDR (where the program headers are in memory minus where they were linked); objects without PT_PHDR
 * (ldqnx.so.2/libc) keep the reported value. */
#include <link.h>
#undef dl_iterate_phdr
int dl_iterate_phdr(int (*)(struct dl_phdr_info *, size_t, void *), void *);
struct qrt_cb { int (*fn)(struct dl_phdr_info *, size_t, void *); void *data; };
static int qrt_fix(struct dl_phdr_info *info, size_t size, void *data)
{
    struct qrt_cb *cb = data;
    struct dl_phdr_info fixed = *info;
    for (int i = 0; i < info->dlpi_phnum; i++)
        if (info->dlpi_phdr[i].p_type == 6 /* PT_PHDR */)
            fixed.dlpi_addr = (Elf32_Addr)(uintptr_t)info->dlpi_phdr - info->dlpi_phdr[i].p_vaddr;
    return cb->fn(&fixed, size < sizeof fixed ? size : sizeof fixed, cb->data);
}
int qrt_dl_iterate_phdr(int (*fn)(struct dl_phdr_info *, size_t, void *), void *data)
{
    struct qrt_cb cb = { fn, data };
    return dl_iterate_phdr(qrt_fix, &cb);
}

/* thread_local objects with destructors: libc++abi's __cxa_thread_atexit calls this (QNX 6.5 libc has no such hook).
 * Per thread a list in a pthread key; the key destructor runs it when the thread ends, newest first. The main
 * thread's list runs from atexit. */
#include <pthread.h>
#include <stdlib.h>
struct qrt_tdtor { void (*fn)(void *); void *obj; struct qrt_tdtor *next; };
static pthread_key_t qrt_tkey;
static pthread_once_t qrt_tonce = PTHREAD_ONCE_INIT;
static void qrt_trun(void *head)
{
    struct qrt_tdtor *d = head;
    while (d) {
        struct qrt_tdtor *n = d->next;
        d->fn(d->obj);
        free(d);
        d = n;
    }
}
static void qrt_tmain(void)
{
    void *h = pthread_getspecific(qrt_tkey);
    pthread_setspecific(qrt_tkey, 0);
    qrt_trun(h);
}
static void qrt_tinit(void) { pthread_key_create(&qrt_tkey, qrt_trun); }
int __cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso)
{
    (void)dso;
    static int main_hooked;
    pthread_once(&qrt_tonce, qrt_tinit);
    struct qrt_tdtor *d = malloc(sizeof *d);
    if (!d)
        return -1;
    d->fn = fn;
    d->obj = obj;
    d->next = pthread_getspecific(qrt_tkey);
    pthread_setspecific(qrt_tkey, d);
    if (!main_hooked && pthread_self() == 1) {   /* QNX: the main thread is tid 1 */
        main_hooked = 1;
        atexit(qrt_tmain);
    }
    return 0;
}

/* random/srandom are not in libc.so.3 (WTF seeds with them): xorshift32, 31-bit results like BSD random() */
static unsigned qrt_rnd = 2463534242u;
void srandom(unsigned seed) { qrt_rnd = seed ? seed : 2463534242u; }
long random(void)
{
    unsigned x = qrt_rnd;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    qrt_rnd = x;
    return (long)(x & 0x7fffffff);
}

/* timegm is not in libc.so.3: days from the civil date (proleptic Gregorian), no time zone involved */
time_t timegm(struct tm *tm)
{
    long long y = (long long)tm->tm_year + 1900, m = tm->tm_mon;
    y += m / 12; m %= 12; if (m < 0) { m += 12; y--; }
    long long yy = m < 2 ? y - 1 : y, era = (yy >= 0 ? yy : yy - 399) / 400, yoe = yy - era * 400;
    long long mp = (m + 9) % 12, doy = (153 * mp + 2) / 5 + tm->tm_mday - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy, days = era * 146097 + doe - 719468;
    long long t = days * 86400 + tm->tm_hour * 3600LL + tm->tm_min * 60LL + tm->tm_sec;
    struct tm out; time_t r = (time_t)t;
    if (gmtime_r(&r, &out)) *tm = out;   /* normalise the fields and fill wday/yday like timegm does */
    return r;
}
