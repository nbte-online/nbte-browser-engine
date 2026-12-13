#ifndef _QNX_PWD_H
#define _QNX_PWD_H
/* name, passwd, uid, gid, age, comment, gecos, dir, shell: getpwuid(0) in the guest (probe/posix.txt) */
#include "_qnx.h"
struct passwd { char *pw_name; char *pw_passwd; uid_t pw_uid; gid_t pw_gid; char *pw_age; char *pw_comment;
                char *pw_gecos; char *pw_dir; char *pw_shell; };
struct passwd *getpwuid(uid_t);
struct passwd *getpwnam(const char *);
int getpwuid_r(uid_t, struct passwd *, char *, size_t, struct passwd **);
int getpwnam_r(const char *, struct passwd *, char *, size_t, struct passwd **);
#endif
