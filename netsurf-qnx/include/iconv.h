#ifndef _QNX_ICONV_H
#define _QNX_ICONV_H
#include "_qnx.h"
/* firmware /lib/libiconv.so.1 is GNU libiconv: the exported names carry the lib prefix */
typedef void *iconv_t;
#define iconv_open libiconv_open
#define iconv libiconv
#define iconv_close libiconv_close
iconv_t libiconv_open(const char *, const char *);
size_t libiconv(iconv_t, char **, size_t *, char **, size_t *);
int libiconv_close(iconv_t);
#endif
