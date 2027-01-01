// SPDX-License-Identifier: GPL-3.0-only
// Host tool of first_window.sh: looks at the windows of ONE process, never at the rest of the screen.
//   fw_win wait PID SECONDS      prints "ID X Y W H" of the first normal on-screen window of PID; exit 1 after SECONDS, 3 when PID is gone
//   fw_win click PID ID X Y      left click at X,Y (points from the window's top left corner), sent to PID only, the pointer does not move
//   fw_win session SID EXCEPT MB SECONDS GO   writes "go" into the pipe GO when it watches, then until the session SID is empty: when its processes but EXCEPT hold more than MB together, or after
//                                SECONDS (0: no limit), ends them all but EXCEPT; exit 4. A guest cannot leave its session (guest.sb).
//                                It has a session of its own, so it outlives its caller's group, and then ends them all.
//   fw_win end SID EXCEPT        ends what is left in the session
//   fw_win pixel PNG FX FY       prints "R G B" (sRGB, 0 to 255) at the fraction FX,FY (0 to 1, from the top left) of a picture
#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libproc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static long num(CFDictionaryRef d, CFStringRef k)
{
	long v = -1;
	CFNumberRef n = CFDictionaryGetValue(d, k);
	return n && CFNumberGetValue(n, kCFNumberLongType, &v) ? v : -1;
}

// The first window of PID on layer 0 that is on the screen, or the window ID when it is not 0.
static int find(long pid, long id, long *found, CGRect *r)
{
	CFArrayRef a = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
	int ok = 0;
	for (CFIndex i = 0; a && !ok && i < CFArrayGetCount(a); i++) {
		CFDictionaryRef d = CFArrayGetValueAtIndex(a, i);
		if (num(d, kCGWindowOwnerPID) != pid || num(d, kCGWindowLayer) != 0 || (id && num(d, kCGWindowNumber) != id)) continue;
		CFDictionaryRef b = CFDictionaryGetValue(d, kCGWindowBounds);
		if (!b || !CGRectMakeWithDictionaryRepresentation(b, r) || r->size.width < 1 || r->size.height < 1) continue;
		*found = num(d, kCGWindowNumber);
		ok = 1;
	}
	if (a) CFRelease(a);
	return ok;
}

// The processes of the session, by id. Footprint is what they cost, compressed and swapped pages too; resident memory would hide those.
static int session(pid_t sid, pid_t except, int end, unsigned long long *bytes)
{
	static pid_t all[20000];
	int n = proc_listallpids(all, sizeof all), found = 0;
	*bytes = 0;
	for (int i = 0; i < n; i++) {
		struct rusage_info_v2 u;
		if (all[i] <= 1 || getsid(all[i]) != sid) continue;
		found++;
		if (all[i] == except) continue;
		if (!proc_pid_rusage(all[i], RUSAGE_INFO_V2, (rusage_info_t *)&u)) *bytes += u.ri_phys_footprint;
		if (end && getsid(all[i]) == sid) kill(all[i], SIGKILL);
	}
	return found;
}

static int end_all(pid_t sid, pid_t except) // again and again, as a child may start while the list is read
{
	unsigned long long b;
	for (int i = 0; i < 40 && session(sid, except, 1, &b) > (except == sid); i++) usleep(25000);
	return 0;
}

static int watch(pid_t sid, pid_t except, unsigned long long mb, long seconds, const char *go)
{
	unsigned long long b, t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	pid_t script = getppid();
	int seen = 0;
	setsid();
	for (int fd = -1, i = 0; fd < 0 && i < 1000; i++, usleep(10000)) // the guest waits for this, so it never runs without a watcher
		if ((fd = open(go, O_WRONLY | O_NONBLOCK)) >= 0) { if (write(fd, "go\n", 3) != 3) return 2; close(fd); }
	for (;; usleep(50000)) {
		double t = (double)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - t0) / 1e9;
		int n = session(sid, except, 0, &b);
		seen |= n > 0;
		if (!n && (seen || t > 10)) return 0;
		if (getppid() != script) return end_all(sid, 0), 4;
		if (b >> 20 <= mb && (!seconds || t < (double)seconds)) continue;
		if (b >> 20 > mb) printf("FAIL: MEMORY: the guest held %llu MB, more than the %llu MB allowed, and was ended\n", b >> 20, mb);
		else printf("FAIL: LIMIT: the guest did not end within %ld s and was ended\n", seconds);
		fflush(stdout); // before the end: the script reads this as soon as the guest is gone
		end_all(sid, except);
		return 4;
	}
}

