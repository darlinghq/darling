// Copyright (C) 2026 Lubos Dolezel
//
// CSCopyUserName and CSCopyMachineName.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP os_utils_names (32-bit only)\n");
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- CSCopyUserName, CSCopyMachineName
	CFStringRef user = CSCopyUserName(true), machine = CSCopyMachineName();
	CHECK(user != NULL && CFStringGetLength(user) > 0);
	CHECK(machine != NULL && CFStringGetLength(machine) > 0);
	if (user) CFRelease(user);
	if (machine) CFRelease(machine);

		printf(g_failures ? "FAILED %d checks\n" : "PASS os_utils_names\n", g_failures);
	return g_failures != 0;
}
#endif
