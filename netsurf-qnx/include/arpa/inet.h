#ifndef _QNX_ARPA_INET_H
#define _QNX_ARPA_INET_H
#include <netinet/in.h>
int inet_aton(const char *, struct in_addr *);
int inet_pton(int, const char *, void *);
const char *inet_ntop(int, const void *, char *, unsigned);
char *inet_ntoa(struct in_addr);
#endif
