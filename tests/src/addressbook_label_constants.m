// CFLAGS: -framework Foundation -framework AddressBook
//
// AddressBook label constants (kABHomeLabel and relatives). Values are from a black-box probe on
// macOS 26.1 (public symbols, dlsym/NSLog). Prints OK, or the failures with a non-zero exit status.
#import <AddressBook/AddressBook.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(name, expected) do { \
	if (![name isEqualToString:expected]) { \
		printf("FAIL: " #name " is %s, expected %s\n", [name UTF8String], [expected UTF8String]); \
		failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		CHECK(kABHomeLabel, @"_$!<Home>!$_");
		CHECK(kABWorkLabel, @"_$!<Work>!$_");
		CHECK(kABOtherLabel, @"_$!<Other>!$_");
		CHECK(kABHomePageLabel, @"_$!<HomePage>!$_");
		CHECK(kABAnniversaryLabel, @"_$!<Anniversary>!$_");
		CHECK(kABAssistantLabel, @"_$!<Assistant>!$_");
		CHECK(kABFatherLabel, @"_$!<Father>!$_");
		CHECK(kABMotherLabel, @"_$!<Mother>!$_");
		CHECK(kABParentLabel, @"_$!<Parent>!$_");
		CHECK(kABBrotherLabel, @"_$!<Brother>!$_");
		CHECK(kABSisterLabel, @"_$!<Sister>!$_");
		CHECK(kABChildLabel, @"_$!<Child>!$_");
		CHECK(kABFriendLabel, @"_$!<Friend>!$_");
		CHECK(kABSpouseLabel, @"_$!<Spouse>!$_");
		CHECK(kABPartnerLabel, @"_$!<Partner>!$_");
		CHECK(kABManagerLabel, @"_$!<Manager>!$_");
		CHECK(kABEmailHomeLabel, @"_$!<Home>!$_");
		CHECK(kABEmailWorkLabel, @"_$!<Work>!$_");
		CHECK(kABAddressHomeLabel, @"_$!<Home>!$_");
		CHECK(kABAddressWorkLabel, @"_$!<Work>!$_");
		CHECK(kABPhoneHomeLabel, @"_$!<Home>!$_");
		CHECK(kABPhoneWorkLabel, @"_$!<Work>!$_");
		CHECK(kABPhoneMobileLabel, @"_$!<Mobile>!$_");
		CHECK(kABPhoneMainLabel, @"_$!<Main>!$_");
		CHECK(kABPhoneiPhoneLabel, @"iPhone");
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
