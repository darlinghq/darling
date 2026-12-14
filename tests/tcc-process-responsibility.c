/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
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
    if (!set_responsible)
        return 2;

    int alive[2];
    if (pipe(alive) != 0)
        return 2;
    pid_t child = fork();
    if (child == 0) {
        close(alive[1]);
        char byte;
        (void) read(alive[0], &byte, 1);
        _exit(0);
    }

    close(alive[0]);
    if (child < 0) {
        close(alive[1]);
        return 2;
    }

    bool denied = !set_responsible(child, getpid());
    close(alive[1]);
    waitpid(child, NULL, 0);
    puts(denied ? "PASS: unentitled parent cannot set responsibility" :
                  "FAIL: unentitled parent gained process responsibility");
    return denied ? 0 : 1;
}
