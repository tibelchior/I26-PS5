/* The console's getcwd faults in a title and realpath is refused (libps5platform's libc.h; the version linked here has
 * no replacements). Linked with --wrap=getcwd and --wrap=realpath. The working directory is the title's folder: nothing
 * here changes it, and there are no symbolic links to follow. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define LIMIT 1024
static const char home[] = "/app0";

char *__wrap_getcwd(char *buffer, size_t size) {
    if (!buffer) {
        if (!size) size = sizeof home;
        if (size < sizeof home) { errno = ERANGE; return NULL; }
        buffer = malloc(size);
        if (!buffer) return NULL;
    } else if (size < sizeof home) {
        errno = size ? ERANGE : EINVAL;
        return NULL;
    }
    return memcpy(buffer, home, sizeof home);
}

/* The path made absolute with "." and ".." resolved; it must exist. */
char *__wrap_realpath(const char *path, char *resolved) {
    if (!path || !*path) {
        errno = path ? ENOENT : EINVAL;
        return NULL;
    }
    char out[LIMIT];
    size_t n = 0;
    if (*path != '/') n = sizeof home - 1, memcpy(out, home, n);
    for (const char *p = path; *p;) {
        while (*p == '/') ++p;
        const size_t part = strcspn(p, "/");
        if (part == 2 && p[0] == '.' && p[1] == '.') {
            while (n && out[--n] != '/') {}
        } else if (part && !(part == 1 && *p == '.')) {
            if (n + part + 2 > LIMIT) { errno = ENAMETOOLONG; return NULL; }
            out[n++] = '/';
            memcpy(out + n, p, part);
            n += part;
        }
        p += part;
    }
    if (!n) out[n++] = '/';
    out[n] = 0;
    struct stat status;
    if (stat(out, &status) != 0) return NULL;
    if (!resolved) resolved = malloc(LIMIT);
    if (!resolved) return NULL;
    return memcpy(resolved, out, n + 1);
}
