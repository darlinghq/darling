// Copyright (C) 2026 Lubos Dolezel
//
// AppleSystemInfo exports the functions Xcode's DVTFoundation links against, and the CPU description
// is a non-empty string that stays valid when released once per call.
//   clang -fno-objc-arc -framework Foundation -o /tmp/applesysteminfo-cpu-description tests/applesysteminfo-cpu-description.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <sys/sysctl.h>

static int fail;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void* h = dlopen("/System/Library/PrivateFrameworks/AppleSystemInfo.framework/Versions/A/AppleSystemInfo", RTLD_NOW);
		expect(h != NULL, "AppleSystemInfo loads");
		if (!h)
			return 1;

		CFStringRef (*describe)(unsigned long) = dlsym(h, "ASI_GetCurrentCPUDescriptionWithFormat");
		Boolean (*upgradable)(void) = dlsym(h, "ASI_PhysicalMemoryIsUpgradable");
		CFStringRef (*localized)(CFStringRef) = dlsym(h, "ASI_GetLocalizedCPUDescriptionForCPUDescription");
		int (*ncpu)(void) = dlsym(h, "ASI_NumberOfCPUs");
		CFStringRef (*ident)(void) = dlsym(h, "ASI_GetComputerUniqueIdentfier");
		CFStringRef (*marketing)(void) = dlsym(h, "ASI_GetLocalizedMarketingName");
		expect(ident && marketing, "ASI_GetComputerUniqueIdentfier and ASI_GetLocalizedMarketingName exported");
		if (ident && marketing) {
			CFStringRef i1 = ident(), i2 = ident(), m = marketing();
			expect(i1 != NULL && CFGetTypeID(i1) == CFStringGetTypeID() && CFStringGetLength(i1) == 7, "the unique identifier is a 7 character CFString");
			expect(i1 != NULL && i1 == i2, "the unique identifier is the same object on every call");
			expect(m != NULL && CFGetTypeID(m) == CFStringGetTypeID() && CFStringGetLength(m) > 0, "the marketing name is a non-empty CFString");
		}
		expect(describe && upgradable && localized && ncpu, "the four functions are exported");
		if (!(describe && upgradable && localized && ncpu))
			return 1;

		CFStringRef d = describe(0);
		expect(d != NULL && CFStringGetLength(d) > 0, "CPU description is a non-empty string");
		CFStringRef d2 = describe(1);
		expect(d2 != NULL && CFEqual(d, d2), "the description does not depend on the format");
		char brand[256] = "";
		size_t blen = sizeof(brand);
		sysctlbyname("machdep.cpu.brand_string", brand, &blen, NULL, 0);
		expect(brand[0] != '\0' && [(NSString*)d isEqualToString:[NSString stringWithUTF8String:brand]], "the description is the CPU brand string");
		CFRelease(d);
		CFRelease(d2);
		d = describe(0);
		expect(d != NULL && CFStringGetLength(d) > 0, "the description survives balanced releases");
		CFStringRef l = localized(d);
		expect(l == d, "the localized description is the description itself, not retained");
		CFRelease(d);
		expect(localized(NULL) == NULL, "a NULL description gives NULL");
		expect(!upgradable(), "memory is not upgradable");
		expect(ncpu() >= 1, "at least one CPU");
		printf("INFO: %s\n", [(NSString*)describe(0) UTF8String]);
	}
	return fail;
}
