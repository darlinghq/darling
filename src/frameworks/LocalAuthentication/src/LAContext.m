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
#include "LAAgentProtocol.h"
#include <Block.h>
#include <pthread.h>
#include <time.h>
#include <xpc/xpc.h>

typedef void (^LAReply)(BOOL, NSError *);
@class LADarlingAgentCall;
typedef void (^LACompletion)(LADarlingAgentCall *, NSInteger, BOOL, NSData *);

struct la_context_state {
	// Not @synchronized (self): a program may hold that lock while it waits for an answer here.
	pthread_mutex_t lock;
	int invalidated;
	NSString *localizedFallbackTitle;
	NSString *localizedCancelTitle;
	NSNumber *maxBiometryFailures;
	NSString *localizedReason;
	NSMutableSet *pending;
	NSData *domainState;
	LABiometryType biometryType;
	BOOL interactionNotAllowed;
	NSTimeInterval reuseDuration;
};

// The companion policies have no names in Darling's headers. macOS 26.7.3 took these numbers and, with neither
// biometrics nor a companion device, answered -11 for the first and "not available" for the second.
enum {
	kPolicyCompanion = 3,
	kPolicyBiometricsOrCompanion = 4,
	kErrorCompanionNotAvailable = -11,
};

static NSInteger unavailableCode(LAPolicy policy)
{
	switch ((NSInteger)policy) {
		case LAPolicyDeviceOwnerAuthenticationWithBiometrics:
		case kPolicyBiometricsOrCompanion:
			return LAErrorTouchIDNotAvailable;
		case LAPolicyDeviceOwnerAuthentication:
			// GUESS: the documentation ties this code to iOS.
			// https://developer.apple.com/documentation/localauthentication/laerror-swift.struct/code/passcodenotset
			return LAErrorPasscodeNotSet;
		case kPolicyCompanion:
			return kErrorCompanionNotAvailable;
		default:
			return LAErrorAuthenticationFailed; // not reached: requireKnownPolicy() raises first
	}
}

// QUIRK: an unknown policy raises instead of answering with an error. Not
// documented. Evidence: a public-API program on macOS 26.7.3 saw
// NSInvalidArgumentException from both methods below with -1, 0, 5, 6, 7, 100
// and 1000, and not with 1 to 4. The reason is our own wording. Test:
// localauthentication_context.m.
static void requireKnownPolicy(LAPolicy policy)
{
	if (policy < LAPolicyDeviceOwnerAuthenticationWithBiometrics || policy > kPolicyBiometricsOrCompanion) {
		[NSException raise:NSInvalidArgumentException format:@"LAContext has no policy %ld", (long)policy];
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

// Apple's public declaration makes the reason mandatory.
static void requireReason(NSString *localizedReason)
{
	if ([localizedReason length] == 0) {
		[NSException raise:NSInvalidArgumentException format:@"LAContext: localizedReason is nil or empty"];
	}
}

// A connection carries one operation. All terminal events are serialized here
// and close it, which also cancels the corresponding agent request.
@interface LADarlingAgentCall : NSObject
{
	xpc_connection_t _connection;
	xpc_object_t _message;
	dispatch_source_t _timer;
	LACompletion _completion;
	NSInteger _unavailable;
	unsigned _timeout;
	int _closed;
	BOOL _accepted;
	BOOL _complete;
	BOOL _retried;
}
- (id)initWithUnavailable:(NSInteger)code completion:(LACompletion)completion;
- (void)start:(xpc_object_t)message start:(unsigned)startSeconds timeout:(unsigned)seconds;
- (void)cancel;
@end

static dispatch_queue_t agentQueue(void)
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		queue = dispatch_queue_create("org.darlinghq.LocalAuthentication.agent", DISPATCH_QUEUE_SERIAL);
	});
	return queue;
}

static dispatch_queue_t activationQueue(void)
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		queue = dispatch_queue_create("org.darlinghq.LocalAuthentication.bootstrap", DISPATCH_QUEUE_SERIAL);
	});
	return queue;
}

