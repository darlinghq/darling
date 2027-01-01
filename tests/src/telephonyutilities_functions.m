// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Results of TelephonyUtilities functions, as on macOS 26.7.3.
// Build on a Mac: clang telephonyutilities_functions.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const formats[][3] = {
	{ "", "us", NULL },
	{ "5", "us", "5" },
	{ "55", "us", "55" },
	{ "555", "us", "555" },
	{ "5555", "us", "555-5" },
	{ "555555", "us", "555-555" },
	{ "5551234", "us", "555-1234" },
	{ "55555555", "us", "(555) 555-55" },
	{ "555555555", "us", "(555) 555-555" },
	{ "4155552671", "us", "(415) 555-2671" },
	{ "4155552671", "US", "(415) 555-2671" },
	{ "415.555.2671", "us", "(415) 555-2671" },
	{ "41555526711", "us", "41555526711" },
	{ "1415", "us", "1 (415)" },
	{ "14155", "us", "1 (415) 5" },
	{ "1415555", "us", "1 (415) 555" },
	{ "1415555267", "us", "1 (415) 555-267" },
	{ "14155552671", "us", "1 (415) 555-2671" },
	{ "141555526711", "us", "141555526711" },
	{ "+1415", "us", "+1 (415)" },
	{ "+1 415 555 2671", "us", "+1 (415) 555-2671" },
	{ "+14155552671", "gb", "+1 (415) 555-2671" },
	{ "14155552671", "gb", "14155552671" },
	{ "02079460958", "us", "02079460958" },
	{ "411", "us", "411" },
	{ "*82", "us", "*82" },
	{ "#31#5551234", "us", "#31# 555-1234" },
	{ "5551234,,99", "us", "555-1234,,99" },
	{ "4155552671x12", "us", "(415) 555-2671 x12" },
	{ "555-1234 x12", "us", "(555) 123-4x12" },
	{ "(415) 555-2671 x12", "us", "(415) 555-2671 x12" },
	{ "4155552671 x 12", "us", "(415) 555-2671 x12" },
	{ "5551234 , 99", "us", "555-1234,99" },
	{ "030", "us", "030" },
	{ "00442079460958", "us", "00442079460958" },
	{ "+4", "us", "+4" },
	{ "+33 1 42 68 53 00", "us", "+33 1 42 68 53 00" },
	{ "+49 (30) 1234567", "us", "+49 30 1234567" },
	{ "+44 20 7946 0958", "us", "+44 20 7946 0958" },
	{ "1-800-FLOWERS", "us", "1 (800) FLOWERS" },
	{ "1", "us", "1" },
	{ "14", "us", "1 (4  )" },
	{ "141", "us", "1 (41 )" },
	{ "+1", "us", "+1" },
	{ "+14", "us", "+1 (4  )" },
	{ "+141", "us", "+1 (41 )" },
	{ "2", "us", "2" },
	{ "0301234", "us", "0301234" },
	{ "0301234567", "us", "0301234567" },
	{ "1234567890", "us", "1 (234) 567-890" },
	{ "800FLOWERS", "us", "(800) FLOWERS" },
	{ "FLOWERS", "us", "FLOWERS" },
	{ "555FLOW", "us", "555-FLOW" },
	{ "*675551234", "us", "*67 555-1234" },
	{ "*67 5551234", "us", "*67 555-1234" },
	{ "#31#", "us", "#31#" },
	{ "#31#4155552671", "us", "#31# (415) 555-2671" },
	{ "4155552671x", "us", "(415) 555-2671 x" },
	{ "4155552671 ext 12", "us", "4155552671ext12" },
	{ "5551234;99", "us", "555-1234;99" },
	{ "5551234#", "us", "(555) 123-4#" },
	{ "911,1", "us", "911,1" },
	{ "+", "us", "+" },
	{ ",", "us", "," },
	{ "4155552671", "ca", "(415) 555-2671" },
	{ "4155552671", "", "4155552671" },
	{ "someone@example.com", "us", "someoneexamplecom" },
	{ "not a number", "us", "notanumber" },
};

@interface Observer : NSObject
@property (nonatomic) int calls;
@end
@implementation Observer
- (void)note:(NSNotification *)note { self.calls++; }
@end

static void *handle;
static int failures;

