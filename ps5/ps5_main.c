/* Title startup for the .NET test: logs to files, runs the managed main, leaves through the system service. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <signal.h>
#include <stdint.h>
#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int sceSystemServiceHideSplashScreen(void);
int sceSystemServiceLoadExec(const char *path, char *const argv[]);
int __real_main(int argc, char **argv);

/* Faults the runtime does not turn into exceptions end up here (it chains to the handler it found): say where.
 * Addresses are relative to the code's start, for llvm-addr2line on dist/simtest.symbols.elf. */
extern char __ps5_text_start[], __ps5_image_end[];
static int logging; /* stderr is the log file */

/* A second log, data/trace.log, for a title that ends without a word: written with write() alone, so it can be used
 * inside signal handlers and does not depend on the C library's streams or their locks. Numbers are hexadecimal:
 * milliseconds since the start, thread, what, three values. The runtime's interruptions use it too. */
ssize_t __real_write(int fd, const void *data, size_t size);
static int trace_fd = -1;
static int64_t trace_begun;
static int traced;

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

static char *hex(char *at, uint64_t value) {
    char digits[16];
    int n = 0;
    do digits[n++] = "0123456789abcdef"[value & 15];
    while (value >>= 4);
    *at++ = ' ';
    while (n) *at++ = digits[--n];
    return at;
}

static int trace_all; /* PS5_TRACE set: the runtime's pause and collection steps too (thousands of lines) */

void ps5_trace(const char *what, uint64_t a, uint64_t b, uint64_t c) {
    if (!trace_all && (!strncmp(what, "gc-", 3) || !strncmp(what, "hj-", 3) || !strncmp(what, "act-", 4))) return;
    if (trace_fd < 0 || __atomic_add_fetch(&traced, 1, __ATOMIC_RELAXED) > 20000) return;
    const int saved = errno;
    char line[160], *at = line;
    at = hex(at, (uint64_t)(now_ms() - trace_begun));
    at = hex(at, (uint64_t)(uintptr_t)pthread_self());
    *at++ = ' ';
    for (int i = 0; i < 24 && what[i]; ++i) *at++ = what[i];
    at = hex(hex(hex(at, a), b), c);
    *at++ = '\n';
    __real_write(trace_fd, line, (size_t)(at - line));
    errno = saved;
}

/* How the .NET runtime pauses threads for a collection (runtime-ps5/patches), from PS5_PAUSE: 2 (the default) no
 * signals, a thread stops when it next allocates or calls out; 0 "signal", as on Linux; 1 "returns": signal, but
 * never hold a thread inside the handler. Signals made the first mission's load 19.6 s instead of 3.2 s on the console
 * (the trace written from the handler may be part of that). Set in data/args.txt, e.g. env:PS5_PAUSE=signal. */
int ps5_pause_mode(void) {
    static int mode = -1;
    if (mode < 0) {
        const char *value = getenv("PS5_PAUSE");
        mode = !value ? 2 : strcmp(value, "signal") == 0 ? 0 : strcmp(value, "returns") == 0 ? 1 : 2;
        ps5_trace("pause-mode", (uint64_t)mode, 0, 0);
    }
    return mode;
}

/* Addresses on the stack, for llvm-addr2line as above. */
static void backtrace_to_log(const uintptr_t *frame) {
    char line[64];
    for (int i = 0; i < 24 && frame && ((uintptr_t)frame & 7) == 0; ++i) {
        const uintptr_t at = frame[1] - (uintptr_t)__ps5_text_start;
        if (at >= (uintptr_t)(__ps5_image_end - __ps5_text_start)) break;
        snprintf(line, sizeof line, "title:   from 0x%llx\n", (unsigned long long)at);
        fputs(line, stderr);
        const uintptr_t *next = (const uintptr_t *)frame[0];
        if (next <= frame || (const char *)next - (const char *)frame > 1 << 20) break;
        frame = next;
    }
}

static void fault(int signal_number, siginfo_t *info, void *context) {
    const mcontext_t *m = &((ucontext_t *)context)->uc_mcontext;
    char line[200];
    ps5_trace("fault", (uint64_t)signal_number, m->mc_rip - (uintptr_t)__ps5_text_start, m->mc_rsp);
    ps5_trace("fault-address", (uint64_t)(uintptr_t)info->si_addr, 0, 0);
    snprintf(line, sizeof line, "title: signal %d at address %p, code 0x%llx\n", signal_number, info->si_addr,
             (unsigned long long)(m->mc_rip - (uintptr_t)__ps5_text_start));
    fputs(line, stderr);
    snprintf(line, sizeof line, "title: stack pointer %p, thread %p\n", (void *)(uintptr_t)m->mc_rsp, (void *)pthread_self());
    fputs(line, stderr);
    backtrace_to_log((const uintptr_t *)m->mc_rbp);
    sceSystemServiceLoadExec("exit", NULL);
    usleep(1500 * 1000);
    _exit(1);
}

