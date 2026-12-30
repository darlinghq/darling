// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of the private framework IDS that programs import, and how it turns addresses into destinations and back, as on
// macOS 26.7.3 with a home country in North America. Build on a Mac: clang ids_addresses.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *function, *input, *output; } cases[] = {
	{ "IDSCopyIDForPhoneNumber", "+14155550123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "4155550123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "(415) 555-0123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "911", "tel:911" },
	{ "IDSCopyIDForPhoneNumber", "tel:+14155550123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "tel:(415) 555-0123", "tel:(415) 555-0123" },
	{ "IDSCopyIDForPhoneNumber", "TEL:+14155550123", "tel:TEL+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "mailto:a@example.com", "tel:mailtoaexamplecom" },
	{ "IDSCopyIDForPhoneNumber", "", NULL },
	{ "IDSCopyIDForPhoneNumber", "x", "tel:x" },
	{ "IDSCopyIDForPhoneNumber", "+442079460958", "tel:+442079460958" },
	{ "IDSCopyIDForPhoneNumber", "14155550123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "0301234567", "tel:0301234567" },
	{ "IDSCopyIDForPhoneNumber", "0114915112345678", "tel:+4915112345678" },
	{ "IDSCopyIDForPhoneNumber", "4155550123,,99", "tel:+14155550123,,99" },
	{ "IDSCopyIDForPhoneNumber", "#31#4155550123", "tel:+14155550123" },
	{ "IDSCopyIDForPhoneNumber", "1800FLOWERS", "tel:+18003569377" },
	{ "IDSCopyIDForPhoneNumber", "12345", "tel:12345" },
	{ "IDSCopyIDForPhoneNumber", "/", "tel:" },
	{ "IDSCopyIDForEmailAddress", "a@example.com", "mailto:a@example.com" },
	{ "IDSCopyIDForEmailAddress", "A.B@Example.COM", "mailto:a.b@example.com" },
	{ "IDSCopyIDForEmailAddress", "mailto:A.B@Example.COM", "mailto:a.b@example.com" },
	{ "IDSCopyIDForEmailAddress", "MAILTO:a@example.com", "mailto:a@example.com" },
	{ "IDSCopyIDForEmailAddress", "", NULL },
	{ "IDSCopyIDForEmailAddress", " a@example.com ", "mailto: a@example.com " },
	{ "IDSCopyIDForEmailAddress", "tel:+14155550123", "mailto:tel:+14155550123" },
	{ "IDSCopyIDForEmailAddress", "TEL:+14155550123", "mailto:tel:+14155550123" },
	{ "IDSCopyIDForEmailAddress", "+14155550123", "mailto:+14155550123" },
	{ "IDSCopyIDForEmailAddress", "token:abc/mailto:a@example.com", "mailto:token:abc/mailto:a@example.com" },
	{ "IDSCopyRawAddressForDestination", "a@example.com", "a@example.com" },
	{ "IDSCopyRawAddressForDestination", "mailto:A.B@Example.COM", "A.B@Example.COM" },
	{ "IDSCopyRawAddressForDestination", "MAILTO:a@example.com", "a@example.com" },
	{ "IDSCopyRawAddressForDestination", "tel:(415) 555-0123", "(415) 555-0123" },
	{ "IDSCopyRawAddressForDestination", "TEL:+14155550123", "+14155550123" },
	{ "IDSCopyRawAddressForDestination", "tel:", "" },
	{ "IDSCopyRawAddressForDestination", "", "" },
	{ "IDSCopyRawAddressForDestination", "device:1234", "1234" },
	{ "IDSCopyRawAddressForDestination", "group:12", "12" },
	{ "IDSCopyRawAddressForDestination", "pseud:abc", "pseud:abc" },
	{ "IDSCopyRawAddressForDestination", "urn:biz:123", "urn:biz:123" },
	{ "IDSCopyRawAddressForDestination", "token:abc", NULL },
	{ "IDSCopyRawAddressForDestination", "token:abc/tel:+14155550123", "+14155550123" },
	{ "IDSCopyRawAddressForDestination", "token:abc/mailto:a@example.com/mailto:b@example.com", "a@example.com/mailto:b@example.com" },
	{ "IDSCopyRawAddressForDestination", "self-token:abc/mailto:a@example.com", "a@example.com" },
	{ "IDSCopyRawAddressForDestination", "device:1234/mailto:a@example.com", "1234/mailto:a@example.com" },
	{ "IDSCopyRawAddressForDestination", "abc/def", "abc/def" },
};

static const char *const stringFunctions[] = {
	"IDSCopyIDForPhoneNumber",
	"IDSCopyIDForEmailAddress",
	"IDSCopyRawAddressForDestination",
};

static const char *const strings[][2] = {
	{ "IDSSendMessageOptionEncryptPayloadKey", "IDSSendMessageOptionEncryptPayload" },
	{ "IDSServiceAvailabilityDidChangeNotification", "__IDSServiceAvailabilityDidChangeNotification" },
};

int main(void)
{
	@autoreleasepool {
		void *ids = dlopen("/System/Library/PrivateFrameworks/IDS.framework/IDS", RTLD_NOW);
		int failures = 0;

		if (!ids) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}
		NSString *region = [[NSLocale currentLocale] objectForKey:NSLocaleCountryCode];
		if (![[NSLocale ISOCountryCodes] containsObject:region]) region = @"US";
		BOOL northAmerica = [region isEqualToString:@"US"] || [region isEqualToString:@"CA"];
		if (!northAmerica) puts("SKIP: the phone numbers, they need a home country in North America");

		for (size_t i = 0; i < sizeof(stringFunctions) / sizeof(stringFunctions[0]); i++) {
			CFStringRef (*function)(CFStringRef) = (CFStringRef (*)(CFStringRef))dlsym(ids, stringFunctions[i]);
			if (!function) {
				printf("FAIL: %s is missing\n", stringFunctions[i]);
				failures++;
				continue;
			}
			CFStringRef nullOut = function(NULL);
			if (nullOut) {
				printf("FAIL: %s(NULL) is not NULL\n", stringFunctions[i]);
				CFRelease(nullOut);
				failures++;
			}
		}

		for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
			if (!northAmerica && !strcmp(cases[i].function, "IDSCopyIDForPhoneNumber")) continue;
			CFStringRef (*function)(CFStringRef) = (CFStringRef (*)(CFStringRef))dlsym(ids, cases[i].function);
			CFStringRef input = CFStringCreateWithCString(NULL, cases[i].input, kCFStringEncodingUTF8);
			CFStringRef output = function ? function(input) : NULL;
			const char *text = output ? [(__bridge NSString *)output UTF8String] : (function ? NULL : "missing");
			if (text && cases[i].output ? strcmp(text, cases[i].output) : text != cases[i].output) {
				printf("FAIL: %s(%s) is %s, not %s\n", cases[i].function, cases[i].input, text ? text : "NULL",
					cases[i].output ? cases[i].output : "NULL");
				failures++;
			}
			if (output) CFRelease(output);
			CFRelease(input);
		}
		for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
			NSString *const __unsafe_unretained *value = (NSString *const __unsafe_unretained *)dlsym(ids, strings[i][0]);
			const char *text = (value && *value) ? [*value UTF8String] : "missing";
			if (!text || strcmp(text, strings[i][1])) {
				printf("FAIL: %s is %s\n", strings[i][0], text ? text : "NULL");
				failures++;
			}
		}

		CFStringRef (*account)(CFTypeRef) = (CFStringRef (*)(CFTypeRef))dlsym(ids, "IDSCopyIDForAccount");
		CFStringRef accNull = account ? account(NULL) : NULL;
		if (!accNull || !CFEqual(accNull, CFSTR("____--SENTINEL--SELF--ALIAS--V0--____"))) {
			puts("FAIL: IDSCopyIDForAccount(NULL)");
			failures++;
		}
		if (accNull) CFRelease(accNull);
		CFStringRef (*device)(CFTypeRef) = (CFStringRef (*)(CFTypeRef))dlsym(ids, "IDSCopyForDevice");
		CFStringRef devNull = device ? device(NULL) : NULL;
		if (!device || devNull) {
			puts("FAIL: IDSCopyForDevice(NULL)");
			if (devNull) CFRelease(devNull);
			failures++;
		}
#ifdef DARLING
		CFStringRef accObj = account ? account((__bridge CFTypeRef)@"x") : NULL;
		if (accObj) {
			puts("FAIL: IDSCopyIDForAccount(non-NULL) should be NULL");
			CFRelease(accObj);
			failures++;
		}
		CFStringRef devObj = device ? device((__bridge CFTypeRef)@"x") : NULL;
		if (devObj) {
			puts("FAIL: IDSCopyForDevice(non-NULL) should be NULL");
			CFRelease(devObj);
			failures++;
		}
#endif
		for (int i = 0; i < 2; i++) {
			const char *name = i ? "IDSService" : "IDSBatchIDQueryController";
			Class cls = objc_getClass(name);
			if (!cls || class_getSuperclass(cls) != [NSObject class]) {
				printf("FAIL: the class %s\n", name);
				failures++;
				continue;
			}
#ifdef DARLING
			id inst = [[cls alloc] init];
			id (*send)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
			if (!inst || send(inst, sel_registerName("darlingUnknownSelector")) != nil) {
				printf("FAIL: stub forwarding for %s\n", name);
				failures++;
			}
			[inst release];
#endif
		}
		puts(failures ? "FAILED" : "PASS");
		return failures != 0;
	}
}
