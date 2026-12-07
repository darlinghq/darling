// Copyright (C) 2026 Lubos Dolezel
//
// The UTC calls of CarbonCore: the UTC date is the time since 1904 and the local one is UTC plus the zone's offset.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>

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
	printf("SKIP utc_datetime (32-bit only)\n");
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- UTC calls: the UTC date is the time since 1904 and the local one is UTC plus the zone's offset
	UTCDateTime utc;
	LocalDateTime local;
	unsigned long now;
	GetDateTime(&now);
	CHECK(GetUTCDateTime(&utc, kUTCDefaultOptions) == noErr && utc.highSeconds == 0);
	unsigned long utcNow = (unsigned long) time(NULL) + 2082844800UL;
	CHECK(utc.lowSeconds + 1 >= utcNow && utc.lowSeconds <= utcNow + 2);
	CHECK(GetLocalDateTime(&local, kUTCDefaultOptions) == noErr);
	// QUIRK utc_datetime_quirk_get_date_time_is_local: GetDateTime gives the local time, the seconds of GetLocalDateTime
	CHECK(local.lowSeconds + 1 >= now && local.lowSeconds <= now + 3);
	UTCDateTime back;
	CHECK(ConvertLocalToUTCDateTime(&local, &back) == noErr && back.lowSeconds >= utc.lowSeconds - 2 && back.lowSeconds <= utc.lowSeconds + 3);
	UInt32 l1 = 0, u1 = 0;
	CHECK(ConvertUTCToLocalTime(utc.lowSeconds, &l1) == noErr && ConvertLocalTimeToUTC(l1, &u1) == noErr && u1 == utc.lowSeconds);
	CHECK(GetUTCDateTime(NULL, 0) == paramErr);

	printf(g_failures ? "FAILED %d checks\n" : "PASS utc_datetime\n", g_failures);
	return g_failures != 0;
}
#endif
