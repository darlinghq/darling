# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the launcher refusal branch with a mocked process scan."""
import argparse
import pathlib
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("source", type=pathlib.Path)
parser.add_argument("--run", action="store_true", help="compile and run the generated harness")
args = parser.parse_args()
source = args.source.read_text()
relaunch_pos = source.index("relaunchUnderMuvm(argv);")
unset_nonroot_pos = source.index('unsetenv("DARLING_NONROOT");')
unset_rootless_pos = source.index('unsetenv("DARLING_ROOTLESS");')
select_prefix_pos = source.index("darlingSelectPrefix(")
if not (relaunch_pos < unset_nonroot_pos < select_prefix_pos and relaunch_pos < unset_rootless_pos < select_prefix_pos):
    raise SystemExit("DARLING_NONROOT/DARLING_ROOTLESS must remain set across relaunchUnderMuvm and be unset before darlingSelectPrefix")
start = source.index("\t// If prefix's init is not running, start it up")
end = source.index("\n\t// A container belongs to the mode that started it", start)
branch = source[start:end]
for required in (
    "if (pidInit == 0)",
    "launcherFindPrefixServer(",
    "unlink(socketPath)",
    "setupWorkdir()",
    "spawnInitProcess()",
    "putInitPid(pidInit)",
):
    if required not in branch:
        raise SystemExit("unsupported launcher source shape: " + required)