/* The runtime's fail-fast calls abort(); the console's ended the title without a word (--wrap=abort). */
_Noreturn void __wrap_abort(void) {
    ps5_trace("abort", (uintptr_t)__builtin_return_address(0) - (uintptr_t)__ps5_text_start, 0, 0);
    fputs("title: abort() called\n", stderr);
    backtrace_to_log(__builtin_frame_address(0));
    sceSystemServiceLoadExec("exit", NULL);
    usleep(1500 * 1000);
    _exit(3);
}

/* Logs go to data/ in the title folder, as in the other ports, or to /data/i26 if that cannot be written.
 * A title's descriptors 1 and 2 cannot be redirected with dup2 (that leaves the log empty): the streams are
 * reopened on the file, and the writes .NET aims at 1 and 2 are sent to it (--wrap=write, --wrap=fcntl).
 * Opened from a constructor, so that there is a log even if something fails before main. */
static const char *data_dir = "/app0/data";

int __real_fcntl(int fd, int command, ...);

ssize_t __wrap_write(int fd, const void *data, size_t size) {
    if ((fd == 1 || fd == 2) && logging) { /* through the stream: the log is a stdio file, not a descriptor to write */
        const size_t written = fwrite(data, 1, size, stderr);
        fflush(stderr);
        return (ssize_t)written;
    }
    return __real_write(fd, data, size);
}

/* .NET duplicates descriptors 1 and 2 before it writes to the console. The console refused the duplicate ("Invalid
 * argument", every write), so they are handed back as they are: --wrap=write sends their writes to the log. */
int __wrap_fcntl(int fd, int command, ...) {
    va_list args;
    va_start(args, command);
    const intptr_t argument = va_arg(args, intptr_t);
    va_end(args);
    if ((fd == 1 || fd == 2) && (command == F_DUPFD || command == F_DUPFD_CLOEXEC)) return fd;
    if (command == F_DUPFD_CLOEXEC) { /* the console refuses it: duplicate, then mark */
        const int copy = __real_fcntl(fd, F_DUPFD, argument);
        if (copy >= 0) __real_fcntl(copy, F_SETFD, FD_CLOEXEC);
        return copy;
    }
    return __real_fcntl(fd, command, argument);
}

/* The Godot title (godot/) builds this file with its own arguments and a longer limit. */
#ifndef WATCHDOG_SECONDS
#define WATCHDOG_SECONDS 60
#endif

/* A test that stops making progress still ends, and says so. */
extern int ps5_activations __attribute__((weak)); /* ps5_dotnet.c */
int32_t sceKernelAvailableFlexibleMemorySize(size_t *size);
int32_t sceKernelAvailableDirectMemorySize(int64_t start, int64_t end, size_t alignment, int64_t *where, size_t *size);
int64_t sceKernelGetDirectMemorySize(void);

/* A test that stops making progress still ends, and says so. */
static void *watchdog(void *unused) {
    (void)unused;
    sleep(WATCHDOG_SECONDS);
    fprintf(stderr, "title: watchdog, still running after %d s; closing\n", WATCHDOG_SECONDS);
    sceSystemServiceLoadExec("exit", NULL);
    usleep(1500 * 1000);
    _exit(2);
}

static int writable(const char *dir) {
    char probe[64];
    mkdir(dir, 0777);
    snprintf(probe, sizeof probe, "%s/.write-test", dir);
    FILE *f = fopen(probe, "w");
    if (!f) return 0;
    fclose(f);
    remove(probe);
    return 1;
}

static void exiting(void) { fprintf(stderr, "title: exit called\n"); }

#ifdef TITLE_ARGS /* the Godot titles are linked with --wrap=exit --wrap=_exit --wrap=lstat */
/* The console refuses lstat to a title for its own files (EPERM), which .NET asks first for a file's size or
 * attributes (FileInfo.Length ended the load of a mission with a car). There are no links to tell apart: stat. */
int __real_lstat(const char *path, struct stat *status);
int __wrap_lstat(const char *path, struct stat *status) {
    const int result = __real_lstat(path, status);
    return result != 0 && errno == EPERM ? stat(path, status) : result;
}

_Noreturn void __real_exit(int status);
_Noreturn void __real__exit(int status);
_Noreturn void __wrap_exit(int status) {
    ps5_trace("exit", (uint64_t)status, (uintptr_t)__builtin_return_address(0) - (uintptr_t)__ps5_text_start, 0);
    __real_exit(status);
}
_Noreturn void __wrap__exit(int status) {
    ps5_trace("_exit", (uint64_t)status, (uintptr_t)__builtin_return_address(0) - (uintptr_t)__ps5_text_start, 0);
    __real__exit(status);
}
#endif

/* data/trace.log, only with env:PS5_TRACE=1 in data/args.txt. */
static void open_trace(void) {
    char trace[64], older[64];
    snprintf(trace, sizeof trace, "%s/trace.log", data_dir);
    snprintf(older, sizeof older, "%s/trace.prev.log", data_dir);
    rename(trace, older);
    trace_begun = now_ms();
    trace_fd = open(trace, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0666);
    ps5_trace("code-at", (uintptr_t)__ps5_text_start, (uintptr_t)__ps5_image_end, 0);
}