@implementation LADarlingAgentCall

- (id)initWithUnavailable:(NSInteger)code completion:(LACompletion)completion
{
	if ((self = [super init])) {
		_unavailable = code;
		_completion = Block_copy(completion);
	}
	return self;
}

- (void)dealloc
{
	if (_completion)
		Block_release(_completion);
	if (_message)
		xpc_release(_message);
	[super dealloc];
}

- (void)disconnect
{
	if (!_connection)
		return;
	xpc_connection_set_event_handler(_connection, ^(xpc_object_t event) {});
	xpc_connection_t connection = _connection;
	_connection = NULL;
	// After its activation: a connection has to be resumed before its last release.
	dispatch_async(activationQueue(), ^{
		xpc_connection_cancel(connection);
		xpc_release(connection);
	});
}

- (void)finish:(NSInteger)code reader:(BOOL)reader domain:(NSData *)domain
{
	if (_complete)
		return;
	_complete = YES;
	__atomic_store_n(&_closed, 1, __ATOMIC_RELEASE);

	if (_timer) {
		dispatch_source_cancel(_timer);
		dispatch_release(_timer);
		_timer = NULL;
	}
	[self disconnect];

	LACompletion completion = _completion;
	_completion = NULL;
	completion(self, code, reader, domain);
	Block_release(completion);
}

- (void)received:(xpc_object_t)response
{
	xpc_object_t result = xpc_get_type(response) == XPC_TYPE_DICTIONARY ?
		xpc_dictionary_get_value(response, LA_AGENT_RESULT) : NULL;
	if (!result || xpc_get_type(result) != XPC_TYPE_INT64) {
		// The agent ends when it is unused, perhaps just as the message arrived.
		if (!_accepted && !_retried && response == XPC_ERROR_CONNECTION_INTERRUPTED) {
			_retried = YES;
			[self disconnect];
			[self connect];
			return;
		}
		BOOL disconnected = _accepted || response == XPC_ERROR_CONNECTION_INTERRUPTED;
		[self finish:disconnected ? LAErrorSystemCancel : _unavailable reader:NO domain:nil];
		return;
	}

	int64_t code = xpc_dictionary_get_int64(response, LA_AGENT_RESULT);
	if (code > 0 || code < LAErrorTouchIDLockout)
		code = LAErrorSystemCancel;
	size_t length = 0;
	const void *bytes = xpc_dictionary_get_data(response, LA_AGENT_DOMAIN_STATE, &length);
	NSData *domain = bytes && length == LA_AGENT_DOMAIN_SIZE ?
		[NSData dataWithBytes:bytes length:length] : nil;
	[self finish:(NSInteger)code reader:xpc_dictionary_get_bool(response, LA_AGENT_READER) domain:domain];
}

- (void)connect
{
	_connection = xpc_connection_create_mach_service(LA_AGENT_SERVICE, agentQueue(), 0);
	if (!_connection) {
		[self finish:_unavailable reader:NO domain:nil];
		return;
	}
	xpc_connection_t connection = _connection;
	// An event of the connection before a retry does not count.
	BOOL attempt = _retried;
	xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
		@autoreleasepool {
			if (_complete || _retried != attempt)
				return;
			if (xpc_get_type(event) == XPC_TYPE_ERROR)
				[self received:event];
			else if (!_accepted && xpc_get_type(event) == XPC_TYPE_DICTIONARY &&
			         xpc_dictionary_get_bool(event, LA_AGENT_ACCEPTED)) {
				_accepted = YES;
				dispatch_source_set_timer(_timer, dispatch_time(DISPATCH_TIME_NOW, _timeout * NSEC_PER_SEC),
				                          DISPATCH_TIME_FOREVER, 20 * NSEC_PER_MSEC);
			}
		}
	});

	// Darling's connection activation does a synchronous launchd lookup.
	// Keep it off the queue that owns the timeout and completion.
	xpc_object_t message = _message;
	xpc_retain(connection);
	xpc_retain(message);
	dispatch_async(activationQueue(), ^{
		@autoreleasepool {
			xpc_connection_resume(connection);
			if (!__atomic_load_n(&_closed, __ATOMIC_ACQUIRE)) {
				xpc_connection_send_message_with_reply(connection, message, agentQueue(), ^(xpc_object_t response) {
					@autoreleasepool {
						if (!_complete && _retried == attempt)
							[self received:response];
					}
				});
			}
			xpc_release(message);
			xpc_release(connection);
		}
	});
}

