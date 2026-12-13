#include "qnxmini.h"
char *strerror(int);
int main(void) { for (int n = 1; n < 300; n++) { const char *s = strerror(n); if (s && strncmp(s, "Unknown", 7)) printf("%d %s\n", n, s); } return 0; }
