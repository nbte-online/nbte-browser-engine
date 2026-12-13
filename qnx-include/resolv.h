#ifndef _QNX_RESOLV_H
#define _QNX_RESOLV_H
/* Qt includes this only for its unused res_init path; nothing here talks to a resolver (libqnxdns does names) */
#include <netinet/in.h>
#include <arpa/nameser.h>
/* only the members Qt names; Qt never fills one here (its res_ninit pointer stays null on QNX) */
struct __res_state { char *dnsrch[7]; char defdname[256]; };
#endif
