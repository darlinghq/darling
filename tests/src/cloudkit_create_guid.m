// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* CKCreateGUID, which News names its content requests with, as it behaves on macOS 26.7.3. */
#import <CloudKit/CloudKit.h>
#include <stdio.h>

NSString *CKCreateGUID(void);

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	__weak NSString *gone;
	@autoreleasepool {
		NSString *first = CKCreateGUID(), *second = CKCreateGUID();
		gone = first;
		CHECK([first length] == 36 && [[NSUUID alloc] initWithUUIDString:first] != nil);
		CHECK([first isEqual:[first uppercaseString]]);
		CHECK(second != nil && ![first isEqual:second]);
		CHECK(gone != nil);
	}
	/* The caller does not own it. */
	CHECK(gone == nil);
	printf("%d failures\n", failures);
	return failures != 0;
}
