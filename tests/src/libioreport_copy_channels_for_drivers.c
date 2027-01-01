// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Darling-only placeholder test: asserts Darling's fail-loud diagnostic and
// SIGABRT for the undocumented private IOReportCopyChannelsForDrivers export.

#include <dlfcn.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int check_fail_loud(void *handle, const char *name) {
    void (*fn)(void) = (void (*)(void))dlsym(handle, name);
    if (!fn) {
        fprintf(stderr, "FAIL: missing symbol %s\n", name);
        return 1;
    }
    int pfd[2];
    if (pipe(pfd) != 0) {
        perror("pipe");
        return 1;
    }
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        return 1;
    }
    if (pid == 0) {
        close(pfd[0]);
        if (pfd[1] != STDERR_FILENO) {
            if (dup2(pfd[1], STDERR_FILENO) < 0)
                _exit(127);
            close(pfd[1]);
        }
        fn();
        _exit(0);
    }
    close(pfd[1]);
    char buf[4096];
    size_t used = 0;
    for (;;) {
        ssize_t n = read(pfd[0], buf + used, sizeof(buf) - 1 - used);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            perror("read");
            close(pfd[0]);
            return 1;
        }
        if (n == 0)
            break;
        used += (size_t)n;
        if (used >= sizeof(buf) - 1) {
            char discard[256];
            for (;;) {
                ssize_t d = read(pfd[0], discard, sizeof(discard));
                if (d < 0 && errno == EINTR)
                    continue;
                if (d <= 0)
                    break;
            }
            break;
        }
    }
    buf[used] = '\0';
    close(pfd[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        perror("waitpid");
        return 1;
    }
    if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
        fprintf(stderr, "FAIL: %s did not abort with SIGABRT (status=0x%x)\n", name, status);
        return 1;
    }
    if (!strstr(buf, name)) {
        fprintf(stderr, "FAIL: %s stderr missing symbol name: %s\n", name, buf);
        return 1;
    }
    return 0;
}

int main(void) {
    void *h = dlopen("/usr/lib/libIOReport.dylib", RTLD_NOW);
    if (!h) {
        fprintf(stderr, "FAIL: dlopen libIOReport: %s\n", dlerror());
        return 1;
    }
    if (check_fail_loud(h, "IOReportCopyChannelsForDrivers") != 0)
        return 1;
    puts("PASS: libioreport_copy_channels_for_drivers");
    return 0;
}
