/* Computer check of ps5/ps5_paths.c (clang tests/paths_test.c ps5/ps5_paths.c). */
#include <stdio.h>
#include <string.h>
char *__wrap_realpath(const char *path, char *resolved);
int main(void) {
    const char *cases[][2] = {{"/tmp", "/tmp"}, {"/usr/./lib/../bin/", "/usr/bin"}, {"/..", "/"}, {"//usr//bin", "/usr/bin"},
                              {"/no/such/thing", NULL}};
    int bad = 0;
    for (int i = 0; i < 5; ++i) {
        char out[1024];
        const char *got = __wrap_realpath(cases[i][0], out);
        if (cases[i][1] ? !got || strcmp(got, cases[i][1]) : got != NULL) ++bad, printf("%s -> %s\n", cases[i][0], got ? got : "NULL");
    }
    printf("wrong %d\n", bad);
    return bad;
}
