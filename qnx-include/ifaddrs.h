#ifndef _QNX_IFADDRS_H
#define _QNX_IFADDRS_H
/* 7 words, NetBSD order: checked in the guest */
#include <sys/socket.h>
struct ifaddrs { struct ifaddrs *ifa_next; char *ifa_name; unsigned int ifa_flags; struct sockaddr *ifa_addr;
                 struct sockaddr *ifa_netmask; struct sockaddr *ifa_dstaddr; void *ifa_data; };
#define ifa_broadaddr ifa_dstaddr
int getifaddrs(struct ifaddrs **);
void freeifaddrs(struct ifaddrs *);
#endif
