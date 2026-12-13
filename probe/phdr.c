#include "qnxmini.h"
struct info { unsigned addr; const char *name; const unsigned *phdr; unsigned short phnum; };
int dl_iterate_phdr(int (*)(struct info *, size_t, void *), void *);
static int cb(struct info *i, size_t sz, void *d) {
    (void)d; printf("size=%u addr=%x name=%s phdr=%p phnum=%u\n", (unsigned)sz, i->addr, i->name ? i->name : "(null)", (void *)i->phdr, i->phnum);
    for (int k = 0; k < i->phnum && k < 12; k++) { const unsigned *p = i->phdr + k * 8; printf("   type=%x vaddr=%x memsz=%x\n", p[0], p[2], p[5]); }
    return 0;
}
int main(void) { printf("main=%p\n", (void *)main); dl_iterate_phdr(cb, 0); return 0; }
