#ifndef _QNX_SETJMP_H
#define _QNX_SETJMP_H
typedef unsigned long long jmp_buf[32];    /* larger than QNX needs */
int setjmp(jmp_buf) __attribute__((returns_twice));
void longjmp(jmp_buf, int) __attribute__((noreturn));
#endif
