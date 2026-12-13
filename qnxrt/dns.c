/* dns.c - getaddrinfo/freeaddrinfo/gai_strerror for the browser on QNX 6.5 (libqnxdns.a, linked before libsocket).
 *
 * The head unit's resolver has no /etc/resolv.conf and no _CS_RESOLVE, so the libsocket getaddrinfo fails for every name
 * (EAI_NODATA, measured with probe/tlsprobe.c). NetLink solves the same thing with its own UDP queries; this does the
 * same for anything that calls getaddrinfo (Qt's QHostInfo, OpenSSL BIO):
 *   - numeric IPv4/IPv6 hosts and "localhost" are answered without the network;
 *   - names: an A query over UDP to each server in $NBTE_DNS (comma separated), then 1.1.1.1 and 8.8.8.8.
 *     IPv4 only (the car's uplinks are IPv4).
 *   - a small cache (TTL clamped to 30..600 s) so a page with 40 resources does not ask 40 times.
 * The answers are BSD sockaddr_in (sin_len first) and NetBSD struct addrinfo, as the rest of the sysroot. */
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAXA 8
struct entry { char name[128]; in_addr_t a[MAXA]; int n; time_t until; };
static struct entry cache[32];
static int cache_next;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static int servers(in_addr_t *out, int max)
{
    int n = 0;
    const char *env = getenv("NBTE_DNS");
    char buf[512];
    if (env) {
        strncpy(buf, env, sizeof buf - 1); buf[sizeof buf - 1] = 0;
        char *save = NULL;
        for (char *t = strtok_r(buf, ", ", &save); t && n < max; t = strtok_r(NULL, ", ", &save)) {
            struct in_addr ia;
            if (inet_aton(t, &ia)) out[n++] = ia.s_addr;
        }
    }
    static const char *fallback[] = { "1.1.1.1", "8.8.8.8" };
    for (unsigned i = 0; i < 2 && n < max; i++) { struct in_addr ia; inet_aton(fallback[i], &ia); out[n++] = ia.s_addr; }
    return n;
}

/* one A query to one server; returns the number of addresses (0 = no such name, -1 = no answer / bad answer) */
static int query(in_addr_t server, const char *name, in_addr_t *out, unsigned *ttl)
{
    unsigned char q[300], r[1500];
    static unsigned short seq;
    unsigned short id = (unsigned short)(getpid() * 31 + ++seq + time(NULL));
    int len = 12;
    memset(q, 0, 12);
    q[0] = id >> 8; q[1] = id; q[2] = 0x01; q[5] = 1;                 /* RD, QDCOUNT 1 */
    for (const char *p = name; *p; ) {
        const char *dot = strchr(p, '.');
        int l = dot ? (int)(dot - p) : (int)strlen(p);
        if (l == 0 || l > 63 || len + l + 2 > 280) return -1;
        q[len++] = (unsigned char)l; memcpy(q + len, p, l); len += l;
        p += l; if (*p == '.') p++;
    }
    q[len++] = 0; q[len++] = 0; q[len++] = 1; q[len++] = 0; q[len++] = 1;   /* QTYPE A, QCLASS IN */

    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;
    struct sockaddr_in sa; memset(&sa, 0, sizeof sa);
    sa.sin_len = sizeof sa; sa.sin_family = AF_INET; sa.sin_port = htons(53); sa.sin_addr.s_addr = server;
    int got = -1;
    for (int attempt = 0; attempt < 2 && got < 0; attempt++) {
        if (sendto(s, q, len, 0, (struct sockaddr *)&sa, sizeof sa) != len) break;
        struct pollfd pf = { s, POLLIN, 0 };
        while (poll(&pf, 1, 1500) > 0) {
            int n = (int)recv(s, r, sizeof r, 0);
            if (n < 12 || r[0] != q[0] || r[1] != q[1] || !(r[2] & 0x80)) continue;
            int rcode = r[3] & 0x0f;
            if (rcode == 3) { got = 0; break; }                       /* NXDOMAIN */
            if (rcode != 0) break;
            int an = r[6] << 8 | r[7], p = 12, k = 0;
            for (int qd = r[4] << 8 | r[5]; qd > 0; qd--) {           /* skip the question */
                while (p < n && r[p] && !(r[p] & 0xc0)) p += r[p] + 1;
                p += (p < n && (r[p] & 0xc0)) ? 2 : 1; p += 4;
            }
            unsigned best = 600;
            for (; an > 0 && p + 10 <= n; an--) {
                while (p < n && r[p] && !(r[p] & 0xc0)) p += r[p] + 1;
                p += (p < n && (r[p] & 0xc0)) ? 2 : 1;
                if (p + 10 > n) break;
                int type = r[p] << 8 | r[p + 1], rdlen = r[p + 8] << 8 | r[p + 9];
                unsigned t = (unsigned)r[p + 4] << 24 | r[p + 5] << 16 | r[p + 6] << 8 | r[p + 7];
                p += 10;
                if (p + rdlen > n) break;
                if (type == 1 && rdlen == 4 && k < MAXA) { memcpy(&out[k++], r + p, 4); if (t < best) best = t; }
                p += rdlen;                                           /* CNAMEs: the A records follow in the same answer */
            }
            *ttl = best;
            got = k;
            break;
        }
    }
    close(s);
    return got;
}

