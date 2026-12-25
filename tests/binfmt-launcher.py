#!/usr/bin/env python3
# Copyright (C) 2026 Darling Developers
"""Test the guest environment the launcher builds (setupShellspawnEnv in src/startup/darling.c).

Usage: binfmt-launcher.py <darling.c> [--run]

The function is extracted and compiled against mocks so that the test observes the SHELLSPAWN_SETENV
commands without starting a container. In particular, the binfmt guest marker must be set by the
launcher itself and must never be copied from the invoking user's environment, and DARLING_CLEAN_ENV
must make the command start from a clean environment. The filters are the ones in launcher-env.c.
"""
import argparse
import pathlib
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("source", type=pathlib.Path)
parser.add_argument("--run", action="store_true", help="compile and run the generated harness")
args = parser.parse_args()

source = args.source.read_text()
try:
    start = source.index("void setupShellspawnEnv(int sockfd)")
    end = source.index("\nvoid setupWorkingDir(int sockfd)", start)
except ValueError:
    raise SystemExit("unsupported launcher source shape")
function = source[start:end]

header = r"""
#include "launcher-env.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SHELLSPAWN_SETENV 2
#define SHELLSPAWN_CLEARENV 8
static const char* recorded[64];
static int recorded_count;
static int clears, cleared_after;
static char* prefix = "/prefix";
static char g_loginName[256] = "user";
static char* test_environ[] = {
    "__darling_binfmt_guest=evil",
    "__darling_binfmt_launch=1",
    "KEEP=1",
    "TERM=xterm",
    "LD_PRELOAD=/x",
    "DARLING_CLEAN_ENV=0",
    NULL
};
char** environ = test_environ;
static __attribute__((unused)) char* test_getenv(const char* name)
{
    for (char** e = environ; *e != NULL; e++)
        if (launcherEnvEntryIs(*e, name))
            return strchr(*e, '=') + 1;
    return NULL;
}
#define getenv test_getenv
bool launcherSettingEnabled(const char* value) { return value != NULL && value[0] == '1'; }
void pushShellspawnCommand(int sockfd, int command, const char* argument)
{
    (void)sockfd;
    if (command == SHELLSPAWN_CLEARENV) {
        clears++;
        cleared_after = recorded_count;
    }
    if (command == SHELLSPAWN_SETENV && recorded_count < 64)
        recorded[recorded_count++] = argument;
}
bool lookUpLoginName(void) { return true; }
"""
tail = r"""
static int pushed(const char* entry)
{
    int n = 0;
    for (int i = 0; i < recorded_count; i++)
        n += strcmp(recorded[i], entry) == 0;
    return n;
}

int main(void)
{
    int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

    setupShellspawnEnv(0);
    CHECK(pushed("__darling_binfmt_guest=1") == 1);
    CHECK(pushed("__darling_binfmt_guest=evil") == 0);
    CHECK(pushed("__darling_binfmt_launch=1") == 0);
    CHECK(pushed("LD_PRELOAD=/x") == 0);
    CHECK(pushed("KEEP=1") == 1);
    CHECK(pushed("TERM=xterm") == 1);
    CHECK(clears == 0);

    test_environ[5] = "DARLING_CLEAN_ENV=1";
    recorded_count = 0;
    setupShellspawnEnv(0);
    CHECK(clears == 1);
    CHECK(cleared_after == 0);
    CHECK(pushed("__darling_binfmt_guest=1") == 1);
    CHECK(pushed("TERM=xterm") == 1);
    CHECK(pushed("KEEP=1") == 0);
    CHECK(pushed("LD_PRELOAD=/x") == 0);

    if (failures != 0)
        return 1;
    puts("PASS: the guest environment the launcher builds");
    return 0;
}
"""
code = header + function + tail
with tempfile.TemporaryDirectory(prefix="darling-binfmt-launcher-") as tmp:
    generated = pathlib.Path(tmp) / "binfmt-launcher-generated.c"
    binary = pathlib.Path(tmp) / "binfmt-launcher-test"
    generated.write_text(code)
    if args.run:
        startup = args.source.parent.resolve()
        subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-I", str(startup), str(generated),
                        str(startup / "launcher-env.c"), "-o", str(binary)], check=True)
        raise SystemExit(subprocess.run([str(binary)]).returncode)
    print(generated.read_text())
