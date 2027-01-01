// SPDX-License-Identifier: GPL-3.0-only
// true_answers: prints what the real parts of the stub libraries answer (IOKit without a match, the Apple Event handler table). The same source runs on the Mac
// (its own answers) and in a guest (ours); the lines are compared by eye or with diff. Known difference, printed as such: installing a NULL handler.
// No headers. Mac:   clang -w -o true_answers true_answers.c -framework IOKit -framework CoreServices -framework CoreFoundation -Wl,-undefined,dynamic_lookup
//             guest: F=ROOT/System/Library/Frameworks; clang -w -arch arm64 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-undefined,dynamic_lookup -o true_answers true_answers.c \
//                      ROOT/usr/lib/libSystem.B.dylib $F/IOKit.framework/Versions/A/IOKit $F/CoreServices.framework/Versions/A/CoreServices $F/CoreFoundation.framework/Versions/A/CoreFoundation
//             ROOT is a private guest root with the stub libraries built by build_all.sh; the program is copied into it and started with a guest runner (sandboxed).
// Expected: the two outputs differ in three lines only: the guest's one line on stderr about IOKit, the NULL handler (-50 in the guest, 0 on macOS 26), and the private
// _AEProcessQueuedEvent (-608 in the guest, not present on the Mac).
typedef unsigned long size_t; typedef const void *T;
extern int printf(const char *, ...);
extern T IOServiceMatching(const char *);
extern int IOServiceGetMatchingServices(unsigned, T, unsigned *);
extern unsigned IOServiceGetMatchingService(unsigned, T), IOIteratorNext(unsigned);
extern int IOObjectRelease(unsigned), IOServiceOpen(unsigned, unsigned, unsigned, unsigned *), IOServiceClose(unsigned);
extern short AEInstallEventHandler(unsigned, unsigned, void *, long, unsigned char), AERemoveEventHandler(unsigned, unsigned, void *, unsigned char), AEGetEventHandler(unsigned, unsigned, void **, long *, unsigned char);
extern short _AEProcessQueuedEvent(unsigned, unsigned) __attribute__((weak_import)); // Darling's private call; not on macOS
static void h1(void) {}
static void h2(void) {}
int main(void)
{
	unsigned it = 0xdead; int r = IOServiceGetMatchingServices(0, IOServiceMatching("NoSuchClassXYZ"), &it);
	printf("IOServiceGetMatchingServices, no match: ret %d iterator %u next %u\n", r, it, it ? IOIteratorNext(it) : 0);
	printf("IOServiceGetMatchingService, no match: %u\n", IOServiceGetMatchingService(0, IOServiceMatching("NoSuchClassXYZ")));
	printf("IOServiceGetMatchingServices, NULL dictionary: ret %d\n", IOServiceGetMatchingServices(0, 0, &it));
	{ unsigned cn = 77; int o = IOServiceOpen(0, 0, 0, &cn); printf("IOServiceOpen, service 0: ret 0x%x connect %u (left as it was)\n", o, cn); }
	printf("IOServiceClose, connection 0: ret 0x%x\n", IOServiceClose(0));
	void *g = 0; long ref = 0;
	printf("AEGetEventHandler, nothing installed: %d\n", AEGetEventHandler('test', 'evt1', &g, &ref, 0));
	printf("AEInstallEventHandler: %d\n", AEInstallEventHandler('test', 'evt1', (void *)h1, 7, 0));
	printf("AERemoveEventHandler, another handler: %d\n", AERemoveEventHandler('test', 'evt1', (void *)h2, 0));
	printf("AEGetEventHandler after that: %d same %d ref %ld\n", AEGetEventHandler('test', 'evt1', &g, &ref, 0), g == (void *)h1, ref);
	printf("AERemoveEventHandler, the installed one: %d\n", AERemoveEventHandler('test', 'evt1', (void *)h1, 0));
	printf("AERemoveEventHandler, again: %d\n", AERemoveEventHandler('test', 'evt1', (void *)h1, 0));
	printf("AEInstallEventHandler, NULL handler: %d (known difference: Darling and the stub say -50, macOS 26 says 0)\n", AEInstallEventHandler('test', 'evt2', 0, 0, 0));
	if (_AEProcessQueuedEvent) printf("_AEProcessQueuedEvent, empty queue: %d (Darling's AEPrivate.h: noOutstandingHLE, -608)\n", _AEProcessQueuedEvent('test', 'evt1'));
	else printf("_AEProcessQueuedEvent: not in this system\n");
	return 0;
}
