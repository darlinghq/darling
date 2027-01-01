/*
 This file is part of Darling.

 Copyright (C) 2026 Lê Đình Quốc Hưng (@bobbyshop-vui)

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// sandbox-exec(1): enters a sandbox with the profile of -f, -n or -p, then runs a command in it.
//
// Darling does not enforce sandbox profiles (see sandbox.c next to this directory): the process is
// recorded as sandboxed, which sandbox_check() reports, but the command can do all that it could do
// without a sandbox. Do not rely on it to confine a program.
//
// Provenance: written from the manual page sandbox-exec(1), which gives the options. It does not list
// the exit codes: they are those seen on macOS 26.7.3 (64 for a wrong command line, 65 for a profile
// that cannot be read or compiled, 71 for a command that cannot be run).
#include <err.h>
#include <errno.h>
#include <sandbox/sandbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sysexits.h>
#include <unistd.h>

// Prints how to call the program and ends it
static void __attribute__((noreturn)) usage(void)
{
	fprintf(stderr, "usage: sandbox-exec [-f profile-file] [-n profile-name] [-p profile-string]\n"
			"                    [-D key=value ...] command [arguments ...]\n");
	exit(EX_USAGE);
}

// Adds one -D key=value to the profile parameters
static void set_param(void *params, char *definition)
{
	// the value starts after the first '='
	char *value = strchr(definition, '=');

	if (value == NULL)
		errx(EX_USAGE, "-D %s: expected key=value", definition);
	// ends the key where the '=' was
	*value++ = '\0';
	if (sandbox_set_param(params, definition, value) != 0)
		err(EX_OSERR, "-D %s", definition);
}

// Compiles the profile, applies it to this process and becomes the command
int main(int argc, char *argv[])
{
	const char *file = NULL, *name = NULL, *string = NULL;
	void *params = sandbox_create_params(), *profile;
	char *error = NULL;
	int option, profiles = 0;

	if (params == NULL)
		err(EX_OSERR, "sandbox_create_params");

	// getopt() stops at the command, so its own options stay with it
	while ((option = getopt(argc, argv, "f:n:p:D:")) != -1) {
		switch (option) {
			case 'f': file = optarg; profiles++; break;
			case 'n': name = optarg; profiles++; break;
			case 'p': string = optarg; profiles++; break;
			case 'D': set_param(params, optarg); break;
			default: usage();
		}
	}
	argc -= optind;
	argv += optind;

	// one profile and a command are needed
	if (profiles != 1 || argc == 0)
		usage();

	if (file != NULL) {
		// libsandbox does not read the file, so a missing one has to be noticed here
		if (access(file, R_OK) != 0)
			err(EX_DATAERR, "%s", file);
		profile = sandbox_compile_file(file, params, &error);
	} else if (name != NULL) {
		profile = sandbox_compile_named(name, params, &error);
	} else {
		profile = sandbox_compile_string(string, params, &error);
	}
	if (profile == NULL)
		errx(EX_DATAERR, "%s", error != NULL ? error : "the profile could not be compiled");
	sandbox_free_params(params);

	if (sandbox_apply(profile) != 0)
		err(EX_OSERR, "sandbox_apply");
	sandbox_free_profile(profile);

	execvp(argv[0], argv);
	err(EX_OSERR, "execvp() of '%s' failed", argv[0]);
}
