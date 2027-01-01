// CFLAGS: -framework Foundation -framework AuthenticationServices
//
// Darling has nothing that can handle an authorization request, so an ASAuthorizationController tells its delegate
// ASAuthorizationErrorNotHandled, asynchronously on the main thread, and never reports an authorization.
// Prints OK, or the failures with a non-zero exit status.
#import <AuthenticationServices/AuthenticationServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("FAIL: line %d: %s\n", __LINE__, #condition); \
		failures++; \
	} \
} while (0)

// Explicit instance variables: the 32-bit runtime does not synthesize them.
@interface Delegate : NSObject <ASAuthorizationControllerDelegate> {
	int _errors;
	int _successes;
	NSInteger _code;
	NSString *_domain;
	BOOL _onMainThread;
}
@property(nonatomic, assign) int errors;
@property(nonatomic, assign) int successes;
@property(nonatomic, assign) NSInteger code;
@property(nonatomic, copy) NSString *domain;
@property(nonatomic, assign) BOOL onMainThread;
@end

@implementation Delegate
@synthesize errors = _errors, successes = _successes, code = _code, domain = _domain, onMainThread = _onMainThread;
- (void)authorizationController:(ASAuthorizationController *)controller didCompleteWithAuthorization:(ASAuthorization *)authorization
{
	self.successes++;
}

- (void)authorizationController:(ASAuthorizationController *)controller didCompleteWithError:(NSError *)error
{
	self.errors++;
	self.code = error.code;
	self.domain = error.domain;
	self.onMainThread = [NSThread isMainThread];
}
@end

static void spin(void)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
}

int main(void)
{
	@autoreleasepool {
		Delegate *delegate = [[Delegate alloc] init];
		ASAuthorizationController *controller = [[ASAuthorizationController alloc] initWithAuthorizationRequests:@[]];
		controller.delegate = delegate;
		CHECK(controller.delegate == delegate);
		CHECK(controller.authorizationRequests.count == 0);

		[controller performRequests];
		CHECK(delegate.errors == 0);
		spin();
		CHECK(delegate.errors == 1);
		CHECK(delegate.successes == 0);
		CHECK(delegate.code == ASAuthorizationErrorNotHandled);
		CHECK([delegate.domain isEqualToString:ASAuthorizationErrorDomain]);
		CHECK(delegate.onMainThread);

		// A canceled request reports ASAuthorizationErrorCanceled once.
		[controller performRequests];
		[controller cancel];
		spin();
		CHECK(delegate.errors == 2);
		CHECK(delegate.code == ASAuthorizationErrorCanceled);

		// cancel with nothing in progress does nothing.
		[controller cancel];
		spin();
		CHECK(delegate.errors == 2);

#if __LP64__
		// A controller whose delegate went away must not message it.
		ASAuthorizationController *orphan = [[ASAuthorizationController alloc] initWithAuthorizationRequests:@[]];
		Delegate *shortLived = [[Delegate alloc] init];
		orphan.delegate = shortLived;
		[orphan performRequests];
		[shortLived release];
		spin();
		CHECK(orphan.delegate == nil);

		[orphan release];
#endif
		[controller release];
		[delegate release];
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