static void *function(const char *name)
{
	void *address = dlsym(handle, name);
	if (!address) {
		printf("FAIL: %s is missing\n", name);
		failures++;
	}
	return address;
}

static void expect(const char *what, NSString *actual, NSString *expected)
{
	if (actual != expected && ![actual isEqual:expected]) {
		printf("FAIL: %s is %s, not %s\n", what, actual.description.UTF8String ?: "nil", expected.UTF8String ?: "nil");
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		handle = dlopen("/System/Library/PrivateFrameworks/TelephonyUtilities.framework/TelephonyUtilities", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}

		NSBundle *(*bundle)(void) = (NSBundle *(*)(void))function("TUBundle");
		if (bundle) expect("the last part of TUBundle's path", bundle().bundlePath.lastPathComponent, @"TelephonyUtilities.framework");

		NSString *(*key)(NSString *) = (NSString *(*)(NSString *))function("TUStringKeyForNetworkAndProduct");
		if (key) {
			expect("the key for CALL", key(@"CALL"), @"CALL_WIFI_MAC");
			expect("the key for nil", key(nil), @"(null)_WIFI_MAC");
		}

		NSString *(*format)(NSString *, NSString *) = (NSString *(*)(NSString *, NSString *))function("TUFormattedPhoneNumber");
		for (size_t i = 0; format && i < sizeof(formats) / sizeof(formats[0]); i++)
			expect(formats[i][0], format(@(formats[i][0]), @(formats[i][1])), formats[i][2] ? @(formats[i][2]) : nil);
		if (format) expect("the format without a country", format(@"5551234", nil), @"555-1234");
		if (format) expect("the format of nil", format(nil, @"us"), nil);
#ifdef DARLING
		if (format) expect("the fallback strips punctuation for empty country", format(@"(415) 555-2671", @""), @"4155552671");
		if (format) expect("the fallback strips punctuation for unknown country", format(@"(415) 555-2671", @"zz"), @"4155552671");
#endif

		NSString *region = [[NSLocale.currentLocale objectForKey:NSLocaleCountryCode] lowercaseString];
		NSString *(*home)(void) = (NSString *(*)(void))function("TUHomeCountryCode");
		if (home) expect("TUHomeCountryCode", home(), region);
		NSString *(*incoming)(id) = (NSString *(*)(id))function("TUCountryCodeForIncomingCall");
		if (incoming) {
			expect("the country without a call", incoming(nil), region);
			expect("the country for a non-call object", incoming([[NSObject alloc] init]), region);
		}

		void (*observe)(id, SEL, NSString *, id) = (void (*)(id, SEL, NSString *, id))function("TUAddLocalNSObserver");
		if (observe) {
			Observer *observer = [[Observer alloc] init];
			NSObject *sender = [[NSObject alloc] init];
			observe(observer, @selector(note:), @"DarlingTestNote", sender);
			[NSNotificationCenter.defaultCenter postNotificationName:@"DarlingTestNote" object:@"another sender"];
			[NSNotificationCenter.defaultCenter postNotificationName:@"DarlingTestNote" object:sender];
			if (observer.calls != 1) {
				printf("FAIL: the observer of one sender was called %d times\n", observer.calls);
				failures++;
			}
			[NSNotificationCenter.defaultCenter removeObserver:observer];
		}
		// What to pass to TUNumberToDial is not known: macOS crashes with a string or nil.
		id (*numberToDial)(id) = (id (*)(id))function("TUNumberToDial");
#ifdef DARLING
		if (numberToDial && numberToDial(nil) != nil) {
			printf("FAIL: TUNumberToDial(nil) is not nil\n");
			failures++;
		}
#else
		(void)numberToDial;
#endif

		for (NSString *name in @[@"_TUIsInternalInstall", @"_TUAssertShouldCrashApplication", @"TUCallScreeningRTTEnabled"]) {
			BOOL (*flag)(void) = (BOOL (*)(void))function(name.UTF8String);
#ifdef DARLING
			// These may depend on the Mac.
			if (flag && flag()) {
				printf("FAIL: %s is not NO\n", name.UTF8String);
				failures++;
			}
#else
			(void)flag;
#endif
		}
		puts(failures ? "FAILED" : "PASS");
		return failures != 0;
	}
}
