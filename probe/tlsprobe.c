/* tlsprobe.c - getaddrinfo + connect + OpenSSL TLS handshake + HTTP GET to nbte.online, no cert check (first light). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    struct addrinfo h = { 0 }, *r = 0; h.ai_family = AF_INET; h.ai_socktype = SOCK_STREAM;
    int e = getaddrinfo("nbte.online", NULL, &h, &r); printf("gai=%d\n", e); if (e) return 1;
    ((struct sockaddr_in *)r->ai_addr)->sin_port = htons(443);
    int s = socket(AF_INET, SOCK_STREAM, 0); if (connect(s, r->ai_addr, r->ai_addrlen)) { perror("connect"); return 1; }
    SSL_CTX *c = SSL_CTX_new(TLS_client_method()); SSL *ssl = SSL_new(c); SSL_set_fd(ssl, s);
    SSL_set_tlsext_host_name(ssl, "nbte.online");
    if (SSL_connect(ssl) != 1) { ERR_print_errors_fp(stdout); return 1; }
    printf("tls %s %s\n", SSL_get_version(ssl), SSL_get_cipher(ssl));
    const char *q = "GET /healthz HTTP/1.1\r\nHost: nbte.online\r\nConnection: close\r\n\r\n"; SSL_write(ssl, q, strlen(q));
    char b[512]; int n = SSL_read(ssl, b, sizeof b - 1); if (n > 0) { b[n] = 0; char *nl = strchr(b, '\r'); if (nl) *nl = 0; printf("%s\n", b); }
    return 0;
}
