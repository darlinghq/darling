// CFLAGS: -Isrc/private-frameworks/CalendarFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalendarFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The members of CalendarFoundation that do something at run time (MRC). Darling behaviour, partly GUESS. */

#import <Foundation/Foundation.h>
#import <CalendarFoundation/CalendarFoundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
#include <stdint.h>
#include <stdio.h>

static int failures;
#define WANT(cond, what) do { if (!(cond)) { fprintf(stderr, "FAIL %s\n", what); ++failures; } } while (0)

static NSLocale *testLocale;
static NSLocale *testCurrentLocale(id self, SEL _cmd) { (void)self; (void)_cmd; return testLocale; }

// Calling a data symbol would end the process, so this is asked first.
static int isCode(const void *address)
{
	Dl_info info;
	if (!dladdr(address, &info)) return 0;
	unsigned long size = 0;
	const uint8_t *text = getsegmentdata((const struct mach_header_64 *)info.dli_fbase, "__TEXT", &size);
	return text && (const uint8_t *)address >= text && (const uint8_t *)address < text + size;
}

int main(void)
{
	@autoreleasepool {
		NSDate *before = [NSDate date], *now = [NSDate CalSimulatedDateForNow], *after = [NSDate date];
		WANT(now && [now compare:before] != NSOrderedAscending && [now compare:after] != NSOrderedDescending, "simulated date is now");

		void *version = dlsym(RTLD_DEFAULT, "CALPreferenceMajorVersion");
		if (version && isCode(version)) {
			WANT(CALPreferenceMajorVersion() == 0, "preference major version");
		} else {
			WANT(0, "CALPreferenceMajorVersion is code");
		}
		WANT(CALPreferenceMajorVersion_WeekStartMigration == NULL, "week start migration data");

		NSString *handler = @"/System/Library/CoreServices/CalendarFileHandler.app";
		CalWellKnownPaths *paths = [[[CalWellKnownPaths alloc] init] autorelease];
		WANT([[CalWellKnownPaths calendarFileHandlerPath] isEqualToString:handler], "class file handler path");
		WANT([[paths calendarFileHandlerPath] isEqualToString:handler], "instance file handler path");

		method_setImplementation(class_getClassMethod([NSLocale class], @selector(currentLocale)), (IMP)testCurrentLocale);
		CalDateLocalization *localization = [[[CalDateLocalization alloc] init] autorelease];
		testLocale = [[[NSLocale alloc] initWithLocaleIdentifier:@"en_US"] autorelease];
		WANT(![CalDateLocalization uses24HourTime], "class 12-hour locale");
		WANT(![localization uses24HourTime], "instance 12-hour locale");
		testLocale = [[[NSLocale alloc] initWithLocaleIdentifier:@"de_DE"] autorelease];
		WANT([CalDateLocalization uses24HourTime], "class 24-hour locale");
		WANT([localization uses24HourTime], "instance 24-hour locale");
	}
	if (failures) { fprintf(stderr, "FAIL calendarfoundation_runtime: %d\n", failures); return 1; }
	printf("PASS: calendarfoundation_runtime\n");
	return 0;
}
