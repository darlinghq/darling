// Copyright (C) 2026 Lubos Dolezel
//
// Covers a quirk (QUIRK comment in CVDisplayLink.mm): a display link accepts
// kCGNullDirectDisplay. CVDisplayLinkCreateWithCGDisplay(kCGNullDirectDisplay)
// and CVDisplayLinkCreateWithCGDisplays with it (alone, or first of several)
// succeed with display 0 current, and the link delivers callbacks at about
// 60 Hz; CVDisplayLinkSetCurrentCGDisplay accepts it on a link created for
// another display. Observed on macOS 10.14.4 (60 Hz) and 26.7.3 (30 Hz).
#include <CoreVideo/CoreVideo.h>
#include <CoreGraphics/CoreGraphics.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static int g_count;

static CVReturn output(CVDisplayLinkRef link, const CVTimeStamp* now, const CVTimeStamp* out,
	CVOptionFlags flagsIn, CVOptionFlags* flagsOut, void* info)
{
	__atomic_add_fetch(&g_count, 1, __ATOMIC_SEQ_CST);
	return kCVReturnSuccess;
}

// The link runs and delivers about 60 callbacks a second.
static void checkRuns(CVDisplayLinkRef link)
{
	CVTime period = CVDisplayLinkGetNominalOutputVideoRefreshPeriod(link);
	CHECK(period.timeScale > 0 && period.timeValue > 0);
	if (period.timeScale > 0 && period.timeValue > 0) {
		double hz = (double) period.timeScale / (double) period.timeValue;
		CHECK(hz > 55 && hz < 65);
	}
	CHECK(CVDisplayLinkSetOutputCallback(link, output, NULL) == kCVReturnSuccess);
	__atomic_store_n(&g_count, 0, __ATOMIC_SEQ_CST);
	CHECK(CVDisplayLinkStart(link) == kCVReturnSuccess);
	CHECK(CVDisplayLinkIsRunning(link));
	usleep(1000000);
	CHECK(CVDisplayLinkStop(link) == kCVReturnSuccess);
	int n = __atomic_load_n(&g_count, __ATOMIC_SEQ_CST);
	if (n < 30 || n > 75)
		printf("callbacks in 1 s: %d\n", n);
	CHECK(n >= 30 && n <= 75);
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	alarm(30);

	CVDisplayLinkRef link = NULL;
	CHECK(CVDisplayLinkCreateWithCGDisplay(kCGNullDirectDisplay, &link) == kCVReturnSuccess);
	CHECK(link != NULL);
	if (link) {
		CHECK(CVDisplayLinkGetCurrentCGDisplay(link) == kCGNullDirectDisplay);
		checkRuns(link);
		CVDisplayLinkRelease(link);
	}

	CGDirectDisplayID displays[2] = { kCGNullDirectDisplay, CGMainDisplayID() };
	link = NULL;
	CHECK(CVDisplayLinkCreateWithCGDisplays(displays, 1, &link) == kCVReturnSuccess);
	CHECK(link != NULL);
	if (link) {
		CHECK(CVDisplayLinkGetCurrentCGDisplay(link) == kCGNullDirectDisplay);
		CVDisplayLinkRelease(link);
	}
	link = NULL;
	CHECK(CVDisplayLinkCreateWithCGDisplays(displays, 2, &link) == kCVReturnSuccess);
	CHECK(link != NULL);
	if (link) {
		CHECK(CVDisplayLinkGetCurrentCGDisplay(link) == kCGNullDirectDisplay);
		checkRuns(link);
		CVDisplayLinkRelease(link);
	}

	// A link for the main display can be switched to the null display.
	link = NULL;
	CHECK(CVDisplayLinkCreateWithCGDisplay(CGMainDisplayID(), &link) == kCVReturnSuccess);
	if (link) {
		CHECK(CVDisplayLinkSetCurrentCGDisplay(link, kCGNullDirectDisplay) == kCVReturnSuccess);
		CHECK(CVDisplayLinkGetCurrentCGDisplay(link) == kCGNullDirectDisplay);
		checkRuns(link);
		CVDisplayLinkRelease(link);
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
