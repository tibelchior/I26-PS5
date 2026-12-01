/* Computer check of ps5/ps5_emutls.c: thread_local destructors must run, and see the thread's variables intact.
 *   clang -femulated-tls tests/emutls_test.c ps5/ps5_emutls.c -lpthread     (prints destructors 2000, wrong 0) */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static __thread int value = 7;
static __thread _Alignas(64) char big[100];
int __cxa_thread_atexit(void (*call)(void *), void *object, void *dso);
static int seen, wrong;

static void at_exit_of_thread(void *p) {
    if (value != 42 || big[99] != 5) ++wrong;
    ++seen;
    if (p) __cxa_thread_atexit(at_exit_of_thread, NULL, NULL); /* registering from a destructor */
}

static void *body(void *unused) {
    (void)unused;
    if (value != 7 || big[0] != 0 || ((uintptr_t)big & 63)) ++wrong;
    value = 42, big[99] = 5;
    __cxa_thread_atexit(at_exit_of_thread, &seen, NULL);
    return NULL;
}

static void *first(void *unused) {
    value = 1;
    return unused;
}

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, first, NULL), pthread_join(t, NULL);
    for (int i = 0; i < 1000; ++i) pthread_create(&t, NULL, body, NULL), pthread_join(t, NULL);
    printf("destructors %d, wrong values %d\n", seen, wrong);
    return seen != 2000 || wrong != 0;
}
