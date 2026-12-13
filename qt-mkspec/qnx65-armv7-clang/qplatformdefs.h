/* qplatformdefs.h for qnx65-armv7-clang: the QNX one without large-file names (off_t is 32-bit on QNX 6.5 ARM and
 * the firmware libc has no *64 set Qt would use) and without its inline getpagesize (our unistd.h declares the libc one). */
#ifndef QPLATFORMDEFS_H
#define QPLATFORMDEFS_H
#include "qglobal.h"
#include <unistd.h>
#define __STDC_CONSTANT_MACROS
#include <pthread.h>
#include <dirent.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#define QT_NO_READDIR64
#include "../common/posix/qplatformdefs.h"
#define QT_SNPRINTF ::snprintf
#define QT_VSNPRINTF ::vsnprintf
#include <stdlib.h>
#endif
