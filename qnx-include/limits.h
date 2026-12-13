#ifndef _QNX_LIMITS_H
#define _QNX_LIMITS_H
#define CHAR_BIT 8
#define SCHAR_MIN (-128)
#define SCHAR_MAX 127
#define UCHAR_MAX 255
#ifdef __CHAR_UNSIGNED__
#define CHAR_MIN 0
#define CHAR_MAX 255
#else
#define CHAR_MIN (-128)
#define CHAR_MAX 127
#endif
#define MB_LEN_MAX 6
#define SHRT_MIN (-32768)
#define SHRT_MAX 32767
#define USHRT_MAX 65535
#define INT_MIN (-INT_MAX - 1)
#define INT_MAX __INT_MAX__
#define UINT_MAX (INT_MAX * 2U + 1U)
#define LONG_MIN (-LONG_MAX - 1L)
#define LONG_MAX __LONG_MAX__
#define ULONG_MAX (LONG_MAX * 2UL + 1UL)
#define LLONG_MIN (-LLONG_MAX - 1LL)
#define LLONG_MAX __LONG_LONG_MAX__
#define ULLONG_MAX (LLONG_MAX * 2ULL + 1ULL)
#define LONG_BIT 32
#define WORD_BIT 32
#define PATH_MAX 1024
#define NAME_MAX 255
#define SSIZE_MAX INT_MAX
#define IOV_MAX 1024
#define PIPE_BUF 5120
#define PTHREAD_KEYS_MAX 128
#define PTHREAD_STACK_MIN 256
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#define NL_ARGMAX 9
#define _POSIX_PATH_MAX 256
#define PAGESIZE 4096
#define PAGE_SIZE 4096
#define SYMLOOP_MAX 8
#endif
