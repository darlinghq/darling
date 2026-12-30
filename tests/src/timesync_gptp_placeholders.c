/*
 * TimeSync private placeholder exports and fail-loud abort test.
 */
#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *const kFuncs[] = {
    "TimeSyncAddgPTPServices",
    "TimeSyncClockAddAWDLPort",
    "TimeSyncClockAddUDPv4EndToEndPort",
    "TimeSyncClockAddUDPv6EndToEndPort",
    "TimeSyncClockCreateWithClockIdentifer",
    "TimeSyncClockDispose",
    "TimeSyncClockGetClockRateAndAnchors",
    "TimeSyncClockGetgPTPGrandmasterIdentity",
    "TimeSyncClockRemoveAWDLPort",
    "TimeSyncClockRemoveUDPv4EndToEndPort",
    "TimeSyncClockRemoveUDPv6EndToEndPort",
    "TimeSyncClockSetLockStateChangeCallback",
    "TimeSyncClockSetMasterChangeCallback",
    "TimeSyncClockSetgPTPGrandmasterAndPortChangeCallback",
    "TimeSyncClockSetgPTPGrandmasterChangeCallback",
    "TimeSyncClockSetgPTPLocalPortChangeCallback",
};

static int expect_fail_loud(void *h, const char *name) {
    typedef void (*fn_t)(void);
    fn_t fn = (fn_t)dlsym(h, name);
    if (!fn) {
        fprintf(stderr, "missing %s\n", name);
        return 1;
    }
    int pfd[2];
    if (pipe(pfd) != 0) {
        perror("pipe");
        return 2;
    }
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        return 3;
    }
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], STDERR_FILENO);
        close(pfd[1]);
        fn();
        _exit(0);
    }
    close(pfd[1]);
    char buf[512];
    ssize_t nread = read(pfd[0], buf, sizeof(buf) - 1);
    close(pfd[0]);
    buf[nread > 0 ? nread : 0] = '\0';
    int st = 0;
    if (waitpid(pid, &st, 0) != pid) {
        perror("waitpid");
        return 4;
    }
    if (!WIFSIGNALED(st) || WTERMSIG(st) != SIGABRT) {
        fprintf(stderr, "%s: expected SIGABRT, got status=0x%x\n", name, st);
        return 5;
    }
    if (!strstr(buf, name)) {
        fprintf(stderr, "%s: stderr did not mention symbol: '%s'\n", name, buf);
        return 6;
    }
    return 0;
}

int main(void) {
    void *h = dlopen("/System/Library/PrivateFrameworks/TimeSync.framework/TimeSync", RTLD_NOW);
    if (!h) {
        fprintf(stderr, "dlopen TimeSync failed: %s\n", dlerror());
        return 1;
    }
    uint64_t (*identifier)(void) = (uint64_t (*)(void))dlsym(h, "TimeSyncSystemDomainClockIdentifier");
    if (!identifier) {
        fprintf(stderr, "missing TimeSyncSystemDomainClockIdentifier\n");
        return 2;
    }
    if (identifier() != 0)
        return 6;
    size_t n = sizeof(kFuncs) / sizeof(kFuncs[0]);
    for (size_t i = 0; i < n; ++i) {
        if (!dlsym(h, kFuncs[i])) {
            fprintf(stderr, "missing %s\n", kFuncs[i]);
            return 3;
        }
    }
    if (expect_fail_loud(h, "TimeSyncAddgPTPServices") != 0) return 4;
    if (expect_fail_loud(h, "TimeSyncClockCreateWithClockIdentifer") != 0) return 5;
    printf("PASS timesync_gptp_placeholders (%zu funcs + the clock identifier)\n", n);
    return 0;
}