__attribute__((constructor(101))) static void open_log(void) {
    if (!writable(data_dir)) {
        data_dir = "/data/i26";
        writable(data_dir);
    }
    char path[64], previous[64];
    snprintf(path, sizeof path, "%s/runtime.log", data_dir);
    snprintf(previous, sizeof previous, "%s/runtime.prev.log", data_dir);
    rename(path, previous);
    if (!freopen(path, "a", stderr)) return;
    /* A line at a time. Unbuffered, the console's libc let two writers' lines mix letter by letter, which means very
     * many small writes. */
    static char error_line[2048], output_line[2048];
    setvbuf(stderr, error_line, _IOLBF, sizeof error_line);
    logging = 1;
    if (freopen(path, "a", stdout)) setvbuf(stdout, output_line, _IOLBF, sizeof output_line);
    /* the log holds errors only; this line and the one at the end tell a crash without a word from a normal close */
    fprintf(stderr, "title: started, build " __DATE__ " " __TIME__ "\n");
}

int __wrap_main(int argc, char **argv) {
    (void)argc, (void)argv;
    atexit(exiting);
    sceSystemServiceHideSplashScreen();
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = fault;
    /* A stack of their own for the faults, so that a stack overflow on the main thread can be reported too (the
     * runtime keeps SA_ONSTACK when it puts its own handler in front). */
    static char signal_stack[256 * 1024];
    const stack_t own = {.ss_sp = signal_stack, .ss_size = sizeof signal_stack};
    const int has_stack = sigaltstack(&own, NULL) == 0;
    if (!has_stack) fprintf(stderr, "title: no separate signal stack\n");
    action.sa_flags = SA_SIGINFO | (has_stack ? SA_ONSTACK : 0);
    /* the faults, and every other signal whose default is to end the process without a word (SIGUSR1 is .NET's) */
    const int faults[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS, SIGTRAP, SIGEMT, SIGHUP, SIGINT, SIGQUIT,
                          SIGALRM, SIGTERM, SIGXCPU, SIGXFSZ, SIGUSR2, SIGVTALRM, SIGPROF};
    for (unsigned i = 0; i < sizeof faults / sizeof *faults; ++i) sigaction(faults[i], &action, NULL);
    signal(SIGPIPE, SIG_IGN);
    pthread_t guard;
    if (pthread_create(&guard, NULL, watchdog, NULL) == 0) pthread_detach(guard);
#ifdef TITLE_ARGS
    /* No background collection: a collection crashed while marking (a reference to nowhere) during a mission load,
     * cause unknown; without it there is one thing less that depends on the console behaving as Linux does. Settings in
     * data/args.txt are applied after this one and win: env:DOTNET_gcConcurrent=1, env:DOTNET_HeapVerify=1. */
    setenv("DOTNET_gcConcurrent", "0", 1);
    static char *fixed[] = {TITLE_ARGS};
    static char *args[64], extra[2048];
    int count = 0;
    for (; count < (int)(sizeof fixed / sizeof *fixed); ++count) args[count] = fixed[count];
    /* More arguments from data/args.txt, if there, separated by spaces or lines: for trying things without a new
     * build (the Godot title: "--" and then the game's own options). */
    char path[64];
    snprintf(path, sizeof path, "%s/args.txt", data_dir);
    FILE *file = fopen(path, "r");
    if (file) {
        const size_t size = fread(extra, 1, sizeof extra - 1, file);
        fclose(file);
        extra[size] = 0;
        for (char *word = strtok(extra, " \t\r\n"); word && count < 63; word = strtok(NULL, " \t\r\n")) {
            if (strncmp(word, "env:", 4) == 0 && strchr(word + 4, '=')) { /* env:NAME=value, a setting to try */
                fprintf(stderr, "title: environment %s\n", word + 4);
                putenv(word + 4);
                if (strncmp(word + 4, "PS5_TRACE=", 10) == 0) trace_all = 1, open_trace();
                continue;
            }
            fprintf(stderr, "title: extra argument %s\n", word);
            args[count++] = word;
        }
    }
    args[count] = NULL;
    const int status = __real_main(count, args);
#else
    fprintf(stderr, "title: starting the .NET runtime\n");

    static char name[] = "simtest", game[] = "/app0/i76", log[64], mission[] = "t01", seconds[] = "60";
    snprintf(log, sizeof log, "%s/simtest.log", data_dir);
    static char *args[] = {name, game, log, mission, seconds, NULL};
    const int status = __real_main(5, args);
#endif

    if (status == 0) fputs("title: closed normally\n", stderr);
    else fprintf(stderr, "title: main returned %d\n", status);
    usleep(500 * 1000);
    sceSystemServiceLoadExec("exit", NULL); /* returning from main would show an error screen */
    usleep(1500 * 1000);
    _exit(0);
}
