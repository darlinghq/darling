/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <LocalAuthentication/LAContext.h>
#import <LocalAuthentication/LAError.h>

#import <Foundation/NSMethodSignature.h>
#import <Foundation/NSInvocation.h>
#import <darling-stub-forwarding.h>

struct la_context_state {
	int invalidated;
	NSString *localizedFallbackTitle;
	NSString *localizedCancelTitle;
	NSNumber *maxBiometryFailures;
	NSTimeInterval reuseDuration;
};

// Darling cannot verify a user. Not through authd either: it grants rights without asking.
static NSInteger failureCodeForPolicy(LAPolicy policy)
{
	switch (policy) {
		case LAPolicyDeviceOwnerAuthenticationWithBiometrics:
			return LAErrorTouchIDNotAvailable;
		case LAPolicyDeviceOwnerAuthentication:
			// GUESS: the documentation ties this code to iOS.
			// https://developer.apple.com/documentation/localauthentication/laerror-swift.struct/code/passcodenotset
			return LAErrorPasscodeNotSet;
		default:
			return LAErrorAuthenticationFailed; // GUESS
	}
}

static NSError *errorWithCode(NSInteger code)
{
	return [NSError errorWithDomain:@kLAErrorDomain code:code userInfo:nil];
}

// Concurrent, so that a reply may wait for another reply.
static dispatch_queue_t replyQueue(void)
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;

	dispatch_once(&once, ^{
		queue = dispatch_queue_create("org.darlinghq.LocalAuthentication.reply", DISPATCH_QUEUE_CONCURRENT);
	});
	return queue;
}

// The reason is mandatory: macOS SDK, LocalAuthentication/LAContext.h.
static void requireReason(NSString *localizedReason)
{
	if ([localizedReason length] == 0) {
		[NSException raise:NSInvalidArgumentException format:@"LAContext: localizedReason is nil or empty"];
	}
}

@implementation LAContext

static BOOL isInvalidated(LAContext *context)
{
	return __atomic_load_n(&((struct la_context_state *)context->_private)->invalidated, __ATOMIC_SEQ_CST);
}

// Every evaluation ends here: one block per call, which replies once.
static void replyWithFailure(LAContext *context, NSInteger code, void (^reply)(BOOL, NSError *))
{
	if (reply == nil) {
		return; // GUESS
	}

	// Read before dispatch_async copies the reply.
	BOOL invalidatedAtCall = isInvalidated(context);

	// The copy of this block retains the context and copies the reply.
	dispatch_async(replyQueue(), ^{
		NSInteger result = code;

		if (invalidatedAtCall) {
			result = LAErrorInvalidContext;
		} else if (isInvalidated(context)) {
			result = LAErrorAppCancel;
		}
		reply(NO, errorWithCode(result));
	});
}

- (instancetype)init
{
	self = [super init];
	if (self) {
		_private = calloc(1, sizeof(struct la_context_state));
		if (_private == NULL) {
			[self release];
			return nil;
		}
	}
	return self;
}

- (void)dealloc
{
	struct la_context_state *state = _private;

	if (state != NULL) {
		[state->localizedFallbackTitle release];
		[state->localizedCancelTitle release];
		[state->maxBiometryFailures release];
		free(state);
	}
	[super dealloc];
}

- (NSString *)localizedFallbackTitle
{
	return ((struct la_context_state *)_private)->localizedFallbackTitle;
}

- (void)setLocalizedFallbackTitle:(NSString *)title
{
	struct la_context_state *state = _private;
	NSString *copy = [title copy];

	[state->localizedFallbackTitle release];
	state->localizedFallbackTitle = copy;
}

- (NSString *)localizedCancelTitle
{
	return ((struct la_context_state *)_private)->localizedCancelTitle;
}

- (void)setLocalizedCancelTitle:(NSString *)title
{
	struct la_context_state *state = _private;
	NSString *copy = [title copy];

	[state->localizedCancelTitle release];
	state->localizedCancelTitle = copy;
}

- (NSNumber *)maxBiometryFailures
{
	return ((struct la_context_state *)_private)->maxBiometryFailures;
}

- (void)setMaxBiometryFailures:(NSNumber *)failures
{
	struct la_context_state *state = _private;

	[failures retain];
	[state->maxBiometryFailures release];
	state->maxBiometryFailures = failures;
}

- (NSTimeInterval)touchIDAuthenticationAllowableReuseDuration
{
	return ((struct la_context_state *)_private)->reuseDuration;
}

// GUESS: stored as given; the maximum is not known here.
- (void)setTouchIDAuthenticationAllowableReuseDuration:(NSTimeInterval)duration
{
	((struct la_context_state *)_private)->reuseDuration = duration;
}

- (BOOL)canEvaluatePolicy:(LAPolicy)policy error:(NSError **)error
{
	if (error != NULL) {
		*error = errorWithCode(isInvalidated(self) ? LAErrorInvalidContext : failureCodeForPolicy(policy));
	}
	return NO;
}

- (void)evaluatePolicy:(LAPolicy)policy
       localizedReason:(NSString *)localizedReason
                 reply:(void (^)(BOOL, NSError *))reply
{
	requireReason(localizedReason);
	replyWithFailure(self, failureCodeForPolicy(policy), reply);
}

- (void)evaluateAccessControl:(SecAccessControlRef)accessControl
                    operation:(LAAccessControlOperation)operation
              localizedReason:(NSString *)localizedReason
                        reply:(void (^)(BOOL, NSError *))reply
{
	requireReason(localizedReason);
	// GUESS: a missing passcode is not known to be the reason here.
	replyWithFailure(self, LAErrorAuthenticationFailed, reply);
}

- (void)invalidate
{
	__atomic_store_n(&((struct la_context_state *)_private)->invalidated, 1, __ATOMIC_SEQ_CST);
}

// Nothing could use a credential, so none is stored.
- (BOOL)setCredential:(NSData *)credential type:(LACredentialType)type
{
	return NO; // GUESS for nil: the documentation does not say what a removal answers
}

- (BOOL)isCredentialSet:(LACredentialType)type
{
	return NO;
}

// Nothing is ever verified, so there is no domain state.
- (NSData *)evaluatedPolicyDomainState
{
	return nil;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
