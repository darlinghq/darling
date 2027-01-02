// Copyright (C) 2026 Lubos Dolezel
//
// Installing, replacing and deleting Gestalt selectors. The values are those observed on macOS 10.14.4 (i386).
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
	printf("SKIP gestalt_values (32-bit only)\n");
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- Gestalt: installing, replacing and deleting selectors
	SInt32 v = -1;
	CHECK(Gestalt('rl12', &v) == gestaltUndefSelectorErr);
	CHECK(NewGestaltValue('rl12', 5) == noErr && Gestalt('rl12', &v) == noErr && v == 5);
	CHECK(NewGestaltValue('rl12', 6) == gestaltDupSelectorErr);
	CHECK(ReplaceGestaltValue('rl12', 7) == noErr && Gestalt('rl12', &v) == noErr && v == 7);
	CHECK(ReplaceGestaltValue('rl13', 1) == gestaltUndefSelectorErr);
	CHECK(SetGestaltValue('rl13', 1) == noErr && Gestalt('rl13', &v) == noErr && v == 1);
	CHECK(DeleteGestaltValue('rl13') == noErr && Gestalt('rl13', &v) == gestaltUndefSelectorErr);
	CHECK(DeleteGestaltValue('rl12') == noErr);

// a selector the system answers itself: SetGestaltValue overrides it, NewGestaltValue refuses, Delete gives the system's answer back
	SInt32 v0 = -1;
	CHECK(Gestalt('sysv', &v0) == noErr);
	CHECK(SetGestaltValue('sysv', 0x0810) == noErr && Gestalt('sysv', &v) == noErr && v == 0x0810);
	CHECK(NewGestaltValue('sysv', 1) == gestaltDupSelectorErr);
	CHECK(DeleteGestaltValue('sysv') == noErr && Gestalt('sysv', &v) == noErr && v == v0);

		printf(g_failures ? "FAILED %d checks\n" : "PASS gestalt_values\n", g_failures);
	return g_failures != 0;
}
#endif
