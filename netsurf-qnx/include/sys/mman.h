#ifndef _QNX_SYS_MMAN_H
#define _QNX_SYS_MMAN_H
#include "../_qnx.h"
#define PROT_NONE 0
#define PROT_READ 0x100      /* checked in the emulator */
#define PROT_WRITE 0x200
#define PROT_EXEC 0x400
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#define MAP_ANON 0x80000
#define MAP_ANONYMOUS MAP_ANON
#define MAP_FAILED ((void *)-1)
void *mmap(void *, size_t, int, int, int, off_t);
int munmap(void *, size_t);
int shm_open(const char *, int, mode_t);
int shm_unlink(const char *);
#endif
