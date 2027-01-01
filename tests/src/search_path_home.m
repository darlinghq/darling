// CFLAGS: -fobjc-arc -framework Foundation
/* Search path directory 103, which no public header has, is the user's home directory on macOS 26.7.3.
 * BiomeFoundation takes the first of its paths without looking whether there is one. */
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)
#define PATHS(directory, domains, expand) NSSearchPathForDirectoriesInDomains((NSSearchPathDirectory)(directory), (domains), (expand))

int main(void)
{
	@autoreleasepool {
		NSArray *home = @[ NSHomeDirectory() ];
		CHECK([PATHS(103, NSUserDomainMask, YES) isEqual:home]);
		CHECK([PATHS(103, NSUserDomainMask, NO) isEqual:@[ @"~" ]]);
		CHECK([PATHS(103, NSAllDomainsMask, YES) isEqual:home]);
		CHECK([PATHS(103, 1 << 16, NO) isEqual:@[ @"~" ]] && PATHS(103, 1 << 16, YES).count == 1); // the account's own home
		CHECK(PATHS(103, NSLocalDomainMask | NSNetworkDomainMask | NSSystemDomainMask, YES).count == 0);
		CHECK(PATHS(104, NSAllDomainsMask, YES).count == 0);

		NSString *library = [NSHomeDirectory() stringByAppendingPathComponent:@"Library"];
		CHECK([PATHS(NSLibraryDirectory, NSUserDomainMask, YES) isEqual:@[ library ]]);
		CHECK([PATHS(NSAllLibrariesDirectory, NSUserDomainMask, NO) isEqual:@[ @"~/Library", @"~/Developer" ]]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
