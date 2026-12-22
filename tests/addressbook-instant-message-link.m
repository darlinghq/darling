// CFLAGS: -framework Foundation -framework AddressBook
//
// Adium's binding (darlinghq/darling#1666): a binary linked two-level against AddressBook that references
// kABAIMInstantProperty directly. dyld must bind it to AddressBook. Value from a black-box probe on macOS 26.1.
#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString *const kABAIMInstantProperty;

int main(void)
{
	@autoreleasepool {
		if (![kABAIMInstantProperty isEqualToString:@"AIMInstant"]) {
			printf("FAIL: kABAIMInstantProperty is %s\n", [kABAIMInstantProperty UTF8String]);
			return 1;
		}
	}
	printf("OK\n");
	return 0;
}
