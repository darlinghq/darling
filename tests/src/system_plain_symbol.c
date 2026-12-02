// Copyright (C) 2026 Lubos Dolezel
//
// The plain system symbol of the i386 library: programs built for the interface from before the UNIX 2003 change import it.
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
	printf("SKIP system_plain_symbol (32-bit only)\n");
	return 0;
}
#else
extern int system_plain(const char*) __asm("_system");

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(60);

// ---- system() of the old interface (the plain symbol: this program is built against it)
	CHECK(system_plain("exit 3") == 3 << 8);   // the symbol programs built for the old interface import
	CHECK(system("exit 4") == 4 << 8);

	printf(g_failures ? "FAILED %d checks\n" : "PASS system_plain_symbol\n", g_failures);
	return g_failures != 0;
}
#endif
