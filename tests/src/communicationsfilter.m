// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The items that CommunicationsFilter makes of phone numbers and email addresses. The frameworks are loaded by path.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>

static int failures;

#define expect(condition, ...) do { if (!(condition)) { printf("FAIL: " __VA_ARGS__); puts(""); failures++; } } while (0)

static BOOL shows(CFTypeRef item, NSString *key, NSString *value)
{
	NSString *pattern = [NSString stringWithFormat:@"\"?%@\"? = %@;", key, value];
	return [[(id)item description] rangeOfString:pattern options:NSRegularExpressionSearch].location != NSNotFound;
}

// For the message of a failed check. The text of macOS stays out of the output.
static const char *descriptionOf(CFTypeRef item)
{
#ifdef DARLING
	return [[(id)item description] UTF8String];
#else
	return "something else";
#endif
}

// The word that stands for the address. On macOS any word is right, but not an address.
#ifdef DARLING
#define hiddenWord @"hidden"
#else
#define hiddenWord @"[a-z]+"
#endif

static void checkItem(const char *what, CFTypeRef item, NSString *country)
{
	if (!item) {
		expect(0, "%s: no item", what);
		return;
	}
	BOOL phone = country != nil;
	expect(!strcmp(object_getClassName((id)item), "CommunicationFilterItem"), "%s: class %s", what, object_getClassName((id)item));
	expect(shows(item, @"__kCMFItemVersionKey", @"1") && shows(item, @"__kCMFItemTypeKey", phone ? @"0" : @"1")
		&& shows(item, phone ? @"__kCMFItemPhoneNumberUnformattedKey" : @"__kCMFItemEmailUnformattedKey", hiddenWord)
		&& (!phone || shows(item, @"__kCMFItemPhoneNumberCountryCodeKey", country)),
		"%s should be %s, but is %s", what, phone ? "a phone number" : "an email address", descriptionOf(item));
}

// NULL is an email address, and "home" stands for the region of the locale.
static const struct { const char *string, *country; } strings[] = {
	{ "", NULL },
	{ "someone@example.com", NULL },
	{ "SomeOne@Example.com", NULL },
	{ "not a number", NULL },
	{ "4155552671", "home" },
	{ "+14155552671", "us" },
	{ "(415) 555-2671", "home" },
	{ "02079460958", "home" },
	{ "+442079460958", "gb" },
	{ "+4930901820", "de" },
	{ "0044301234567", "home" },
	{ "911", "home" },
	{ "*67", "home" },
	{ "#31#", "home" },
	{ "4155552671,,99", "home" },
	{ "1.5", "home" },
	{ "10/12", "home" },
	{ "1", NULL },
	{ "+", NULL },
	{ "a1", NULL },
	{ "1@b", NULL },
	{ "12@34", NULL },
	{ "abc 123", NULL },
	{ "+44 FLOWERS", NULL },
	{ "555-FLOWERS", NULL },
	{ "4155552671x12", NULL },
};

static const struct { const char *a, *b; BOOL equal; } pairs[] = {
	{ "someone@example.com", "nobody@example.com", NO },
	{ "someone@example.com", "SomeOne@Example.com", YES },
	{ "+14155552671", "+14155552672", NO },
	{ "+14155552671", "+1 (415) 555-2671", YES },
	{ "+14155552671", "+442079460958", NO },
};

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library = dlopen("/System/Library/PrivateFrameworks/CommunicationsFilter.framework/CommunicationsFilter", RTLD_NOW);
	void *numbers = dlopen("/System/Library/PrivateFrameworks/CorePhoneNumbers.framework/CorePhoneNumbers", RTLD_NOW);
	CFTypeRef (*createNumber)(CFAllocatorRef, CFStringRef, CFStringRef) = numbers ? dlsym(numbers, "CFPhoneNumberCreate") : NULL;
	CFTypeRef (*fromEmail)(CFStringRef) = library ? dlsym(library, "CMFItemCreateWithEmailAddress") : NULL;
	CFTypeRef (*fromPhone)(CFTypeRef) = library ? dlsym(library, "CMFItemCreateWithPhoneNumber") : NULL;
	CFTypeRef (*fromString)(CFStringRef) = library ? dlsym(library, "CreateCMFItemFromString") : NULL;
	NSString **updated = library ? dlsym(library, "CMFSyncAgentBlockListUpdated") : NULL;
	if (!createNumber || !fromEmail || !fromPhone || !fromString || !updated || !dlsym(library, "CMFBlockListAddItemForAllServices")) {
		puts("FAIL: a framework or a name is missing");
		return 1;
	}
	expect([*updated isEqualToString:@"CMFSyncAgentBlockListUpdated"], "CMFSyncAgentBlockListUpdated is %s", [*updated UTF8String]);

	NSString *home = [[[NSLocale currentLocale] objectForKey:NSLocaleCountryCode] lowercaseString];
	if (![[NSLocale ISOCountryCodes] containsObject:[home uppercaseString]]) home = @"us";
	expect(!fromString(NULL), "no string gives no item");
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *string = [NSString stringWithUTF8String:strings[i].string];
		CFTypeRef item = fromString((CFStringRef)string), again = fromString((CFStringRef)string);
		NSString *country = strings[i].country ? [NSString stringWithUTF8String:strings[i].country] : nil;
		checkItem([[NSString stringWithFormat:@"string \"%@\"", string] UTF8String], item, [country isEqualToString:@"home"] ? home : country);
		expect(item && again && item != again && CFEqual(item, again), "two items of \"%s\" are equal, but not the same", strings[i].string);
	}

	checkItem("email address", fromEmail(CFSTR("someone@example.com")), nil);
	checkItem("email address that is a number", fromEmail(CFSTR("4155552671")), nil);
	checkItem("us number", fromPhone(createNumber(NULL, CFSTR("4155552671"), CFSTR("us"))), @"us");
	checkItem("gb number", fromPhone(createNumber(NULL, CFSTR("02079460958"), CFSTR("gb"))), @"gb");
	for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
		CFTypeRef a = fromString((CFStringRef)[NSString stringWithUTF8String:pairs[i].a]), b = fromString((CFStringRef)[NSString stringWithUTF8String:pairs[i].b]);
		expect(a && b && !CFEqual(a, b) == !pairs[i].equal && (!pairs[i].equal || CFHash(a) == CFHash(b)), "\"%s\" and \"%s\" should %sbe equal", pairs[i].a, pairs[i].b, pairs[i].equal ? "" : "not ");
	}
	NSMutableString *address = [NSMutableString stringWithString:@"someone@example.com"];
	CFTypeRef item = fromEmail((CFStringRef)address);
	[address appendString:@".invalid"];
	expect(CFEqual(item, fromEmail(CFSTR("someone@example.com"))), "an item keeps its address when the string changes");
	expect(!CFEqual(fromEmail(NULL), fromEmail(NULL)), "items without an address are not equal");
	expect(!CFEqual(fromEmail(CFSTR("4155552671")), fromString(CFSTR("4155552671"))), "an email address is no phone number");
	puts(failures ? "FAILED" : "PASS");
	[pool release];
	return failures != 0;
}
