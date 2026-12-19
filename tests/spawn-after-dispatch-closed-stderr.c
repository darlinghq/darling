// Copyright (C) 2026 Lubos Dolezel
// Regression test for the internal descriptors of libdispatch and libkqueue (darling-libdispatch, darling-libkqueue):
// a process started with POSIX_SPAWN_CLOEXEC_DEFAULT and actions for 0 and 1 only (as a build service is) uses libdispatch and then spawns a tool
// with actions on 1 and 2; what is descriptor 2 at that point, and does the second spawn work?
#include <dispatch/dispatch.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
static void second(void)
{
    // use libdispatch the way a service does
    dispatch_semaphore_t s = dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_global_queue(0, 0), ^{ dispatch_semaphore_signal(s); });
    dispatch_semaphore_wait(s, DISPATCH_TIME_FOREVER);
    dispatch_source_t t = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(0, 0));
    dispatch_source_set_timer(t, dispatch_time(DISPATCH_TIME_NOW, 1000), 1000000000, 0);
    dispatch_source_set_event_handler(t, ^{});
    dispatch_resume(t);
    char line[200];
    int n = snprintf(line, sizeof line, "service: fd0=%d fd1=%d fd2=%d fd3=%d fd4=%d\n", fcntl(0, F_GETFD), fcntl(1, F_GETFD), fcntl(2, F_GETFD), fcntl(3, F_GETFD), fcntl(4, F_GETFD));
    write(1, line, n);
    int op[2], ep[2]; pipe(op); pipe(ep);
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addclose(&fa, 1);
    posix_spawn_file_actions_adddup2(&fa, op[1], 1);
    posix_spawn_file_actions_addclose(&fa, 2);
    posix_spawn_file_actions_adddup2(&fa, ep[1], 2);
    posix_spawnattr_t attr; posix_spawnattr_init(&attr); posix_spawnattr_setflags(&attr, 0x400e);
    pid_t pid; char *argv[] = {"true", NULL};
    int rc = posix_spawn(&pid, "/usr/bin/true", &fa, &attr, argv, environ);
    int status = -1; if (rc == 0) waitpid(pid, &status, 0);
    n = snprintf(line, sizeof line, "service: second posix_spawn=%d (%s) status=%d\n", rc, rc ? strerror(rc) : "ok", status);
    write(1, line, n);
    _exit(rc == 0 && status == 0 ? 0 : 1);
}
int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "service")) { second(); return 1; }
    int inp[2], outp[2]; pipe(inp); pipe(outp);
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addclose(&fa, 0);
    posix_spawn_file_actions_adddup2(&fa, inp[0], 0);
    posix_spawn_file_actions_addclose(&fa, 1);
    posix_spawn_file_actions_adddup2(&fa, outp[1], 1);
    posix_spawnattr_t attr; posix_spawnattr_init(&attr); posix_spawnattr_setflags(&attr, 0x400e);
    pid_t pid; char *args[] = {argv[0], "service", NULL};
    int rc = posix_spawn(&pid, argv[0], &fa, &attr, args, environ);
    printf("first posix_spawn=%d\n", rc);
    close(outp[1]);
    char buf[400]; ssize_t n;
    while ((n = read(outp[0], buf, sizeof buf - 1)) > 0) { buf[n] = 0; fputs(buf, stdout); }
    int status = -1;
    waitpid(pid, &status, 0);
    printf(WIFEXITED(status) && WEXITSTATUS(status) == 0 ? "PASS: spawn-after-dispatch-closed-stderr\n" : "FAIL: the service could not spawn a tool\n");
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}
