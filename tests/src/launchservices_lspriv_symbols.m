// Copyright (C) 2026 Lubos Dolezel
//
// Private LaunchServices functions Xcode imports; expected values are from Mac probes X75, X75b, X75d and
// X77 (macOS 26.1). Marker: lspriv-launchservices-x75. Run with no arguments.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		printf("marker lspriv-launchservices-x75\n");
		CFTypeRef (*asnPid)(CFAllocatorRef, pid_t) = dlsym(RTLD_DEFAULT, "_LSASNCreateWithPid");
		CFTypeRef (*asnCreate)(CFAllocatorRef, uint32_t, uint32_t) = dlsym(RTLD_DEFAULT, "_LSASNCreate");
		uint64_t (*toU64)(CFTypeRef) = dlsym(RTLD_DEFAULT, "_LSASNToUInt64");
		CHECK(asnCreate && toU64 && asnPid);
		if (asnCreate && toU64 && asnPid) {
			CFTypeRef self = asnPid(NULL, 0xef06);
			CHECK(toU64(self) == 0x10000ef06ULL);
			CHECK(toU64(NULL) == 0);
			CFTypeRef c = asnCreate(NULL, 0x1234, 0);
			CHECK(c && toU64(c) == 0x123400000000ULL);
			CFTypeRef d = asnCreate(NULL, 5, 6);
			CHECK(d && toU64(d) == 0x500000006ULL);
			CFTypeRef p = asnCreate(NULL, 1, 0xef06);
			CHECK(p && CFEqual(p, self));
			// Pairs that are not a pid ASN keep all 64 bits and never equal a pid ASN.
			CFTypeRef big = asnCreate(NULL, 0x80000000u, 5);
			CHECK(big && toU64(big) == 0x8000000000000005ULL);
			CFTypeRef bigLo = asnCreate(NULL, 1, 0x80000001u);
			CHECK(bigLo && toU64(bigLo) == 0x180000001ULL);
			CFTypeRef zeroHi = asnCreate(NULL, 0, 5);
			CHECK(zeroHi && toU64(zeroHi) == 5 && !CFEqual(zeroHi, asnPid(NULL, 5)));
			CFTypeRef noPid = asnCreate(NULL, 1, 0);
			CHECK(noPid && toU64(noPid) == 0x100000000ULL);
		}
		long (*status)(CFStringRef) = dlsym(RTLD_DEFAULT, "_UTTypeGetStatus");
		CHECK(status != NULL);
		if (status) {
			// test_quirk_uttype_status (macOS 26.7.3, probes lsdetail, ls2, ls3)
			CHECK(status(CFSTR("public.jpeg")) == 1);
			CHECK(status(CFSTR("PUBLIC.JPEG")) == 1);
			CHECK(status(CFSTR("com.apple.nonexistent.type")) == 0);
			CHECK(status(CFSTR("a.b-c")) == 0 && status(CFSTR("1.2")) == 0);
			CHECK(status(CFSTR("dyn.ah62d4rv4ge80g55gq2")) == 2);
			CHECK(status(CFSTR("dyn.zzzz")) == 2 && status(CFSTR("Dyn.a")) == 2 && status(CFSTR("dyn.a.b")) == 2);
			CHECK(status(NULL) == -1 && status(CFSTR("")) == -1);
			CHECK(status(CFSTR("dyn.")) == -1 && status(CFSTR("dyn")) == -1 && status(CFSTR("public")) == -1);
			CHECK(status(CFSTR("a_b.c")) == -1 && status(CFSTR("a.b_c")) == -1 && status(CFSTR("a..b")) == -1);
			CHECK(status(CFSTR(".a")) == -1 && status(CFSTR("a.")) == -1 && status(CFSTR("-.-")) == -1);
			CHECK(status(CFSTR("public.jpeg ")) == -1 && status(CFSTR("a.b c")) == -1 && status(CFSTR("dyn.!")) == -1);
			CHECK(status((__bridge CFStringRef) @"\u00e9.x") == -1);
		}
		int (*schedule)(uint64_t, dispatch_queue_t, void *) = dlsym(RTLD_DEFAULT, "_LSScheduleNotificationOnQueueWithBlock");
		int (*modify)(int, uint64_t) = dlsym(RTLD_DEFAULT, "_LSModifyNotification");
		int (*unschedule)(void *, void *) = dlsym(RTLD_DEFAULT, "_LSUnscheduleNotificationFunction");
		CHECK(schedule && modify && unschedule);
		if (schedule && modify && unschedule) {
			CHECK(schedule(0, NULL, NULL) == 0 && schedule(~0ULL, dispatch_get_main_queue(), NULL) == 0);
			CHECK(modify(0, 0) == paramErr);
			CHECK(unschedule(NULL, NULL) == -13057);
		}
		int (*unreg)(CFURLRef) = dlsym(RTLD_DEFAULT, "_LSUnregisterURL");
		CHECK(unreg != NULL);
		if (unreg) {
			// test_quirk_unregister_url (macOS 26.7.3, probes lsdetail, ls2)
			CHECK(unreg(NULL) == paramErr);
			CHECK(unreg((__bridge CFURLRef) [NSURL URLWithString:@"https://example.invalid/"]) == paramErr);
			CHECK(unreg((__bridge CFURLRef) [NSURL fileURLWithPath:@"/nonexistent/Nope.app"]) == kLSApplicationNotFoundErr);
			CHECK(unreg((__bridge CFURLRef) [NSURL fileURLWithPath:@"/tmp"]) == kLSApplicationNotFoundErr);
		}
	}
	printf(g_failures ? "FAILED %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
