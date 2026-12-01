/* POSIX names .NET's System.Native refers to that no module a title loads exports. */
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <unistd.h>


char *mkdtemp(char *name) { (void)name; errno = ENOSYS; return NULL; }
void setgrent(void) {}
void endgrent(void) {}
void *getgrent(void) { return NULL; }
int getgrgid_r(unsigned gid, void *group, char *buffer, size_t size, void **result) {
    (void)gid, (void)group, (void)buffer, (void)size;
    *result = NULL;
    return 0;
}
int getpwnam_r(const char *name, void *user, char *buffer, size_t size, void **result) {
    (void)name, (void)user, (void)buffer, (void)size;
    *result = NULL;
    return 0;
}
int posix_fadvise(int fd, long offset, long length, int advice) {
    (void)fd, (void)offset, (void)length, (void)advice;
    return 0;
}
int pipe2(int fds[2], int flags) {
    if (pipe(fds) != 0) return -1;
    for (int i = 0; i < 2; ++i) {
        if (flags & O_CLOEXEC) fcntl(fds[i], F_SETFD, FD_CLOEXEC);
        if (flags & O_NONBLOCK) fcntl(fds[i], F_SETFL, O_NONBLOCK);
    }
    return 0;
}

#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/wait.h>
int mkfifo(const char *path, mode_t mode) { (void)path, (void)mode; errno = ENOSYS; return -1; }
int mknod(const char *path, mode_t mode, dev_t device) { (void)path, (void)mode, (void)device; errno = ENOSYS; return -1; }
int setgid(gid_t group) { (void)group; errno = ENOSYS; return -1; }
int waitid(idtype_t type, id_t id, siginfo_t *info, int options) {
    (void)type, (void)id, (void)info, (void)options;
    errno = ECHILD;
    return -1;
}

#include <netdb.h>
#include <sys/mount.h>
int statfs(const char *path, struct statfs *buffer) { (void)path, (void)buffer; errno = ENOSYS; return -1; }
int fstatfs(int fd, struct statfs *buffer) { (void)fd, (void)buffer; errno = ENOSYS; return -1; }
int getmntinfo(struct statfs **mounts, int mode) { (void)mounts, (void)mode; return 0; }
int lchflags(const char *path, unsigned long flags) { (void)path, (void)flags; errno = ENOTSUP; return -1; }
const char *gai_strerror(int code) { (void)code; return "name lookup is not available"; }
