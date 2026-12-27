// Copyright (C) 2026 Lubos Dolezel

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__ppc__)
extern int checked_sprintf(char*, int, size_t, const char*, ...)
	__asm("___sprintf_chk$LDBL128");
#else
extern int checked_sprintf(char*, int, size_t, const char*, ...)
	__asm("___sprintf_chk");
#endif

static int format_value(void)
{
	char buffer[64];
	long double value = 1.25L;
	int length = checked_sprintf(buffer, 0, sizeof(buffer), "%.2Lf %d", value, 17);
	return length == 7 && strcmp(buffer, "1.25 17") == 0;
}

static int overflow_aborts(void)
{
	pid_t child = fork();
	if (child < 0)
		return 0;
	if (child == 0) {
		char buffer[4];
		checked_sprintf(buffer, 0, sizeof(buffer), "%s", "too long");
		_exit(0);
	}

	int status;
	if (waitpid(child, &status, 0) != child)
		return 0;
	// The check ends the process with a signal: abort() on PowerPC, a trap instruction on x86_64.
	return WIFSIGNALED(status);
}

int main(void)
{
	if (!format_value() || !overflow_aborts())
		return 1;
	puts("PASS");
	return 0;
}
