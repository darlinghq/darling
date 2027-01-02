// CFLAGS: -framework Foundation
//
// AddressBook instant-message constants (kABAIMInstantProperty, kABInstantMessageService* and relatives).
// Values are from a black-box probe on macOS 26.1. Each symbol is looked up with dlsym in the AddressBook
// image, as a two-level binding (Adium) does. Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const struct { const char *name; NSString *value; } expected[] = {
	{ "kABAIMInstantProperty", @"AIMInstant" },
	{ "kABICQInstantProperty", @"ICQInstant" },
	{ "kABJabberInstantProperty", @"JabberInstant" },
	{ "kABMSNInstantProperty", @"MSNInstant" },
	{ "kABYahooInstantProperty", @"YahooInstant" },
	{ "kABAIMHomeLabel", @"_$!<Home>!$_" },
	{ "kABAIMWorkLabel", @"_$!<Work>!$_" },
	{ "kABICQHomeLabel", @"_$!<Home>!$_" },
	{ "kABICQWorkLabel", @"_$!<Work>!$_" },
	{ "kABJabberHomeLabel", @"_$!<Home>!$_" },
	{ "kABJabberWorkLabel", @"_$!<Work>!$_" },
	{ "kABMSNHomeLabel", @"_$!<Home>!$_" },
	{ "kABMSNWorkLabel", @"_$!<Work>!$_" },
	{ "kABYahooHomeLabel", @"_$!<Home>!$_" },
	{ "kABYahooWorkLabel", @"_$!<Work>!$_" },
	{ "kABAIMMobileMeLabel", @"MobileMe" },
	{ "kABInstantMessageUsernameKey", @"InstantMessageUsername" },
	{ "kABInstantMessageServiceKey", @"InstantMessageService" },
	{ "kABInstantMessageServiceAIM", @"AIMInstant" },
	{ "kABInstantMessageServiceFacebook", @"FacebookInstant" },
	{ "kABInstantMessageServiceGaduGadu", @"GaduGaduInstant" },
	{ "kABInstantMessageServiceGoogleTalk", @"GoogleTalkInstant" },
	{ "kABInstantMessageServiceICQ", @"ICQInstant" },
	{ "kABInstantMessageServiceJabber", @"JabberInstant" },
	{ "kABInstantMessageServiceMSN", @"MSNInstant" },
	{ "kABInstantMessageServiceQQ", @"QQInstant" },
	{ "kABInstantMessageServiceSkype", @"SkypeInstant" },
	{ "kABInstantMessageServiceYahoo", @"YahooInstant" }
};

int main(void)
{
	int failures = 0;
	void *h = dlopen("/System/Library/Frameworks/AddressBook.framework/AddressBook", RTLD_NOW);
	if (!h) {
		printf("FAIL: dlopen: %s\n", dlerror());
		return 1;
	}
	@autoreleasepool {
		for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
			NSString *const *p = dlsym(h, expected[i].name);
			if (!p) {
				printf("FAIL: %s not exported\n", expected[i].name);
				failures++;
			} else if (![*p isEqualToString:expected[i].value] || [*p length] != [expected[i].value length]) {
				printf("FAIL: %s is %s, expected %s\n", expected[i].name, [*p UTF8String], [expected[i].value UTF8String]);
				failures++;
			}
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
