#ifndef _QNX_SIGNAL_H
#define _QNX_SIGNAL_H
/* numbers from strsignal() in the guest (probe/posix2.txt); sigaction = { handler, flags, sigset_t(2 words) } and
 * sigaddset(n) sets bit n-1: measured (probe/posix.txt) */
#include "_qnx.h"
#include <time.h>
typedef void (*sighandler_t)(int);
typedef int pthread_t;
typedef int sig_atomic_t;
typedef struct { long __bits[2]; } sigset_t;
union sigval { int sival_int; void *sival_ptr; };
typedef struct { int si_signo; int si_code; int si_errno; union { int __pad[7]; struct { pid_t __pid; union { uid_t __uid; } __u; int __status; } __c; } __data; } siginfo_t;
#define si_pid __data.__c.__pid
#define si_status __data.__c.__status
struct sigaction { union { void (*_sa_handler)(int); void (*_sa_sigaction)(int, siginfo_t *, void *); } __sa_un;
                   int sa_flags; sigset_t sa_mask; };
#define sa_handler __sa_un._sa_handler
#define sa_sigaction __sa_un._sa_sigaction
typedef struct { void *ss_sp; size_t ss_size; int ss_flags; } stack_t;
#define SIG_ERR ((sighandler_t)-1)
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_HOLD ((sighandler_t)2)
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGIOT 6
#define SIGABRT 6
#define SIGEMT 7
#define SIGDEADLK 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGBUS 10
#define SIGSEGV 11
#define SIGSYS 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGUSR1 16
#define SIGUSR2 17
#define SIGCHLD 18
#define SIGCLD SIGCHLD
#define SIGPWR 19
#define SIGWINCH 20
#define SIGURG 21
#define SIGPOLL 22
#define SIGIO SIGPOLL
#define SIGSTOP 23
#define SIGTSTP 24
#define SIGCONT 25
#define SIGTTIN 26
#define SIGTTOU 27
#define SIGVTALRM 28
#define SIGPROF 29
#define SIGXCPU 30
#define SIGXFSZ 31
#define SIGRTMIN 41
#define SIGRTMAX 56
#define NSIG 57
#define _NSIG NSIG
#define SA_NOCLDSTOP 0x0001
#define SA_SIGINFO 0x0002
#define SA_RESETHAND 0x0004
#define SA_NODEFER 0x0008
#define SA_NOCLDWAIT 0x0020
#define SA_RESTART 0         /* QNX 6.5 has no restartable syscalls: asking for it is a no-op */
#define CLD_EXITED 1
#define CLD_KILLED 2
#define CLD_DUMPED 3
#define CLD_TRAPPED 4
#define CLD_STOPPED 5
#define CLD_CONTINUED 6
#define SIG_BLOCK 0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2
sighandler_t signal(int, sighandler_t);
int raise(int);
int kill(pid_t, int);
int sigaction(int, const struct sigaction *, struct sigaction *);
int sigemptyset(sigset_t *);
int sigfillset(sigset_t *);
int sigaddset(sigset_t *, int);
int sigdelset(sigset_t *, int);
int sigismember(const sigset_t *, int);
int sigprocmask(int, const sigset_t *, sigset_t *);
int pthread_sigmask(int, const sigset_t *, sigset_t *);
int pthread_kill(pthread_t, int);
int sigwait(const sigset_t *, int *);
int sigsuspend(const sigset_t *);
int sigpending(sigset_t *);
/* what a SA_SIGINFO handler gets as its third argument (probe/uctx.c): uc_mcontext at offset 24 starts with
   r0..r15 and cpsr; the FPU block after it is left out. Field names as glibc's, which JavaScriptCore reads. */
typedef struct {
    unsigned long arm_r0, arm_r1, arm_r2, arm_r3, arm_r4, arm_r5, arm_r6, arm_r7, arm_r8, arm_r9, arm_r10;
    unsigned long arm_fp, arm_ip, arm_sp, arm_lr, arm_pc, arm_cpsr;
} mcontext_t;
typedef struct ucontext {
    struct ucontext *uc_link;
    sigset_t uc_sigmask;
    stack_t uc_stack;
    mcontext_t uc_mcontext;
} ucontext_t;
#endif
