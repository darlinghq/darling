// CFLAGS: -fobjc-arc -framework Foundation -framework Accounts -F/System/Library/PrivateFrameworks -framework AppleMediaServices
/* The default account store, and the stores that AppleMediaServices keeps for each media type. Expected values: macOS 26.7.3. */
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface ACAccountStore : NSObject
+ (id)defaultStore;
+ (id)ams_sharedAccountStore;
+ (id)ams_sharedAccountStoreForMediaType:(NSString *)mediaType;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK([[ACAccountStore defaultStore] isKindOfClass:[ACAccountStore class]] && [ACAccountStore defaultStore] == [ACAccountStore defaultStore]);
		ACAccountStore *one = [ACAccountStore ams_sharedAccountStoreForMediaType:@"one"];
		CHECK([one isKindOfClass:[ACAccountStore class]] && one == [ACAccountStore ams_sharedAccountStoreForMediaType:[@"on" stringByAppendingString:@"e"]]);
		CHECK([ACAccountStore ams_sharedAccountStoreForMediaType:@""] != [ACAccountStore ams_sharedAccountStore]);
		CHECK(one != [ACAccountStore ams_sharedAccountStoreForMediaType:@"two"] && one != [ACAccountStore defaultStore]);
		CHECK([ACAccountStore ams_sharedAccountStore] == [ACAccountStore ams_sharedAccountStoreForMediaType:nil] && [ACAccountStore ams_sharedAccountStore] != [ACAccountStore defaultStore]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