static int pixel(const char *file, double fx, double fy)
{
	CGDataProviderRef p = CGDataProviderCreateWithFilename(file);
	CGImageRef im = p ? CGImageCreateWithPNGDataProvider(p, NULL, false, kCGRenderingIntentDefault) : NULL;
	if (!im || fx < 0 || fx >= 1 || fy < 0 || fy >= 1) { fprintf(stderr, "fw_win: %s is no PNG or the place is outside\n", file); return 1; }
	double w = (double)CGImageGetWidth(im), h = (double)CGImageGetHeight(im);
	unsigned char px[4] = { 0 };
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef c = CGBitmapContextCreate(px, 1, 1, 8, 4, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	if (!c) return 1;
	CGContextDrawImage(c, CGRectMake(-(double)(long)(fx * w), -(h - 1 - (double)(long)(fy * h)), w, h), im);
	printf("%d %d %d\n", px[0], px[1], px[2]);
	return 0;
}

int main(int argc, char **argv)
{
	long id = 0;
	CGRect r;
	if (argc == 4 && !strcmp(argv[1], "wait")) {
		long pid = atol(argv[2]), tries = atol(argv[3]) * 10;
		if (pid <= 1) return 2;
		for (long i = 0; i <= tries; i++, usleep(100000)) {
			if (find(pid, 0, &id, &r)) return printf("%ld %.0f %.0f %.0f %.0f\n", id, r.origin.x, r.origin.y, r.size.width, r.size.height) < 0;
			if (kill((pid_t)pid, 0) && errno == ESRCH) return 3;
		}
		return 1;
	}
	if (argc == 7 && !strcmp(argv[1], "session") && atoi(argv[2]) > 1 && atol(argv[4]) > 0 && atol(argv[5]) >= 0)
		return watch((pid_t)atoi(argv[2]), (pid_t)atoi(argv[3]), (unsigned long long)atol(argv[4]), atol(argv[5]), argv[6]);
	if (argc == 4 && !strcmp(argv[1], "end") && atoi(argv[2]) > 1) return end_all((pid_t)atoi(argv[2]), (pid_t)atoi(argv[3]));
	if (argc == 6 && !strcmp(argv[1], "click")) {
		long pid = atol(argv[2]), want = atol(argv[3]);
		if (pid <= 1 || want <= 0) return 2;
		if (!find(pid, want, &id, &r)) { fprintf(stderr, "fw_win: process %ld has no window %ld on the screen\n", pid, want); return 1; }
		if (!CGPreflightPostEventAccess()) { fprintf(stderr, "fw_win: this terminal may not send clicks (Accessibility); click by hand\n"); return 4; }
		// An event sent to a process does not pass the window server, which would fill in the window and the place inside it. Field 51
		// (found by reading back an event made from an NSEvent) is the window; without the place the click lands at 0,0, the title bar.
		void (*place)(CGEventRef, CGPoint) = (void (*)(CGEventRef, CGPoint))dlsym(RTLD_DEFAULT, "CGEventSetWindowLocation");
		if (!place) { fprintf(stderr, "fw_win: no CGEventSetWindowLocation on this macOS; click by hand\n"); return 4; }
		CGPoint in = CGPointMake(atof(argv[4]), atof(argv[5])), at = CGPointMake(r.origin.x + in.x, r.origin.y + in.y);
		for (int up = 0; up < 2; up++, usleep(60000)) {
			CGEventRef e = CGEventCreateMouseEvent(NULL, up ? kCGEventLeftMouseUp : kCGEventLeftMouseDown, at, kCGMouseButtonLeft);
			if (!e) return 1;
			CGEventSetIntegerValueField(e, (CGEventField)51, want);
			place(e, in);
			CGEventSetIntegerValueField(e, kCGMouseEventClickState, 1);
			CGEventSetIntegerValueField(e, kCGEventSourceUserData, 0x44485431); // "DHT1": the provider's mark for a test's events; with --no-activate it ends at any other
			CGEventPostToPid((pid_t)pid, e);
			CFRelease(e);
		}
		return 0;
	}
	if (argc == 3 && !strcmp(argv[1], "close")) { // the real close button, through the accessibility interface; the process has one window
		pid_t pid = (pid_t)atol(argv[2]); CFTypeRef list = NULL, button = NULL;
		if (pid <= 1) return 2;
		AXUIElementRef app = AXUIElementCreateApplication(pid);
		AXError e = AXUIElementCopyAttributeValue(app, kAXWindowsAttribute, &list);
		if (!e && CFArrayGetCount(list) == 1) e = AXUIElementCopyAttributeValue(CFArrayGetValueAtIndex(list, 0), kAXCloseButtonAttribute, &button);
		if (!e && button) e = AXUIElementPerformAction(button, kAXPressAction);
		if (e || !button) { fprintf(stderr, "fw_win: no close button (error %d, %ld windows)\n", (int)e, list ? (long)CFArrayGetCount(list) : -1L); return 1; }
		return 0;
	}
	if (argc == 5 && !strcmp(argv[1], "pixel")) return pixel(argv[2], atof(argv[3]), atof(argv[4]));
	fprintf(stderr, "usage: fw_win wait PID SECONDS | click PID ID X Y | close PID | pixel PNG FX FY\n");
	return 2;
}
