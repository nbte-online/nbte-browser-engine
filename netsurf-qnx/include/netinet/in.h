#ifndef _QNX_NETINET_IN_H
#define _QNX_NETINET_IN_H
#include <stdint.h>
struct in_addr { uint32_t s_addr; };
struct in6_addr { uint8_t s6_addr[16]; };
#define AF_INET 2
#define AF_INET6 24
#define INET_ADDRSTRLEN 16
#define INET6_ADDRSTRLEN 46
#define htons(x) __builtin_bswap16(x)
#define ntohs(x) __builtin_bswap16(x)
#define htonl(x) __builtin_bswap32(x)
#define ntohl(x) __builtin_bswap32(x)
#endif