- (void)send:(xpc_object_t)message start:(unsigned)startSeconds timeout:(unsigned)seconds
{
	if (_complete)
		return;

	_timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, agentQueue());
	if (!_timer) {
		[self finish:_unavailable reader:NO domain:nil];
		return;
	}
	_timeout = seconds;
	_message = message;
	xpc_retain(_message);
	dispatch_source_set_timer(_timer, dispatch_time(DISPATCH_TIME_NOW, startSeconds * NSEC_PER_SEC),
	                          DISPATCH_TIME_FOREVER, 20 * NSEC_PER_MSEC);
	dispatch_source_set_event_handler(_timer, ^{
		[self finish:_accepted ? LAErrorSystemCancel : _unavailable reader:NO domain:nil];
	});
	dispatch_resume(_timer);
	[self connect];
}

// start: how long the agent may take to accept the message, timeout: how long to answer it then
- (void)start:(xpc_object_t)message start:(unsigned)startSeconds timeout:(unsigned)seconds
{
	xpc_retain(message);
	dispatch_async(agentQueue(), ^{
		@autoreleasepool {
			[self send:message start:startSeconds timeout:seconds];
			xpc_release(message);
		}
	});
}

- (void)cancel
{
	dispatch_async(agentQueue(), ^{
		@autoreleasepool {
			[self finish:LAErrorAppCancel reader:NO domain:nil];
		}
	});
}
@end

static xpc_object_t requestMessage(const char *operation, LAPolicy policy)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	if (message) {
		xpc_dictionary_set_string(message, LA_AGENT_OPERATION, operation);
		xpc_dictionary_set_int64(message, LA_AGENT_POLICY, policy);
	}
	return message;
}

static void setString(xpc_object_t message, const char *key, NSString *value)
{
	const char *text = [value UTF8String];
	if (text)
		xpc_dictionary_set_string(message, key, text);
}

@implementation LAContext

static struct la_context_state *stateOf(LAContext *context)
{
	return context->_private;
}

static BOOL isInvalidated(LAContext *context)
{
	return __atomic_load_n(&stateOf(context)->invalidated, __ATOMIC_SEQ_CST);
}

static id copyOut(LAContext *context, id *field)
{
	pthread_mutex_lock(&stateOf(context)->lock);
	id value = [*field retain];
	pthread_mutex_unlock(&stateOf(context)->lock);
	return [value autorelease];
}

// Takes over the caller's reference to the value.
static void replace(LAContext *context, id *field, id value)
{
	pthread_mutex_lock(&stateOf(context)->lock);
	id old = *field;
	*field = value;
	pthread_mutex_unlock(&stateOf(context)->lock);
	[old release];
}

