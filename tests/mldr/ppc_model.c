// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// The processor of a PowerPC process (emu_ppc_model.c): DARLING_PPC_CPU chooses it, otherwise it is a G4 on x86-64 hosts
// and a G3 on others. The choice is made once per process, so every case runs in a child of its own.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "emu/ppc/emu_ppc.h"

#ifdef __x86_64__
#define DEFAULT EMU_PPC_MODEL_G4
#else
#define DEFAULT EMU_PPC_MODEL_G3
#endif

static int failures;

static void check(const char* value, enum emu_ppc_model wanted, int message_wanted)
{
	int fds[2];
	char message[256] = "";
	size_t length = 0;
	int status = 0;

	fflush(stdout);
	if (pipe(fds) != 0)
		abort();
	const pid_t pid = fork();
	if (pid == 0) {
		dup2(fds[1], STDERR_FILENO);
		close(fds[0]);
		close(fds[1]);
		if (value)
			setenv("DARLING_PPC_CPU", value, 1);
		else
			unsetenv("DARLING_PPC_CPU");
		const enum emu_ppc_model first = emu_ppc_model();
		// a later change of the environment does not change the processor
		setenv("DARLING_PPC_CPU", first == EMU_PPC_MODEL_G4 ? "G3" : "G4", 1);
		_exit(emu_ppc_model() == first ? (int) first : 99);
	}
	close(fds[1]);
	for (ssize_t n; length < sizeof(message) - 1 && (n = read(fds[0], message + length, sizeof(message) - 1 - length)) > 0;)
		length += (size_t) n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	const int ok = WIFEXITED(status) && WEXITSTATUS(status) == (int) wanted && (strstr(message, "DARLING_PPC_CPU") != NULL) == message_wanted;
	printf("%s: DARLING_PPC_CPU %s\n", ok ? "PASS" : "FAIL", value ? value : "unset");
	failures += !ok;
}

int main(void)
{
	check(NULL, DEFAULT, 0);
	check("G3", EMU_PPC_MODEL_G3, 0);
	check("G4", EMU_PPC_MODEL_G4, 0);
	check("G5", DEFAULT, 1);
	check("g4", DEFAULT, 1);
	check("", DEFAULT, 1);
	return failures != 0;
}
