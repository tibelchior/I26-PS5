/* What the .NET runtime needs from the console that the patched sources call into. */
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int32_t sceKernelAllocateDirectMemory(int64_t start, int64_t end, size_t length, size_t alignment, int type,
                                      int64_t *physical);
int32_t sceKernelReleaseDirectMemory(int64_t start, size_t length);
int32_t sceKernelMapDirectMemory(void **address, size_t length, int protection, int flags, int64_t start,
                                 size_t alignment);
int32_t sceKernelMunmap(void *address, size_t length);
int64_t sceKernelGetDirectMemorySize(void);

int ps5_activations; /* thread interruptions so far (runtime-ps5/patches), reported by ps5_main.c */

#define UNIT ((size_t)0x10000)        /* direct memory is handed out in 64 KiB units */
#define CPU_MEMORY 12                  /* memory type for CPU-only data */
#define CPU_READ_WRITE 0x03
#define HINT ((uintptr_t)0x3000000000) /* away from the GPU window and the title heap */
#define RANGES 64

static struct { void *address; size_t bytes; int64_t physical; } ranges[RANGES];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* The collector's VirtualReserve: a range backed with zeroed direct memory. */
void *ps5gc_reserve(size_t size, size_t alignment) {
    const size_t bytes = (size + UNIT - 1) & ~(UNIT - 1);
    if (alignment < UNIT) alignment = UNIT;
    int64_t physical = 0;
    void *address = (void *)HINT;
    int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), bytes, alignment, CPU_MEMORY, &physical);
    if (rc == 0) {
        rc = sceKernelMapDirectMemory(&address, bytes, CPU_READ_WRITE, 0, physical, alignment);
        if (rc != 0) sceKernelReleaseDirectMemory(physical, bytes);
    }
    if (rc != 0) {
        fprintf(stderr, "ps5gc: %zu MB refused (0x%08x)\n", bytes >> 20, (unsigned)rc);
        return NULL;
    }
    memset(address, 0, bytes); /* released direct memory comes back as it was */
    pthread_mutex_lock(&lock);
    for (int i = 0; i < RANGES; ++i)
        if (!ranges[i].address) {
            ranges[i].address = address, ranges[i].bytes = bytes, ranges[i].physical = physical;
            break;
        }
    pthread_mutex_unlock(&lock);
    return address;
}

_Bool ps5gc_release(void *address, size_t size) {
    (void)size;
    _Bool found = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < RANGES; ++i)
        if (ranges[i].address == address) {
            sceKernelMunmap(address, ranges[i].bytes);
            sceKernelReleaseDirectMemory(ranges[i].physical, ranges[i].bytes);
            ranges[i].address = NULL;
            found = 1;
            break;
        }
    pthread_mutex_unlock(&lock);
    return found;
}

/* The runtime's unwinder finds the unwind tables through this; a title has one image. */
#include <link.h>
extern char __ps5_text_start[], __ps5_image_end[], __eh_frame_hdr_start[], __eh_frame_hdr_end[];

int dl_iterate_phdr(int (*callback)(struct dl_phdr_info *, size_t, void *), void *data) {
    static Elf_Phdr headers[2];
    headers[0].p_type = PT_LOAD;
    headers[0].p_flags = PF_R | PF_X;
    headers[0].p_vaddr = (uintptr_t)__ps5_text_start;
    headers[0].p_memsz = (uintptr_t)(__ps5_image_end - __ps5_text_start);
    headers[1].p_type = PT_GNU_EH_FRAME;
    headers[1].p_flags = PF_R;
    headers[1].p_vaddr = (uintptr_t)__eh_frame_hdr_start;
    headers[1].p_memsz = (uintptr_t)(__eh_frame_hdr_end - __eh_frame_hdr_start);
    struct dl_phdr_info info;
    memset(&info, 0, sizeof info);
    info.dlpi_addr = 0; /* the addresses above are already absolute */
    info.dlpi_name = "eboot";
    info.dlpi_phdr = headers;
    info.dlpi_phnum = 2;
    return callback(&info, sizeof info, data);
}
