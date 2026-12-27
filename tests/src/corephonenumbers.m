// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Results of the C functions of CorePhoneNumbers, as on macOS 26.7.3.
// Build on a Mac: clang corephonenumbers.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

// The number, its country and the text in the styles 0 to 3
static const char *const styles[][6] = {
	{ "5551234", "us", "5551234", "555-1234", NULL, NULL },
	{ "911", "us", "911", "911", NULL, NULL },
	{ "415555", "us", "415555", "415-555", NULL, NULL },
	{ "4155552671", "us", "4155552671", "(415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "4155552671", "US", "4155552671", "(415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "4155552671", "ca", "4155552671", "(415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "(415) 555-2671", "us", "4155552671", "(415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "14155552671", "us", "14155552671", "1 (415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "+14155552671", "gb", "+14155552671", "+1 (415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "+1 415", "us", "+1415", "+1 (415)", "+1415", "+1 (415)" },
	{ "4155552671x12", "us", "4155552671x12", "(415) 555-2671 x12", NULL, NULL },
	{ "4155552671,,99", "us", "4155552671,,99", "(415) 555-2671,,99", "+14155552671,,99", "+1 (415) 555-2671,,99" },
	{ "*674155552671", "us", "*674155552671", "*67 (415) 555-2671", "+14155552671", "+1 (415) 555-2671" },
	{ "#31#5551234", "us", "#31#5551234", "#31# 555-1234", NULL, NULL },
	{ "1-800-FLOWERS", "us", "1800FLOWERS", "1 (800) FLOWERS", "+18003569377", "+1 (800) 356-9377" },
	{ "+1-800-FLOWERS", "us", "+1800FLOWERS", "+1 (800) FLOWERS", "+1800FLOWERS", "+1 (800) FLOWERS" },
	{ "someone@example.com", "us", "someoneexamplecom", "someoneexamplecom", NULL, NULL },
	{ "+", "us", "+", "+", "+", "+" },
	{ "14", "us", "14", "1 (4  )", NULL, NULL },
	{ "555FLOW", "us", "555FLOW", "555-FLOW", NULL, NULL },
	{ "*675551234", "us", "*675551234", "*67 555-1234", NULL, NULL },
	{ "41555526711", "us", "41555526711", "41555526711", NULL, NULL },
	{ "0301234567", "us", "0301234567", "0301234567", NULL, NULL },
	{ "", "us", "", "", NULL, NULL },
};

static const char *const countries[][2] = {
	{ "+1", "us" }, { "+14165551234", "us" }, { "+1 (415) 555-2671", "us" }, { "+44", "gb" }, { "+44 20 7946 0958", "gb" },
	{ "+7", "ru" }, { "+390612345678", "it" }, { "+37912345678", "va" }, { "+358401234567", "fi" }, { "+212612345678", "ma" },
	{ "+61212345678", "au" }, { "+819012345678", "jp" }, { "+886212345678", "tw" }, { "+85221234567", "hk" },
	{ "+8613812345678", "cn" }, { "+5511912345678", "br" }, { "+5215512345678", "mx" }, { "+49301234567", "de" },
	{ "+33142685300", "fr" }, { "+2471234", "ac" }, { "+4", NULL }, { "+0", NULL }, { "+999123", NULL }, { "442079460958", NULL }, { "911", NULL },
	{ "", NULL },
};

static const struct pair {
	const char *a, *countryA, *b, *countryB;
	int equal;
} pairs[] = {
	{ "4155552671", "us", "(415) 555-2671", "us", 1 },
	{ "4155552671", "us", "4155552671", "ca", 1 },
	{ "4155552671", "us", "+14155552671", "us", 1 },
	{ "4155552671", "us", "5551234", "us", 0 },
	{ "5551234", "us", "555-1234", "us", 1 },
	{ "5551234", "us", "5551234", "ca", 1 },
	{ "5551234", "us", "5551234", "gb", 0 },
	{ "02079460958", "gb", "02079460958", "de", 0 },
	{ "0044301234567", "gb", "0044301234567", "us", 0 },
	{ "911", "us", "911", "gb", 0 },
	{ "", "us", "", "gb", 1 },
	{ "1-800-FLOWERS", "us", "18003569377", "us", 1 },
	{ "+1-800-FLOWERS", "us", "1-800-FLOWERS", "us", 1 },
	{ "*674155552671", "us", "4155552671", "us", 1 },
	{ "4155552671,,99", "us", "4155552671", "us", 0 },
	{ "4155552671x12", "us", "4155552671x13", "us", 0 },
	{ "4155552671x12", "us", "4155552671x12", "ca", 1 },
};

static int failures;

static NSString *string(const char *text)
{
	return text ? @(text) : nil;
}

static void expect(const char *what, const char *input, CFTypeRef actual, const char *expected)
{
	NSString *text = (__bridge NSString *)actual;
	if (text != string(expected) && ![text isEqual:string(expected)]) {
		printf("FAIL: %s of \"%s\" is %s, not %s\n", what, input, text.description.UTF8String ?: "nil", expected ?: "nil");
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		void *handle = dlopen("/System/Library/PrivateFrameworks/CorePhoneNumbers.framework/CorePhoneNumbers", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}
		CFTypeRef (*create)(CFAllocatorRef, CFStringRef, CFStringRef) = (CFTypeRef (*)(CFAllocatorRef, CFStringRef, CFStringRef))dlsym(handle, "CFPhoneNumberCreate");
		CFTypeRef (*style)(CFAllocatorRef, CFTypeRef, CFIndex) = (CFTypeRef (*)(CFAllocatorRef, CFTypeRef, CFIndex))dlsym(handle, "CFPhoneNumberCreateString");
		CFTypeRef (*formatted)(CFTypeRef) = (CFTypeRef (*)(CFTypeRef))dlsym(handle, "CFPhoneNumberCopyFormattedRepresentation");
		CFTypeRef (*unformatted)(CFTypeRef) = (CFTypeRef (*)(CFTypeRef))dlsym(handle, "CFPhoneNumberCopyUnformattedRepresentation");
		CFTypeRef (*guess)(CFStringRef) = (CFTypeRef (*)(CFStringRef))dlsym(handle, "PNCopyBestGuessCountryCodeForNumber");
		if (!create || !style || !formatted || !unformatted || !guess) {
			puts("FAIL: a function is missing");
			return 1;
		}

		for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); i++) {
			const char *const *row = styles[i];
			CFTypeRef number = create(NULL, (__bridge CFStringRef)@(row[0]), (__bridge CFStringRef)@(row[1]));
			if (!number) {
				printf("FAIL: no number for \"%s\"\n", row[0]);
				failures++;
				continue;
			}
			expect("style 0", row[0], style(NULL, number, 0), row[2]);
			expect("style 1", row[0], style(NULL, number, 1), row[3]);
			expect("style 2", row[0], style(NULL, number, 2), row[4]);
			expect("style 3", row[0], style(NULL, number, 3), row[5]);
			expect("style 4", row[0], style(NULL, number, 4), row[2]);
			expect("style 5", row[0], style(NULL, number, 5), row[3]);
			expect("the unformatted text", row[0], unformatted(number), row[2]);
			expect("the formatted text", row[0], formatted(number), row[3]);
			expect("the description", row[0], (__bridge CFTypeRef)[(__bridge id)number description], row[3]);
			CFRelease(number);
		}
		// Only the unformatted style: the spaces of the formatted ones differ between macOS and Darling.
		CFTypeRef letters = create(NULL, CFSTR("+44FLOWERS"), CFSTR("us"));
		expect("style 2", "+44FLOWERS", style(NULL, letters, 2), "+443569377");
		CFRelease(letters);

		for (size_t i = 0; i < sizeof(countries) / sizeof(countries[0]); i++)
			expect("the country", countries[i][0], guess((__bridge CFStringRef)@(countries[i][0])), countries[i][1]);
		expect("the country", "nil", guess(NULL), NULL);

		expect("the text", "nil", style(NULL, NULL, 1), NULL);
		expect("a number", "nil", create(NULL, NULL, CFSTR("us")), NULL);
		expect("a number without a country", "4155552671", create(NULL, CFSTR("4155552671"), NULL), NULL);
		expect("a number with an empty country", "4155552671", create(NULL, CFSTR("4155552671"), CFSTR("")), NULL);
		expect("a number with an unknown country", "4155552671", create(NULL, CFSTR("4155552671"), CFSTR("zz")), NULL);

		for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
			const struct pair *pair = &pairs[i];
			CFTypeRef a = create(NULL, (__bridge CFStringRef)@(pair->a), (__bridge CFStringRef)@(pair->countryA));
			CFTypeRef b = create(NULL, (__bridge CFStringRef)@(pair->b), (__bridge CFStringRef)@(pair->countryB));
			if (!CFEqual(a, b) != !pair->equal || (pair->equal && CFHash(a) != CFHash(b))) {
				printf("FAIL: \"%s\" (%s) and \"%s\" (%s) should %sbe equal\n", pair->a, pair->countryA, pair->b, pair->countryB, pair->equal ? "" : "not ");
				failures++;
			}
			CFRelease(a);
			CFRelease(b);
		}
		puts(failures ? "FAILED" : "PASS");
		return failures != 0;
	}
}
