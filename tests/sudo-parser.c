/*
 * This file is part of Darling.
 * Copyright (C) 2026 Adam Burdett
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Host-side checks for the parser boundary: independent requests, unchanged
 * arguments, and no environment, identity, lookup, or execution side effects.
 * The CLI contract is exercised separately by sudo-cli.sh (issue #1388).
 *
 * Run from the source root:
 *   cc -std=c99 -Wall -Wextra -Werror tests/sudo-parser.c -o /tmp/sudo-parser
 *   /tmp/sudo-parser
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int execution_calls;

static int unexpected_effect(void)
{
	execution_calls++;
	errno = EIO;
	return -1;
}

static int test_setuid(uid_t uid)
{
	(void)uid;
	return unexpected_effect();
}

static int test_setgid(gid_t gid)
{
	(void)gid;
	return unexpected_effect();
}

static int test_setenv(const char *name, const char *value, int overwrite)
{
	(void)name; (void)value; (void)overwrite;
	return unexpected_effect();
}

static int test_access(const char *path, int mode)
{
	(void)path; (void)mode;
	return unexpected_effect();
}

static int test_execvP(const char *file, const char *path, char *const argv[])
{
	(void)file; (void)path; (void)argv;
	return unexpected_effect();
}

#define main sudo_main
#define setuid test_setuid
#define setgid test_setgid
#define setenv test_setenv
#define access test_access
#define execvP test_execvP
#include "../src/tools/sudo.c"
#undef main
#undef setuid
#undef setgid
#undef setenv
#undef access
#undef execvP

static int checks, failures;

static void check(int ok, const char *name)
{
	checks++;
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	if (!ok)
		failures++;
}

int main(void)
{
	char first_env[] = "DARLING_SUDO_TEST=one";
	char second_env[] = "DARLING_SUDO_TEST=two";
	char *first_argv[] = {"sudo", "-l", "-u", "123", first_env, "-g", "456",
		second_env, "/bin/echo", "-u", "7", "literal=value", NULL};
	char *original_argv[13];
	char *first_assignments[12];
	struct sudo_command first;
	int status;

	memcpy(original_argv, first_argv, sizeof(first_argv));
	status = parse_arguments(12, first_argv, first_assignments, &first);
	check(status == 0, "parse interspersed options and assignments");
	if (status != 0)
		return 1;
	check(first.uid == 123 && first.gid == 456 && first.list_mode,
		"collect IDs and mode in the request");
	check(first.argv == &first_argv[8] && first.argv[4] == NULL,
		"retain the entire command argument tail");
	check(first.assignments[0] == first_env && first.assignments[1] == second_env &&
		first.assignments[2] == NULL, "retain ordered assignments with a terminator");
	check(!strcmp(first_env, "DARLING_SUDO_TEST=one") &&
		!strcmp(second_env, "DARLING_SUDO_TEST=two") &&
		!memcmp(first_argv, original_argv, sizeof(first_argv)),
		"leave argument strings and order unchanged");

	char *second_argv[] = {"sudo", "/bin/echo", NULL};
	char *second_assignments[] = {first_env, second_env, NULL};
	struct sudo_command second = first;
	status = parse_arguments(2, second_argv, second_assignments, &second);
	check(status == 0, "parse another request in the same process");
	if (status != 0)
		return 1;
	check(second.uid == 0 && second.gid == 0 && !second.list_mode &&
		second.argv == &second_argv[1] && second.assignments[0] == NULL,
		"reset IDs, mode, and reused assignment storage");
	check(first.uid == 123 && first.gid == 456 && first.list_mode &&
		first.argv == &first_argv[8] && first.assignments[0] == first_env &&
		first.assignments[1] == second_env && first.assignments[2] == NULL,
		"keep the first request independent of later parses");

	char *invalid_argv[] = {"sudo", first_env, "-u", "invalid", "/bin/echo", NULL};
	char *invalid_assignments[5];
	status = parse_arguments(5, invalid_argv, invalid_assignments, &second);
	check(status != 0, "reject an invalid ID after collecting an assignment");
	check(second.uid == 0 && second.gid == 0 && !second.list_mode &&
		second.argv == &second_argv[1] && second.assignments == second_assignments,
		"do not publish a partially parsed request on failure");

	char *last_argv[] = {"sudo", "-u", "42", "--", "NAME=command", "-g", "9", NULL};
	char *last_assignments[7];
	status = parse_arguments(7, last_argv, last_assignments, &second);
	check(status == 0, "parse successfully after a failed request");
	if (status != 0)
		return 1;
	check(second.uid == 42 && second.gid == 0 && !second.list_mode &&
		second.argv == &last_argv[4] && second.assignments[0] == NULL,
		"separator preserves the command and its option-shaped arguments");
	check(execution_calls == 0,
		"parsing does not apply environment or identity, look up, or execute a command");

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
