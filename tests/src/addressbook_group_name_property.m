// CFLAGS: -framework Foundation -framework AddressBook
// Copyright (C) 2026 fr4nck
//
// kABGroupNameProperty, the property key of the name of an address book group. The documentation gives no string value: this
// test pins the value the exported constant has on macOS 26.7.3 and 10.14.4 ("GroupName") and checks that it is a non-empty
// NSString that differs from the person property keys.
// Prints OK, or the failures with a non-zero exit status.
#import <AddressBook/ABGlobals.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		NSString *value = kABGroupNameProperty;

		if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
			printf("FAIL: kABGroupNameProperty is nil, not an NSString or empty\n");
			failures++;
		} else {
			if (![value isEqualToString:@"GroupName"]) {
				printf("FAIL: kABGroupNameProperty is '%s'\n", [value UTF8String]);
				failures++;
			}
			for (NSString *other in @[ kABUIDProperty, kABEmailProperty, kABFirstNameProperty, kABLastNameProperty, kABNicknameProperty,
			                           kABOrganizationProperty, kABSuffixProperty ]) {
				if ([value isEqualToString:other]) {
					printf("FAIL: kABGroupNameProperty equals a person property key (%s)\n", [other UTF8String]);
					failures++;
				}
			}
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