header = r"""
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>
#define INSTALL_PREFIX "/opt/darling"
#define SHELLSPAWN_SOCKPATH "/var/run/shellspawn.sock"
static const char *prefix = "/synthetic-prefix";
static const char *g_serverPath = INSTALL_PREFIX "/bin/darlingserver";
static const char *g_mldrPath = INSTALL_PREFIX "/libexec/darling/usr/libexec/darling/mldr";
static uid_t g_originalUid = 1000;
static int scan_result;
static pid_t detected_server;
static int unlinks, setups, spawns, pid_writes;
int launcherFindPrefixServer(const char *proc, const char *p, uid_t uid,
    const char *exe, pid_t *server) {
    (void)proc; (void)p; (void)uid; (void)exe;
    *server = detected_server;
    return scan_result;
}
static int orphan_result;
int launcherFindOrphanedInit(const char *proc, const char *p, uid_t uid,
    const char *mldr, pid_t *init) {
    (void)proc; (void)p; (void)uid; (void)mldr;
    *init = 8003;
    return orphan_result;
}
enum { LAUNCHER_MODE_NONROOT = 1 };
static int g_mode;
static int count_result;
static pid_t count_server;
static int countOrphans(pid_t *server) { *server = count_server; return count_result; }
static void useInvokingIds(void) {}
static void restoreRootIds(void) {}
static bool g_prefixWasUsed;
static bool launcherPrefixWasUsed(const char *p) { (void)p; return false; }
static int answers_result;
static bool launcherPrefixSocketAnswers(const char *p, const char *suffix, unsigned int ms) {
    (void)p; (void)suffix; (void)ms;
    return answers_result != 0;
}
int unlink(const char *path) { (void)path; ++unlinks; return 0; }
static void setupWorkdir(void) { ++setups; }
static pid_t spawnInitProcess(void) { ++spawns; return 8002; }
static void putInitPid(pid_t pid) { (void)pid; ++pid_writes; }
#include <errno.h>
#include <stdlib.h>
#include <string.h>
enum launcher_socket_wait { LAUNCHER_SOCKET_READY, LAUNCHER_SOCKET_SERVER_EXITED, LAUNCHER_SOCKET_TIMED_OUT, LAUNCHER_SOCKET_WAIT_FAILED };
static enum launcher_socket_wait wait_result;
static enum launcher_socket_wait launcherWaitForServerSocket(const char *path, pid_t server, unsigned int ms, int *status) {
    (void)path; (void)server; (void)ms; *status = 0;
    if (wait_result == LAUNCHER_SOCKET_WAIT_FAILED) errno = ECHILD;
    return wait_result;
}
static int server_exit_reports;
static void reportServerExit(const char *when, int status) { (void)when; (void)status; ++server_exit_reports; }
static int g_startupPipe = -1;
static int launchd_exited;
static bool reportLaunchdExit(void) {
    if (launchd_exited) fputs("launchd was killed\n", stderr);
    return launchd_exited;
}
static int startLock;
static int prefixLock;
static void unlockContainerStart(int fd) { (void)fd; }
static int startup(pid_t pidInit) {
"""
tail = r"""
    return 0;
}
static int check(const char *label, int scan, pid_t live, int expected_rc, int expected_mutations) {
    orphan_result = 0;
    scan_result = scan; detected_server = live;
    unlinks = setups = spawns = pid_writes = 0;
    int rc = startup(0);
    int mutations = unlinks + setups + spawns + pid_writes;
    int passed = rc == expected_rc && mutations == expected_mutations;
    printf("%s %s rc=%d unlink=%d setup=%d spawn=%d pidwrite=%d\n",
        passed ? "PASS" : "FAIL", label, rc, unlinks, setups, spawns, pid_writes);
    return !passed;
}
// How startup() ends after the socket wait: rc 1 and a message for every outcome but READY.
static int check_wait(const char *label, enum launcher_socket_wait result, int expected_reports, const char *message) {
    char *text = NULL;
    size_t length = 0;
    FILE *saved = stderr;
    orphan_result = 0; scan_result = 0; detected_server = 0;
    wait_result = result; server_exit_reports = 0;
    stderr = open_memstream(&text, &length);
    int rc = startup(0);
    fclose(stderr);
    stderr = saved;
    int passed = rc == (message ? 1 : 0) && server_exit_reports == expected_reports
        && (message ? strstr(text, message) != NULL : length == 0);
    printf("%s %s rc=%d reports=%d stderr=%s", passed ? "PASS" : "FAIL", label, rc, server_exit_reports, length ? text : "(none)\n");
    free(text);
    wait_result = LAUNCHER_SOCKET_READY;
    return !passed;
}
// A container that answers on the prefix's socket is not in this process's PID namespace (a Flatpak
// application sandbox gives every run one of its own): nothing of the prefix is touched, and the
// launcher says it is using it.
static int check_elsewhere(void) {
    char *text = NULL;
    size_t length = 0;
    FILE *saved = stderr;
    unlinks = setups = spawns = pid_writes = 0;
    orphan_result = 0; scan_result = 0; detected_server = 0; count_result = 0; count_server = 0;
    answers_result = 1;
    stderr = open_memstream(&text, &length);
    int rc = startup(0);
    fclose(stderr);
    stderr = saved;
    answers_result = 0;
    int mutations = unlinks + setups + spawns + pid_writes;
    int passed = rc == 0 && mutations == 0 && strstr(text, "outside this process's PID namespace") != NULL;
    printf("%s container-elsewhere rc=%d mutations=%d stderr=%s",
        passed ? "PASS" : "FAIL", rc, mutations, length ? text : "(none)\n");
    free(text);
    return !passed;
}
int main(void) {
    int failed = 0;
    failed += check("missing-or-invalid-pidfile/live-server", 1, 8001, 1, 0);
    failed += check("inspection-error", -1, 0, 1, 0);
    failed += check("verified-no-server", 0, 0, 0, 4);
    // a container whose darlingserver exited must not be started over
    int expected_rc = 1;
    scan_result = 0; detected_server = 0; orphan_result = 1;
    unlinks = setups = spawns = pid_writes = 0;
    int rc = startup(0);
    int mutations = unlinks + setups + spawns + pid_writes;
    printf("%s orphaned-container rc=%d mutations=%d\n",
        rc == expected_rc && mutations == 0 ? "PASS" : "FAIL", rc, mutations);
    failed += !(rc == expected_rc && mutations == 0);
    // non-root: leftovers of a dead darlingserver, a server without .init.pid, or no way to tell
    g_mode = LAUNCHER_MODE_NONROOT;
    count_result = 2;
    failed += check("nonroot-leftovers", 0, 0, 1, 0);
    count_result = 0; count_server = 8004;
    failed += check("nonroot-server", 0, 0, 1, 0);
    count_result = -1; count_server = 0;
    failed += check("nonroot-inspection-error", 0, 0, 1, 0);
    count_result = 0;
    failed += check("nonroot-nothing-left", 0, 0, 0, 4);
    failed += check_elsewhere();
    g_mode = 0;
    failed += check_wait("server-exited-before-socket", LAUNCHER_SOCKET_SERVER_EXITED, 1, "darling shutdown");
    // darlingserver stopped because launchd did: only launchd is named
    launchd_exited = 1;
    failed += check_wait("launchd-exited", LAUNCHER_SOCKET_SERVER_EXITED, 0, "launchd was killed");
    launchd_exited = 0;
    failed += check_wait("socket-timed-out", LAUNCHER_SOCKET_TIMED_OUT, 0, "Timed out waiting for shellspawn");
    failed += check_wait("server-wait-failed", LAUNCHER_SOCKET_WAIT_FAILED, 0, "Cannot wait for darlingserver");
    failed += check_wait("socket-ready", LAUNCHER_SOCKET_READY, 0, NULL);
    return failed ? 1 : 0;
}
"""
code = header + branch + tail
with tempfile.TemporaryDirectory(prefix="darling-missing-init-") as tmp:
    generated = pathlib.Path(tmp) / "missing-init-generated.c"
    binary = pathlib.Path(tmp) / "missing-init-test"
    generated.write_text(code)
    if args.run:
        subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", str(generated), "-o", str(binary)], check=True)
        raise SystemExit(subprocess.run([str(binary)]).returncode)
