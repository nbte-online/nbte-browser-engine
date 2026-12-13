#ifndef _QNX_SYS_IOCTL_H
#define _QNX_SYS_IOCTL_H
/* BSD encoding; FIONREAD and FIONBIO checked in the guest */
#define IOCPARM_MASK 0x1fff
#define IOC_VOID 0x20000000
#define IOC_OUT 0x40000000
#define IOC_IN 0x80000000
#define IOC_INOUT (IOC_IN | IOC_OUT)
#define _IOC(io, g, n, l) ((int)((io) | (((l) & IOCPARM_MASK) << 16) | ((g) << 8) | (n)))
#define _IO(g, n) _IOC(IOC_VOID, (g), (n), 0)
#define _IOR(g, n, t) _IOC(IOC_OUT, (g), (n), sizeof(t))
#define _IOW(g, n, t) _IOC(IOC_IN, (g), (n), sizeof(t))
#define _IOWR(g, n, t) _IOC(IOC_INOUT, (g), (n), sizeof(t))
#define FIONREAD _IOR('f', 127, int)
#define FIONBIO _IOW('f', 126, int)
#define FIOASYNC _IOW('f', 125, int)
#define SIOCGIFFLAGS _IOWR('i', 17, struct ifreq)
#define SIOCGIFMTU _IOWR('i', 126, struct ifreq)
#define SIOCGIFADDR _IOWR('i', 33, struct ifreq)
int ioctl(int, int, ...);
#endif
