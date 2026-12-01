/* Names Godot's Unix code refers to that no module a title loads exports. */
#include <stddef.h>
void *kvm_openfiles(const char *a, const char *b, const char *c, int flags, char *errors) {
    (void)a, (void)b, (void)c, (void)flags, (void)errors;
    return NULL;
}
int kvm_getswapinfo(void *kd, void *info, int entries, int flags) {
    (void)kd, (void)info, (void)entries, (void)flags;
    return -1;
}
int kvm_close(void *kd) { (void)kd; return 0; }

/* Asked for by .NET's networking and memory-mapped files; there is nothing to say on the console. */
#include <stddef.h>
int posix_madvise(void *address, size_t length, int advice) { (void)address, (void)length, (void)advice; return 0; }
unsigned if_nametoindex(const char *name) { (void)name; return 0; }
char *if_indextoname(unsigned index, char *name) { (void)index, (void)name; return NULL; }
int getnameinfo(const void *address, unsigned size, char *host, unsigned host_size, char *service, unsigned service_size,
                int flags) {
    (void)address, (void)size, (void)host, (void)host_size, (void)service, (void)service_size, (void)flags;
    return 4; /* EAI_FAIL */
}

/* The log holds errors only. The graphics driver's fprintf and fwrite are renamed to these in the linked copy of its
 * library (tools/link-title.sh), to leave out its three routine lines; everything else it says goes through. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
int radv_fprintf(FILE *stream, const char *format, ...) {
    if (!strncmp(format, "radv/ps5 submissions", 20) || !strncmp(format, "ac_compute_device_uuid", 22) ||
        strstr(format, "framebuffers registered as set"))
        return 0;
    va_list args;
    va_start(args, format);
    const int written = vfprintf(stream, format, args);
    va_end(args);
    return written;
}
size_t radv_fwrite(const void *data, size_t size, size_t count, FILE *stream) {
    if (size * count >= 22 && !memcmp(data, "ac_compute_device_uuid", 22)) return count;
    return fwrite(data, size, count, stream);
}