static int resolve(const char *name, in_addr_t *out)
{
    time_t now = time(NULL);
    pthread_mutex_lock(&lock);
    for (int i = 0; i < 32; i++)
        if (cache[i].n && cache[i].until > now && !strcasecmp(cache[i].name, name)) {
            int n = cache[i].n; memcpy(out, cache[i].a, n * sizeof *out);
            pthread_mutex_unlock(&lock);
            return n;
        }
    pthread_mutex_unlock(&lock);

    in_addr_t sv[8];
    int ns = servers(sv, 8), n = -1;
    unsigned ttl = 60;
    for (int i = 0; i < ns && n < 0; i++) n = query(sv[i], name, out, &ttl);
    if (n > 0 && strlen(name) < sizeof cache[0].name) {
        if (ttl < 30) ttl = 30;
        if (ttl > 600) ttl = 600;
        pthread_mutex_lock(&lock);
        struct entry *e = &cache[cache_next++ % 32];
        strcpy(e->name, name); memcpy(e->a, out, n * sizeof *out); e->n = n; e->until = now + ttl;
        pthread_mutex_unlock(&lock);
    }
    return n;
}

static struct addrinfo *mk(int family, int socktype, int protocol, const void *addr, unsigned short port)
{
    size_t sl = family == AF_INET6 ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in);
    struct addrinfo *ai = calloc(1, sizeof *ai + sl);
    if (!ai) return NULL;
    ai->ai_family = family; ai->ai_socktype = socktype; ai->ai_protocol = protocol;
    ai->ai_addrlen = (socklen_t)sl; ai->ai_addr = (struct sockaddr *)(ai + 1);
    if (family == AF_INET6) {
        struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)ai->ai_addr;
        s6->sin6_len = (unsigned char)sl; s6->sin6_family = AF_INET6; s6->sin6_port = port;
        memcpy(&s6->sin6_addr, addr, 16);
    } else {
        struct sockaddr_in *s4 = (struct sockaddr_in *)ai->ai_addr;
        s4->sin_len = (unsigned char)sl; s4->sin_family = AF_INET; s4->sin_port = port;
        memcpy(&s4->sin_addr, addr, 4);
    }
    return ai;
}

/* one entry per socket type asked for (0 = stream and datagram, as the libc does) */
static int add(struct addrinfo ***tail, const struct addrinfo *h, int family, const void *addr, unsigned short port)
{
    static const int types[2][2] = { { SOCK_STREAM, IPPROTO_TCP }, { SOCK_DGRAM, IPPROTO_UDP } };
    for (int i = 0; i < 2; i++) {
        if (h && h->ai_socktype && h->ai_socktype != types[i][0]) continue;
        struct addrinfo *ai = mk(family, types[i][0], types[i][1], addr, port);
        if (!ai) return EAI_MEMORY;
        **tail = ai; *tail = &ai->ai_next;
    }
    return 0;
}

void freeaddrinfo(struct addrinfo *ai)
{
    while (ai) { struct addrinfo *n = ai->ai_next; free(ai->ai_canonname); free(ai); ai = n; }
}

int getaddrinfo(const char *host, const char *serv, const struct addrinfo *hints, struct addrinfo **res)
{
    int family = hints ? hints->ai_family : AF_UNSPEC, flags = hints ? hints->ai_flags : 0;
    unsigned short port = 0;
    *res = NULL;
    if (!host && !serv) return EAI_NONAME;
    if (family != AF_UNSPEC && family != AF_INET && family != AF_INET6) return EAI_FAMILY;
    if (serv && *serv) {
        char *end; long p = strtol(serv, &end, 10);
        if (*end || p < 0 || p > 65535) {
            if (!strcmp(serv, "http")) p = 80; else if (!strcmp(serv, "https")) p = 443; else return EAI_SERVICE;
        }
        port = htons((unsigned short)p);
    }
    struct addrinfo *head = NULL, **tail = &head;
    unsigned char a6[16];
    struct in_addr a4;
    int e = 0;
    if (!host) {
        in_addr_t any = (flags & AI_PASSIVE) ? INADDR_ANY : htonl(INADDR_LOOPBACK);
        e = add(&tail, hints, AF_INET, &any, port);
    } else if (inet_pton(AF_INET, host, &a4) == 1) {
        if (family == AF_INET6) return EAI_ADDRFAMILY;
        e = add(&tail, hints, AF_INET, &a4, port);
    } else if (inet_pton(AF_INET6, host, a6) == 1) {
        if (family == AF_INET) return EAI_ADDRFAMILY;
        e = add(&tail, hints, AF_INET6, a6, port);
    } else if (flags & AI_NUMERICHOST) {
        return EAI_NONAME;
    } else if (!strcasecmp(host, "localhost")) {
        in_addr_t lo = htonl(INADDR_LOOPBACK);
        e = add(&tail, hints, AF_INET, &lo, port);
    } else {
        if (family == AF_INET6) return EAI_NODATA;
        in_addr_t a[MAXA];
        int n = resolve(host, a);
        if (n < 0) return EAI_AGAIN;
        if (n == 0) return EAI_NONAME;
        for (int i = 0; i < n && !e; i++) e = add(&tail, hints, AF_INET, &a[i], port);
    }
    if (e) { freeaddrinfo(head); return e; }
    if (head && (flags & AI_CANONNAME)) head->ai_canonname = strdup(host ? host : "localhost");
    *res = head;
    return 0;
}

const char *gai_strerror(int e)
{
    switch (e) {
    case EAI_AGAIN: return "Temporary failure in name resolution";
    case EAI_BADFLAGS: return "Invalid flags";
    case EAI_FAIL: return "Non-recoverable failure in name resolution";
    case EAI_FAMILY: return "Address family not supported";
    case EAI_MEMORY: return "Memory allocation failure";
    case EAI_NODATA: return "No address associated with hostname";
    case EAI_NONAME: return "Name or service not known";
    case EAI_SERVICE: return "Service not supported for socket type";
    case EAI_SOCKTYPE: return "Socket type not supported";
    case EAI_SYSTEM: return "System error";
    default: return "Unknown error";
    }
}
