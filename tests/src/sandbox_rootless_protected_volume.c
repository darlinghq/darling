#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#define EXPECT(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); return 1; } } while (0)

// Guest test: libSystem (through libsystem_sandbox) exports rootless_protected_volume, which Disk Utility
// imports. Darling has no source for its prototype or its meaning, so a call aborts instead of answering.
int main(void) {
    int (*protected_volume)(const char *) = dlsym(RTLD_DEFAULT, "rootless_protected_volume");
    EXPECT(protected_volume != NULL, "rootless_protected_volume is exported");

    fflush(stdout);
    pid_t pid = fork();
    EXPECT(pid >= 0, "fork");
    if (pid == 0) {
        protected_volume("/");
        _exit(0);
    }
    int status = 0;
    EXPECT(waitpid(pid, &status, 0) == pid, "waitpid");
    EXPECT(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT, "a call aborts");
    printf("PASS: rootless_protected_volume fails loudly\n");
    return 0;
}
