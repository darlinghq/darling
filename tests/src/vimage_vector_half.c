// CFLAGS: -Wall -Wextra -Werror -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// The half-float vector functions Xcode imports are there, and a call aborts. Darling only.
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    static const char *const names[] = {
        "vImageDecodeVectorHalf",
        "vImageEncodeVectorHalf",
    };
    int failures = 0;
    void *image = dlopen("/System/Library/Frameworks/Accelerate.framework/Accelerate", RTLD_NOW);
    if (!image) {
        printf("FAIL %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        void (*function)(void) = (void (*)(void)) dlsym(image, names[i]);
        if (!function) {
            printf("FAIL %s is missing\n", names[i]);
            failures++;
            continue;
        }
        fflush(stdout);
        pid_t child = fork();
        if (child == 0) {
            function();
            _exit(0);
        }
        int status = 0;
        if (child < 0 || waitpid(child, &status, 0) != child || !WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
            printf("FAIL %s does not abort\n", names[i]);
            failures++;
        }
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
