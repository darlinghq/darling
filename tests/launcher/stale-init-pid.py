# Copyright (C) 2026 Tim Besard
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check which pid files findInitProcess() accepts as this prefix's darlingserver, and which it
removes as stale: a live server started for this prefix is taken; one that exited but was not
reaped (a zombie), and one that serves another directory (what a prefix copied while its container
ran carries) are not. The function is compiled from darling.c against a temporary prefix; the
servers are fake darlingservers, so their command line and comm name are the ones the launcher
examines."""
import argparse
import pathlib
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("startup", type=pathlib.Path, help="src/startup")
args = parser.parse_args()
source = (args.startup / "darling.c").read_text()
start = source.index("static pid_t findInitProcess(void)\n{")
end = source.index("\n}\n", start) + 3
function = source[start:end]

header = r"""
#include <alloca.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "launcher-server.h"
static char prefix[4096];
static uid_t g_originalUid = 0, g_originalGid = 0;
"""
server_source = r"""
#include <stdlib.h>
#include <unistd.h>
int main(int argc, char **argv) {
    /* argv[0] is "darlingserver" (the file name), argv[1] the prefix it serves,
       argv[2] the pipe that tells the test it is up. */
    if (argc > 2) {
        ssize_t written = write(atoi(argv[2]), "x", 1);
        (void) written;
    }
    for (;;)
        pause();
    return 0;
}
"""

tail = r"""
static char pidPath[4300];
static char serverPath[4300];
static char otherPrefix[4300];
static char linkedPrefix[4300];

static void writePid(pid_t pid) {
    FILE *f = fopen(pidPath, "w");
    fprintf(f, "%d\n", (int)pid);
    fclose(f);
}

/* Starts a fake darlingserver serving forPrefix. It is a separate program, so
   its command line and comm name are the ones a real server has. */
static pid_t spawnServer(const char *forPrefix) {
    int p[2];
    char fd[16];
    if (pipe(p) != 0)
        return -1;
    snprintf(fd, sizeof(fd), "%d", p[1]);
    pid_t pid = fork();
    if (pid == 0) {
        char *argv[] = { (char *)"darlingserver", (char *)forPrefix, fd, NULL };
        close(p[0]);
        execv(serverPath, argv);
        _exit(1);
    }
    close(p[1]);
    if (pid < 0) {
        close(p[0]);
        return -1;
    }
    char byte;
    if (read(p[0], &byte, 1) != 1) {
        close(p[0]);
        return -1;
    }
    close(p[0]);
    return pid;
}

int main(int argc, char **argv) {
    int failed = 0;
    siginfo_t info;
    if (argc < 5)
        return 1;
    snprintf(prefix, sizeof(prefix), "%s", argv[1]);
    snprintf(serverPath, sizeof(serverPath), "%s", argv[2]);
    snprintf(otherPrefix, sizeof(otherPrefix), "%s", argv[3]);
    snprintf(linkedPrefix, sizeof(linkedPrefix), "%s", argv[4]);
    snprintf(pidPath, sizeof(pidPath), "%s/.init.pid", prefix);

    pid_t server = spawnServer(prefix);
    if (server < 0) {
        printf("FAIL cannot start the fake server\n");
        return 1;
    }
    writePid(server);
    pid_t found = findInitProcess();
    bool kept = access(pidPath, F_OK) == 0;
    printf("%s running server: found=%d pidfile=%d\n", found == server && kept ? "PASS" : "FAIL", (int)found, kept);
    failed += !(found == server && kept);

    if (kill(server, SIGKILL) != 0 || waitid(P_PID, server, &info, WEXITED | WNOWAIT) != 0) {
        printf("FAIL cannot make the server a zombie\n");
        return 1;
    }
    found = findInitProcess();
    kept = access(pidPath, F_OK) == 0;
    printf("%s zombie server: found=%d pidfile=%d\n", found == 0 && !kept ? "PASS" : "FAIL", (int)found, kept);
    failed += !(found == 0 && !kept);
    waitpid(server, NULL, 0);

    /* A prefix copied while its container ran: the pid file is the original's,
       so it names a live server, but one started for another directory. */
    pid_t other = spawnServer(otherPrefix);
    if (other < 0) {
        printf("FAIL cannot start the server of the other prefix\n");
        return 1;
    }
    writePid(other);
    found = findInitProcess();
    kept = access(pidPath, F_OK) == 0;
    printf("%s server of another prefix: found=%d pidfile=%d\n", found == 0 && !kept ? "PASS" : "FAIL", (int)found, kept);
    failed += !(found == 0 && !kept);
    if (kill(other, 0) != 0) {
        printf("FAIL the other prefix's server was not left running\n");
        failed++;
    }
    kill(other, SIGKILL);
    waitpid(other, NULL, 0);

    /* The same directory under another spelling is still this prefix. */
    pid_t linked = spawnServer(linkedPrefix);
    if (linked < 0) {
        printf("FAIL cannot start the server of the linked prefix\n");
        return 1;
    }
    writePid(linked);
    found = findInitProcess();
    kept = access(pidPath, F_OK) == 0;
    printf("%s server reached through a link: found=%d pidfile=%d\n", found == linked && kept ? "PASS" : "FAIL", (int)found, kept);
    failed += !(found == linked && kept);
    kill(linked, SIGKILL);
    waitpid(linked, NULL, 0);

    return failed ? 1 : 0;
}
"""

with tempfile.TemporaryDirectory(prefix="darling-stale-init-pid-") as tmp:
    generated = pathlib.Path(tmp) / "stale-init-pid.c"
    binary = pathlib.Path(tmp) / "stale-init-pid"
    server = pathlib.Path(tmp) / "darlingserver"
    fake = pathlib.Path(tmp) / "fake-server.c"
    prefix = pathlib.Path(tmp) / "prefix"
    other = pathlib.Path(tmp) / "prefix-copied"
    linked = pathlib.Path(tmp) / "prefix-link"
    prefix.mkdir()
    other.mkdir()
    linked.symlink_to(prefix)
    fake.write_text(server_source)
    generated.write_text(header + function + tail)
    subprocess.run(["cc", "-std=gnu11", "-Wall", "-Werror", "-D_GNU_SOURCE", str(fake), "-o", str(server)], check=True)
    subprocess.run(["cc", "-std=gnu11", "-Wall", "-Werror", "-D_GNU_SOURCE", "-I", str(args.startup), str(generated),
                    str(args.startup / "launcher-server.c"), "-o", str(binary)], check=True)
    raise SystemExit(subprocess.run([str(binary), str(prefix), str(server), str(other), str(linked)]).returncode)
