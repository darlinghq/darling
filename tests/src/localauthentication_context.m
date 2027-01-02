// CFLAGS: -framework Foundation -framework LocalAuthentication -framework Security
//
// LAContext (LocalAuthentication). The contract part follows the public documentation and what
// macOS 26.7.3 was seen to do; build it there with -DCONTRACT_ONLY, which leaves out what states
// Darling's choices and shows no password dialog.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>
#import <Security/Security.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

// Error codes and the domain are literals: the numbers are what an application compares.
typedef void (^Reply)(BOOL, NSError *);

static int failures;
static int repliesExpected, repliesReceived;
static BOOL replyMissing;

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

@interface Invalidator : NSObject
{
@public
	LAContext *context;
	int retains;
}
@end

@implementation Invalidator
- (id)retain
{
	if (retains++ == 0) {
		[context invalidate];
	}
	return [super retain];
}
@end
#endif

static BOOL isLAError(NSError *error, NSInteger code)
{
	return [[error domain] isEqualToString:@"com.apple.LocalAuthentication"] && [error code] == code;
}

// Runs one evaluation and waits for its reply: NO with this code, on another thread.
// After a reply that does not come, the remaining evaluations are skipped.
static void expectFailure(int line, NSInteger code, void (^evaluate)(Reply reply))
{
	if (replyMissing) {
		return;
	}

	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	pthread_t caller = pthread_self();
	__block BOOL success = YES, onCaller = YES;
	__block NSError *got = nil;

	repliesExpected++;
	evaluate(^(BOOL ok, NSError *error) {
		success = ok;
		onCaller = pthread_equal(caller, pthread_self()) != 0;
		got = [error retain];
		__atomic_add_fetch(&repliesReceived, 1, __ATOMIC_SEQ_CST);
		dispatch_semaphore_signal(done);
	});
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0) {
		printf("FAIL line %d: no reply\n", line);
		failures++;
		replyMissing = YES;
		return;
	}
	if (success || onCaller || !isLAError(got, code)) {
		printf("FAIL line %d: success %d, on the calling thread %d, error %s (expected code %ld)\n",
		       line, success, onCaller, [[got description] UTF8String], (long)code);
		failures++;
	}
	[got release];
}

// Once per case: no evaluation replied a second time.
static void checkNoFurtherReply(int line)
{
	if (!replyMissing) {
		usleep(500000);
		if (__atomic_load_n(&repliesReceived, __ATOMIC_SEQ_CST) != repliesExpected) {
			printf("FAIL line %d: %d replies to %d evaluations\n", line, repliesReceived, repliesExpected);
			failures++;
		}
	}
}

static LAContext *newContext(void)
{
	LAContext *context = [[LAContext alloc] init];
#ifdef CONTRACT_ONLY
	context.interactionNotAllowed = YES; // no dialog on macOS
#endif
	return context;
}

static SecAccessControlRef newAccessControl(void)
{
	SecAccessControlRef control = SecAccessControlCreateWithFlags(NULL, kSecAttrAccessibleWhenUnlocked, 0, NULL);
	CHECK(control != NULL);
	return control;
}

// The call raises; a reply counts as one too many if it comes.
static void expectRejected(int line, void (^evaluate)(Reply reply))
{
	@try {
		evaluate(^(BOOL success, NSError *error) {
			__atomic_add_fetch(&repliesReceived, 1, __ATOMIC_SEQ_CST);
		});
		printf("FAIL line %d: no exception\n", line);
		failures++;
	} @catch (NSException *exception) {
		if (![[exception name] isEqualToString:NSInvalidArgumentException]) {
			printf("FAIL line %d: %s\n", line, [[exception name] UTF8String]);
			failures++;
		}
	}
}

