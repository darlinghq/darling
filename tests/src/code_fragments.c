// Copyright (C) 2026 Lubos Dolezel
//
// GetSharedLibrary and FindSymbol, which answer unimpErr on macOS 10.14.4 (i386) (quirk).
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

#if defined(__LP64__) || defined(__ppc__)
int main(void)
{
#ifdef __ppc__
	printf("SKIP code_fragments (answers unimpErr on i386; the ppc slice is tests/ppc-coreservices/code_fragments.c)\n");
#else
	printf("SKIP code_fragments (32-bit only)\n");
#endif
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- Code Fragment Manager: no fragments can be loaded (code_fragments_quirk_unimp)
	CFragConnectionID conn = (CFragConnectionID) 1;
	Ptr main_ = NULL;
	Str255 msg;
	msg[0] = 5;
	CHECK(GetSharedLibrary("\pCarbonLib", kPowerPCCFragArch, kReferenceCFrag, &conn, &main_, msg) == unimpErr);
	CHECK(FindSymbol(conn, "\pfoo", &main_, NULL) == unimpErr);

		printf(g_failures ? "FAILED %d checks\n" : "PASS code_fragments\n", g_failures);
	return g_failures != 0;
}
#endif
