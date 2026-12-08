// CFLAGS: -framework Foundation -framework AddressBook
//
// kABHomePageProperty, the deprecated property key for a person's home web page.
// Checks that it is exposed via <AddressBook/AddressBook.h>, is a non-empty NSString,
// and is distinct from other property keys. The underlying string literal is GUESS-marked
// and unverified on macOS, so this test does not assert a specific runtime string value.
// Prints OK, or the failures with a non-zero exit status.
#import <AddressBook/AddressBook.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		NSString *value = kABHomePageProperty;

		if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
			printf("FAIL: kABHomePageProperty is nil, not an NSString, or empty\n");
			failures++;
		} else {
			for (NSString *other in @[ kABUIDProperty, kABEmailProperty, kABFirstNameProperty, kABLastNameProperty, kABNicknameProperty,
			                           kABOrganizationProperty, kABSuffixProperty, kABGroupNameProperty ]) {
				if ([value isEqualToString:other]) {
					printf("FAIL: kABHomePageProperty equals another property key (%s)\n", [other UTF8String]);
					failures++;
				}
			}
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
