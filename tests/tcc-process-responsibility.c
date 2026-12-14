/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    alarm(10);
    void *tcc = dlopen("/System/Library/PrivateFrameworks/TCC.framework/Versions/A/TCC",
                       RTLD_LOCAL | RTLD_LAZY);
    bool (*set_responsible)(pid_t, pid_t) =
        tcc ? dlsym(tcc, "TCCAccessSetPidResponsibleForPid") : NULL;
    if (!set_responsible) {
        fprintf(stderr, "Cannot load TCC responsibility setter: %s\n", dlerror());
        return 2;
    }
    void *kernel = dlopen("/usr/lib/system/libsystem_kernel.dylib", RTLD_LOCAL | RTLD_LAZY);
    int (*get_responsible)(pid_t, pid_t *) =
        kernel ? dlsym(kernel, "__darling_get_process_responsibility") : NULL;
    int (*set_responsible_rpc)(pid_t, pid_t) =
        kernel ? dlsym(kernel, "__darling_set_process_responsibility") : NULL;
    if (!get_responsible || !set_responsible_rpc) {
        fprintf(stderr, "Cannot load responsibility RPC: %s\n", dlerror());
        return 2;
    }

    int release_child[2];
    int child_ready[2];
    if (pipe(release_child) != 0 || pipe(child_ready) != 0)
        return 2;
    pid_t child = fork();
    if (child == 0) {
        close(release_child[1]);
        close(child_ready[0]);
        char byte = 0;
        if (write(child_ready[1], &byte, 1) != 1)
            _exit(2);
        (void) read(release_child[0], &byte, 1);
        _exit(0);
    }

    close(release_child[0]);
    close(child_ready[1]);
    if (child < 0)
        return 2;

    char byte;
    pid_t responsible = 0;
    bool passed = read(child_ready[0], &byte, 1) == 1 &&
                  get_responsible(child, &responsible) == 0 && responsible == child &&
                  !set_responsible(child, getpid()) &&
                  set_responsible_rpc(child, getpid()) == EPERM &&
                  get_responsible(child, &responsible) == 0 && responsible == child &&
                  get_responsible(0, &responsible) == EINVAL;
    close(child_ready[0]);
    close(release_child[1]);
    waitpid(child, NULL, 0);
    puts(passed ? "PASS: untrusted caller cannot change the child's responsibility" :
                  "FAIL: process responsibility checks did not match expectations");
    return passed ? 0 : 1;
}
