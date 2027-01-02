// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* +[CKInternalError errorWithCode:format:], as it behaves on macOS 26.7.3: an NSError with the formatted text. */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface NSObject (InternalError)
+ (NSError *)errorWithCode:(NSInteger)code format:(NSString *)format, ...;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		Class class = objc_getClass("CKInternalError");
		CHECK([class isSubclassOfClass:[NSError class]] && [class isSubclassOfClass:objc_getClass("CKPrettyError")]);
		NSError *error = [class errorWithCode:1002 format:@"text %d %@", 7, @"x"];
		CHECK([error isMemberOfClass:class]);
		// Programs bind to the symbol of the domain.
		NSString *__unsafe_unretained *domain = (NSString *__unsafe_unretained *)dlsym(RTLD_DEFAULT, "CKInternalErrorDomain");
		CHECK(domain && [*domain isEqual:@"CKInternalErrorDomain"] && [error.domain isEqual:*domain]);
		CHECK([error.domain isEqual:@"CKInternalErrorDomain"] && error.code == 1002);
		CHECK([error.localizedDescription isEqual:@"text 7 x"]);
		CHECK([error.userInfo isEqual:@{ NSLocalizedDescriptionKey : @"text 7 x", @"CKErrorDescription" : @"text 7 x" }]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