static void expectReasonsRejected(int line, LAContext *context, SecAccessControlRef control)
{
	NSString *const reasons[] = { nil, @"" };
	for (int i = 0; i < 2; i++) {
		NSString *reason = reasons[i];
		expectRejected(line, ^(Reply reply) {
			[context evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:reason reply:reply];
		});
		expectRejected(line, ^(Reply reply) {
			[context evaluateAccessControl:control operation:LAAccessControlOperationUseItem localizedReason:reason reply:reply];
		});
	}
}

static void contractChecks(void)
{
	static const char *const selectors[] = {
		"localizedFallbackTitle", "setLocalizedFallbackTitle:",
		"localizedCancelTitle", "setLocalizedCancelTitle:",
		"maxBiometryFailures", "setMaxBiometryFailures:",
		"touchIDAuthenticationAllowableReuseDuration", "setTouchIDAuthenticationAllowableReuseDuration:",
		"evaluatedPolicyDomainState",
		"canEvaluatePolicy:error:", "evaluatePolicy:localizedReason:reply:",
		"evaluateAccessControl:operation:localizedReason:reply:",
		"invalidate", "setCredential:type:", "isCredentialSet:",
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
	CHECK(context.localizedReason == nil);
	CHECK(!context.interactionNotAllowed);
	CHECK(context.evaluatedPolicyDomainState == nil);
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

	// An invalidated context fails at once.
	LAContext *invalid = newContext();
	[invalid invalidate];
	[invalid invalidate];
	NSError *error = nil;
	CHECK(![invalid canEvaluatePolicy:LAPolicyDeviceOwnerAuthentication error:&error]);
	CHECK(isLAError(error, -10));
	CHECK(![invalid canEvaluatePolicy:LAPolicyDeviceOwnerAuthentication error:NULL]);
	expectFailure(__LINE__, -10, ^(Reply reply) {
		[invalid evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:@"test" reply:reply];
	});
	SecAccessControlRef control = newAccessControl();
	expectFailure(__LINE__, -10, ^(Reply reply) {
		[invalid evaluateAccessControl:control operation:LAAccessControlOperationUseItem localizedReason:@"test" reply:reply];
	});
	// A nil or empty reason raises. A fresh context, so that nothing else can decide the outcome.
	LAContext *fresh = newContext();
	expectReasonsRejected(__LINE__, fresh, control);
	[fresh release];
	// QUIRK: an unknown policy raises, in both methods.
	static const int unknown[] = { -1, 0, 5, 1000 };
	for (size_t i = 0; i < sizeof(unknown) / sizeof(unknown[0]); i++) {
		LAPolicy policy = (LAPolicy)unknown[i];
		LAContext *context = newContext();
		expectRejected(__LINE__, ^(Reply reply) {
			[context canEvaluatePolicy:policy error:NULL];
		});
		expectRejected(__LINE__, ^(Reply reply) {
			[context evaluatePolicy:policy localizedReason:@"test" reply:reply];
		});
		[context release];
	}
#ifndef CONTRACT_ONLY
	// GUESS: the exception comes before the reply for an invalidated context.
	expectReasonsRejected(__LINE__, invalid, control);
#endif
	checkNoFurtherReply(__LINE__);
	if (control != NULL) {
		CFRelease(control);
	}
	[invalid release];
}

#ifndef CONTRACT_ONLY
static void policyChecks(void)
{
	// maxBiometryFailures keeps its value alive as long as the context.
	@autoreleasepool {
		LAContext *context = [[LAContext alloc] init];
		Tracker *tracker = [[Tracker alloc] init];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
		context.maxBiometryFailures = (NSNumber *)tracker;
#pragma clang diagnostic pop
		[tracker release];
		CHECK(trackersDeallocated == 0);
		[context release];
	}
	CHECK(trackersDeallocated == 1);

	// A reply may wait for another reply.
	LAContext *first = newContext(), *second = newContext();
	[first invalidate];
	[second invalidate];
	expectFailure(__LINE__, -10, ^(Reply reply) {
		[first evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:@"test" reply:^(BOOL success, NSError *error) {
			expectFailure(__LINE__, -10, ^(Reply inner) {
				[second evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:@"test" reply:inner];
			});
			reply(success, error);
		}];
	});
	checkNoFurtherReply(__LINE__);
	[first release];
	[second release];

	// Without the host's services every known policy fails. The context may be released while the reply is pending.
	static const struct { int policy; int code; } policies[] = {
		{ 1, -6 }, { 2, -5 }, { 3, -11 }, { 4, -6 },
	};
	for (size_t i = 0; i < sizeof(policies) / sizeof(policies[0]); i++) {
		LAPolicy policy = (LAPolicy)policies[i].policy;
		LAContext *context = newContext();
		NSError *error = nil;

		if (i < 2 && [context canEvaluatePolicy:policy error:&error]) {
			printf("policy %d not checked: the host's services can authenticate the user\n", policies[i].policy);
			CHECK(error == nil);
			[context release];
			continue;
		}
		CHECK(![context canEvaluatePolicy:policy error:&error]);
		// A reader without an enrolled finger, or after too many failures, has its own code.
		NSInteger code = [error code];
		BOOL reader = policy == LAPolicyDeviceOwnerAuthenticationWithBiometrics && (code == -7 || code == -8);
		CHECK(isLAError(error, policies[i].code) || (reader && isLAError(error, code)));
		if (!reader)
			code = policies[i].code;
		expectFailure(__LINE__, code, ^(Reply reply) {
			[context evaluatePolicy:policy localizedReason:@"test" reply:reply];
			[context release];
		});
	}
	checkNoFurtherReply(__LINE__);

	// Access controls fail, also a NULL one.
	LAContext *context = newContext();
	SecAccessControlRef control = newAccessControl();
	SecAccessControlRef none = NULL;
	for (int operation = 0; operation <= 5; operation++) {
		expectFailure(__LINE__, -1, ^(Reply reply) {
			[context evaluateAccessControl:control operation:(LAAccessControlOperation)operation localizedReason:@"test" reply:reply];
		});
	}
	expectFailure(__LINE__, -1, ^(Reply reply) {
		[context evaluateAccessControl:none operation:LAAccessControlOperationUseItem localizedReason:@"test" reply:reply];
	});
	checkNoFurtherReply(__LINE__);

	// No credential is stored and there is no domain state.
	CHECK(![context setCredential:[NSData dataWithBytes:"x" length:1] type:LACredentialTypeApplicationPassword]);
	CHECK(![context isCredentialSet:LACredentialTypeApplicationPassword]);
	CHECK(![context setCredential:nil type:LACredentialTypeApplicationPassword]);
	CHECK(context.evaluatedPolicyDomainState == nil);

	// invalidate while an evaluation is pending: dispatch_async copies the reply after the call was
	// made and before the block is queued, and the copy retains the object that invalidates.
	for (int accessControl = 0; accessControl <= 1; accessControl++) {
		LAContext *pending = newContext();
		Invalidator *invalidator = [[Invalidator alloc] init];
		invalidator->context = pending;
		expectFailure(__LINE__, -9, ^(Reply reply) {
			Reply capturing = ^(BOOL success, NSError *error) {
				(void)invalidator;
				reply(success, error);
			};
			if (accessControl) {
				[pending evaluateAccessControl:control operation:LAAccessControlOperationUseItem localizedReason:@"test" reply:capturing];
			} else {
				[pending evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:@"test" reply:capturing];
			}
		});
		CHECK(invalidator->retains > 0);
		[invalidator release];
		[pending release];
	}
	checkNoFurtherReply(__LINE__);

	// A nil reply is ignored.
	Reply noReply = nil;
	[context evaluatePolicy:LAPolicyDeviceOwnerAuthentication localizedReason:@"test" reply:noReply];
	[context evaluateAccessControl:control operation:LAAccessControlOperationUseItem localizedReason:@"test" reply:noReply];
	usleep(500000);
	if (control != NULL) {
		CFRelease(control);
	}
	[context release];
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
