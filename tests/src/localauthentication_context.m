// CFLAGS: -framework Foundation -framework LocalAuthentication -framework Security
//
// LAContext (LocalAuthentication). The contract part follows the public documentation and was not
// run on macOS; build it there with -DCONTRACT_ONLY, which leaves out what states Darling's choices.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures;

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

#ifndef CONTRACT_ONLY
static int trackersDeallocated;

@interface Tracker : NSObject
@end

@implementation Tracker
- (void)dealloc
{
	trackersDeallocated++;
	[super dealloc];
}
@end
#endif

static void contractChecks(void)
{
	static const char *const selectors[] = {
		"localizedFallbackTitle", "setLocalizedFallbackTitle:",
		"localizedCancelTitle", "setLocalizedCancelTitle:",
		"maxBiometryFailures", "setMaxBiometryFailures:",
		"touchIDAuthenticationAllowableReuseDuration", "setTouchIDAuthenticationAllowableReuseDuration:",
		"evaluatedPolicyDomainState",
	};

	// Darling forwards unknown selectors, so respondsToSelector: and a call would not show a missing method.
	for (size_t i = 0; i < sizeof(selectors) / sizeof(selectors[0]); i++) {
		if (class_getInstanceMethod([LAContext class], sel_registerName(selectors[i])) == NULL) {
			printf("FAIL: LAContext has no method %s\n", selectors[i]);
			failures++;
		}
	}

	LAContext *context = [[LAContext alloc] init];
	CHECK(context.localizedFallbackTitle == nil);
	CHECK(context.localizedCancelTitle == nil);
	CHECK(context.touchIDAuthenticationAllowableReuseDuration == 0);

	NSMutableString *title = [NSMutableString stringWithString:@"a"];
	context.localizedFallbackTitle = title;
	context.localizedCancelTitle = title;
	[title appendString:@"b"];
	CHECK([context.localizedFallbackTitle isEqualToString:@"a"]);
	CHECK([context.localizedCancelTitle isEqualToString:@"a"]);
	context.touchIDAuthenticationAllowableReuseDuration = 12.5;
	CHECK(context.touchIDAuthenticationAllowableReuseDuration == 12.5);
	[context release];
}

#ifndef CONTRACT_ONLY
static void policyChecks(void)
{
	// maxBiometryFailures keeps its value alive as long as the context.
	@autoreleasepool {
		LAContext *context = [[LAContext alloc] init];
		Tracker *tracker = [[Tracker alloc] init];
		context.maxBiometryFailures = (NSNumber *)tracker;
		[tracker release];
		CHECK(trackersDeallocated == 0);
		[context release];
	}
	CHECK(trackersDeallocated == 1);
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		contractChecks();
#ifndef CONTRACT_ONLY
		policyChecks();
#endif
	}
	printf("%s\n", failures ? "FAILED" : "OK");
	return failures != 0;
}