// Every evaluation ends here: one block per call, which replies once.
static void replyWithFailure(LAContext *context, NSInteger code, LAReply reply)
{
	if (reply == nil) {
		return; // GUESS
	}

	// Read before dispatch_async copies the reply.
	BOOL invalidatedAtCall = isInvalidated(context);

	// The copy of this block retains the context and copies the reply.
	dispatch_async(replyQueue(), ^{
		@autoreleasepool {
			NSInteger result = code;
			if (invalidatedAtCall) {
				result = LAErrorInvalidContext;
			} else if (isInvalidated(context)) {
				result = LAErrorAppCancel;
			}
			reply(NO, errorWithCode(result));
		}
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
		pthread_mutex_init(&stateOf(self)->lock, NULL);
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
		[state->localizedReason release];
		[state->pending release];
		[state->domainState release];
		pthread_mutex_destroy(&state->lock);
		free(state);
	}
	[super dealloc];
}

- (NSString *)localizedFallbackTitle
{
	return copyOut(self, &stateOf(self)->localizedFallbackTitle);
}

- (void)setLocalizedFallbackTitle:(NSString *)title
{
	replace(self, &stateOf(self)->localizedFallbackTitle, [title copy]);
}

- (NSString *)localizedCancelTitle
{
	return copyOut(self, &stateOf(self)->localizedCancelTitle);
}

- (void)setLocalizedCancelTitle:(NSString *)title
{
	replace(self, &stateOf(self)->localizedCancelTitle, [title copy]);
}

// QUIRK: nil until it is set, although the property is not declared nullable. Evidence: black-box
// observation on macOS 10.14.4, 26.7.3 and 27.3 (tier 2). Test: localauthentication_context.m.
- (NSString *)localizedReason
{
	return copyOut(self, &stateOf(self)->localizedReason);
}

- (void)setLocalizedReason:(NSString *)reason
{
	replace(self, &stateOf(self)->localizedReason, [reason copy]);
}

- (BOOL)interactionNotAllowed
{
	return stateOf(self)->interactionNotAllowed;
}

- (void)setInteractionNotAllowed:(BOOL)disallowed
{
	stateOf(self)->interactionNotAllowed = disallowed;
}

- (NSNumber *)maxBiometryFailures
{
	return copyOut(self, &stateOf(self)->maxBiometryFailures);
}

- (void)setMaxBiometryFailures:(NSNumber *)failures
{
	replace(self, &stateOf(self)->maxBiometryFailures, [failures retain]);
}

- (NSTimeInterval)touchIDAuthenticationAllowableReuseDuration
{
	return stateOf(self)->reuseDuration;
}

// Stored only: the host's services do not report when the device was unlocked last.
- (void)setTouchIDAuthenticationAllowableReuseDuration:(NSTimeInterval)duration
{
	stateOf(self)->reuseDuration = duration;
}

// As documented, set by canEvaluatePolicy:error:.
- (LABiometryType)biometryType
{
	return __atomic_load_n(&stateOf(self)->biometryType, __ATOMIC_RELAXED);
}

static void setBiometryType(LAContext *context, BOOL reader)
{
	__atomic_store_n(&stateOf(context)->biometryType, reader ? LABiometryTypeTouchID : LABiometryTypeNone,
	                 __ATOMIC_RELAXED);
}

// Waits on the calling thread for the agent's answer, no longer than LA_AGENT_PROBE_SECONDS.
- (NSInteger)probe:(LAPolicy)policy
{
	NSInteger unavailable = unavailableCode(policy);
	xpc_object_t message = requestMessage(LA_AGENT_PROBE, policy);
	if (!message)
		return unavailable;

	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	// Leave the agent time to send its answer.
	xpc_dictionary_set_uint64(message, LA_AGENT_DEADLINE,
		now.tv_sec * 1000ULL + now.tv_nsec / 1000000 + LA_AGENT_PROBE_SECONDS * 1000 - 200);

	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block NSInteger result = unavailable;
	__block BOOL hasReader = NO;
	__block NSData *domain = nil;
	LADarlingAgentCall *call = [[LADarlingAgentCall alloc] initWithUnavailable:unavailable
		completion:^(LADarlingAgentCall *operation, NSInteger code, BOOL reader, NSData *data) {
		result = code;
		hasReader = reader;
		domain = [data retain];
		dispatch_semaphore_signal(done);
	}];
	[call start:message start:LA_AGENT_PROBE_SECONDS timeout:0];
	xpc_release(message);
	// The call always completes: its own timer runs on a queue that nothing blocks.
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	[call release];
	dispatch_release(done);

	setBiometryType(self, hasReader);
	// Also for the policy that takes a password, if a finger is enrolled, as seen on macOS 27.3.
	replace(self, &stateOf(self)->domainState, result == 0 ? domain : nil);
	if (result != 0)
		[domain release];
	return result;
}

- (BOOL)canEvaluatePolicy:(LAPolicy)policy error:(NSError **)error
{
	requireKnownPolicy(policy);
	NSInteger code;
	if (isInvalidated(self))
		code = LAErrorInvalidContext;
	else if (policy > LAPolicyDeviceOwnerAuthentication)
		code = unavailableCode(policy);
	else
		code = [self probe:policy];
	if (isInvalidated(self)) {
		code = LAErrorInvalidContext;
		replace(self, &stateOf(self)->domainState, nil);
	}
	// QUIRK: the error is set to nil on success. Not documented. Evidence: black-box observation on
	// macOS 10.14.4, 26.7.3 and 27.3 (tier 2). Test: localauthentication_host.m.
	if (error)
		*error = code ? errorWithCode(code) : nil;
	return code == 0;
}

- (void)evaluatePolicy:(LAPolicy)policy
       localizedReason:(NSString *)localizedReason
                 reply:(LAReply)reply
{
	requireReason(localizedReason);
	requireKnownPolicy(policy);
	if (!reply)
		return; // Preserve the handling of a nil reply.

	if (isInvalidated(self) || policy > LAPolicyDeviceOwnerAuthentication) {
		replyWithFailure(self, unavailableCode(policy), reply);
		return;
	}
	if ([self interactionNotAllowed]) {
		replyWithFailure(self, LAErrorNotInteractive, reply);
		return;
	}

	xpc_object_t message = requestMessage(LA_AGENT_EVALUATE, policy);
	if (!message) {
		replyWithFailure(self, unavailableCode(policy), reply);
		return;
	}
	setString(message, LA_AGENT_REASON, localizedReason);
	setString(message, LA_AGENT_CANCEL_TITLE, [self localizedCancelTitle]);
	setString(message, LA_AGENT_FALLBACK_TITLE, [self localizedFallbackTitle]);

	LADarlingAgentCall *call = [[LADarlingAgentCall alloc] initWithUnavailable:unavailableCode(policy)
		completion:^(LADarlingAgentCall *operation, NSInteger code, BOOL reader, NSData *domain) {
		struct la_context_state *state = stateOf(self);
		pthread_mutex_lock(&state->lock);
		[state->pending removeObject:operation];
		pthread_mutex_unlock(&state->lock);
		if (isInvalidated(self))
			code = LAErrorAppCancel;
		if (reader)
			setBiometryType(self, YES);
		if (code == 0 && domain)
			replace(self, &state->domainState, [domain retain]);
		dispatch_async(replyQueue(), ^{
			@autoreleasepool {
				reply(code == 0, code ? errorWithCode(code) : nil);
			}
		});
	}];
	if (!call) {
		xpc_release(message);
		replyWithFailure(self, unavailableCode(policy), reply);
		return;
	}

	struct la_context_state *state = stateOf(self);
	pthread_mutex_lock(&state->lock);
	BOOL invalidated = isInvalidated(self);
	if (!invalidated) {
		if (!state->pending)
			state->pending = [[NSMutableSet alloc] init];
		[state->pending addObject:call];
	}
	pthread_mutex_unlock(&state->lock);
	if (invalidated)
		[call cancel];
	else
		[call start:message start:LA_AGENT_START_SECONDS
			timeout:LA_AGENT_ANSWER_SECONDS];
	[call release];
	xpc_release(message);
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
	struct la_context_state *state = stateOf(self);
	pthread_mutex_lock(&state->lock);
	__atomic_store_n(&state->invalidated, 1, __ATOMIC_SEQ_CST);
	for (LADarlingAgentCall *call in state->pending)
		[call cancel];
	pthread_mutex_unlock(&state->lock);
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

- (NSData *)evaluatedPolicyDomainState
{
	return copyOut(self, &stateOf(self)->domainState);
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
