@ crt0.S - process entry for C++ programs on QNX 6.5 ARM (from netsurf-qnx/crt0.S): SDK crt0 + constructors
@ (C++ static initializers live in .init_array; the QNX 6.5 ldqnx does not run them for the executable).
    .syntax unified
    .arm
    .text
    .globl  _start
    .type   _start, %function
_start:
    mov     r4, r0              @ exit hook from the dynamic linker
    ldr     r0, [sp]            @ argc
    add     r1, sp, #4          @ argv
    add     r2, r1, r0, lsl #2
    add     r2, r2, #4          @ envp = argv + argc + 1
    mov     r3, r2
1:  ldr     ip, [r3], #4
    teq     ip, #0
    bne     1b
    str     r4, [sp, #-4]!      @ 5th argument
    mov     r4, r0
    mov     r5, r1
    mov     r6, r2
    bl      _init_libc
    add     sp, sp, #4
    bl      qrt_run_constructors
    mov     r0, r4
    mov     r1, r5
    mov     r2, r6
    bl      main
    bl      exit
2:  b       2b
    .size   _start, . - _start

@ ARM EABI memory helpers clang emits and the QNX 6.5 libc does not export (in assembly: in C the compiler would
@ turn the memcpy call inside __aeabi_memcpy back into a call to itself).
    .macro  tail name, target
    .globl  \name
    .type   \name, %function
\name:
    b       \target
    .endm
    tail __aeabi_memcpy, memcpy
    tail __aeabi_memcpy4, memcpy
    tail __aeabi_memcpy8, memcpy
    tail __aeabi_memmove, memmove
    tail __aeabi_memmove4, memmove
    tail __aeabi_memmove8, memmove
    .macro  setter name
    .globl  \name
    .type   \name, %function
\name:                          @ (dest, n, c) -> memset(dest, c, n)
    mov     r3, r1
    mov     r1, r2
    mov     r2, r3
    b       memset
    .endm
    setter __aeabi_memset
    setter __aeabi_memset4
    setter __aeabi_memset8
    .macro  clearer name
    .globl  \name
    .type   \name, %function
\name:                          @ (dest, n) -> memset(dest, 0, n)
    mov     r2, r1
    mov     r1, #0
    b       memset
    .endm
    clearer __aeabi_memclr
    clearer __aeabi_memclr4
    clearer __aeabi_memclr8
    .section .note.GNU-stack,"",%progbits
