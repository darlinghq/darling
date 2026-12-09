// CFLAGS: -framework Foundation -framework AddressBook
//
// kABHomePageProperty, the deprecated property key for a person's home web page.
// Checks that it is exposed via <AddressBook/AddressBook.h>, is a non-empty NSString,
// and is distinct from other property keys. Its value is "HomePage" on macOS 26.7.3 and 10.14.4
// (read from the exported constant).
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
			if (![value isEqualToString:@"HomePage"]) {
				printf("FAIL: kABHomePageProperty is %s, expected HomePage\n", [value UTF8String]);
				failures++;
			}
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
