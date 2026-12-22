// CLLocation compares by identity: on macOS, two objects made from the same
// values are not equal and their hashes differ. -copy is not checked here; in
// Darling it returns the receiver.
#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static CLLocation *makeLocation(NSDate *timestamp)
{
	return [[[CLLocation alloc] initWithCoordinate:CLLocationCoordinate2DMake(1.5, -2.25)
	                                      altitude:3
	                            horizontalAccuracy:4
	                              verticalAccuracy:5
	                                     timestamp:timestamp] autorelease];
}

int main(void)
{
	@autoreleasepool {
		NSDate *timestamp = [NSDate dateWithTimeIntervalSinceReferenceDate:8];
		CLLocation *a = makeLocation(timestamp);
		CLLocation *b = makeLocation(timestamp);

		CHECK(a != b);
		CHECK([a isEqual:a]);
		CHECK(![a isEqual:b]);
		CHECK(![b isEqual:a]);
		CHECK(a.hash != b.hash);
	}
	printf("%s\n", g_failures ? "FAILED" : "ALL PASSED");
	return g_failures != 0;
}
