#ifndef _QNX_SETJMP_X_H
#define _QNX_SETJMP_X_H
/* QNX 6.5 libc exports _setjmp/_longjmp (no signal mask) and sigsetjmp/siglongjmp; plain setjmp is a macro there.
 * setjmp here = _setjmp, so it must pair with _longjmp (longjmp would read a mask flag _setjmp never wrote). */
typedef unsigned long long jmp_buf[32];    /* larger than QNX needs */
typedef unsigned long long sigjmp_buf[33];
int _setjmp(jmp_buf) __attribute__((returns_twice));
void _longjmp(jmp_buf, int) __attribute__((noreturn));
void __sigjmp_prolog(sigjmp_buf, int);
void siglongjmp(sigjmp_buf, int) __attribute__((noreturn));
#define setjmp _setjmp
#define longjmp _longjmp   /* object-like: libpng passes longjmp as a pointer */
#define sigsetjmp(env, save) (__sigjmp_prolog((env), (save)), _setjmp(env))
#endif
