/* Emulated thread-local storage (a title has no ELF TLS) and C++ thread_local destructors, in one place.
 *
 * The console runs a thread's pthread key destructors once and in no set order. compiler-rt frees the variables from
 * its key, and libps5platform (the version linked here) runs thread_local destructors from another, so the .NET
 * runtime's "this thread ends" destructor could run on freed variables: it did not detach the thread and Thread.Join
 * waited for ever. Here one key owns both: the destructors run first, then the variables are freed. */
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static long milliseconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000;
}

typedef struct { /* the layout the compiler emits for each variable */
    size_t size, align;
    uintptr_t index; /* 0 until first use */
    void *initial;   /* NULL: starts as zeros */
} control;

typedef struct destructor {
    void (*call)(void *);
    void *object;
    struct destructor *next;
} destructor;

/* Every thread gets a stack for signal handlers, so that a fault that comes from running out of stack can still be
 * reported (without one the console ends the title without a word). */
#define SIGNAL_STACK (128 * 1024)

typedef struct {
    void *signal_stack; /* the one made here, if any */
    destructor *destructors; /* last registered first */
    size_t count;
    void *variable[];
} block;

static pthread_key_t key;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static uintptr_t variables;

/* Says nothing unless a thread's cleanup is slow: many threads writing to the log at once took seconds a line on the
 * console, and a line for each destructor made Godot's worker threads take 11 minutes to end. */
static void release(void *value) {
    const long begun = milliseconds();
    block *b = value;
    pthread_setspecific(key, b); /* the destructors read their variables */
    while (b->destructors) {
        destructor *const d = b->destructors;
        b->destructors = d->next;
        d->call(d->object);
        free(d);
        b = pthread_getspecific(key); /* it may have grown */
    }
    pthread_setspecific(key, NULL);
    if (b->signal_stack) {
        const stack_t off = {.ss_flags = SS_DISABLE, .ss_size = SIGNAL_STACK};
        sigaltstack(&off, NULL);
        free(b->signal_stack);
    }
    for (size_t i = 0; i < b->count; ++i) free(b->variable[i]);
    free(b);
    const long took = milliseconds() - begun;
    if (took >= 100) fprintf(stderr, "ps5tls: a thread's cleanup took %ld ms\n", took);
}

static void make_key(void) {
    if (pthread_key_create(&key, release) != 0) abort();
}

/* The calling thread's block, with room for at least `needed` variables. */
static block *own(size_t needed) {
    pthread_once(&once, make_key);
    block *b = pthread_getspecific(key);
    if (b && b->count >= needed) return b;
    const size_t had = b ? b->count : 0, count = (needed + 16) & ~(size_t)15;
    b = realloc(b, sizeof *b + count * sizeof(void *));
    if (!b) abort();
    if (!had) {
        b->destructors = NULL;
        b->signal_stack = NULL;
        stack_t current;
        if (sigaltstack(NULL, &current) == 0 && (current.ss_flags & SS_DISABLE)) {
            void *const memory = malloc(SIGNAL_STACK);
            const stack_t own_stack = {.ss_sp = memory, .ss_size = SIGNAL_STACK};
            if (memory && sigaltstack(&own_stack, NULL) == 0) b->signal_stack = memory;
            else free(memory);
        }
    }
    memset(b->variable + had, 0, (count - had) * sizeof(void *));
    b->count = count;
    pthread_setspecific(key, b);
    return b;
}

int __cxa_thread_atexit(void (*call)(void *), void *object, void *dso) {
    (void)dso;
    destructor *const d = malloc(sizeof *d);
    if (!d) return -1;
    block *const b = own(0);
    d->call = call, d->object = object, d->next = b->destructors;
    b->destructors = d;
    return 0;
}

void *__emutls_get_address(control *c) {
    uintptr_t index = __atomic_load_n(&c->index, __ATOMIC_ACQUIRE);
    if (!index) {
        pthread_mutex_lock(&mutex);
        index = c->index;
        if (!index) {
            index = ++variables;
            __atomic_store_n(&c->index, index, __ATOMIC_RELEASE);
        }
        pthread_mutex_unlock(&mutex);
    }
    block *const b = own(index);
    void **slot = &b->variable[index - 1];
    if (!*slot) {
        const size_t align = c->align > 16 ? c->align : 16;
        if (posix_memalign(slot, align, c->size) != 0) abort();
        if (c->initial) memcpy(*slot, c->initial, c->size);
        else memset(*slot, 0, c->size);
    }
    return *slot;
}
