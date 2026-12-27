/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppleMediaServices/AppleMediaServices.h>
#import <darling-stub-forwarding.h>

typedef void (^FinishBlock)(id result, NSError *error);

// The codes and texts are those of macOS 26.7.3.
static NSError *timedOutError(void)
{
	return [NSError errorWithDomain:AMSErrorDomain code:1 userInfo:@{
		@"AMSDescription": @"Promise timed out",
		NSDebugDescriptionErrorKey: @"Promise timed out",
	}];
}

static NSError *nothingToFinishWithError(void)
{
	return [NSError errorWithDomain:AMSErrorDomain code:2 userInfo:@{
		@"AMSDescription": @"Invalid Parameter",
		@"AMSFailureReason": @"Some attempted to finish a promise without a result/error.",
		NSDebugDescriptionErrorKey: @"Invalid Parameter Some attempted to finish a promise without a result/error.",
	}];
}

@implementation AMSPromise {
	NSCondition *_condition;
	NSMutableArray<FinishBlock> *_blocks;
	BOOL _finished;
	id _result;
	NSError *_error;
	AMSPromise *_unfinishedSelf;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_condition = [NSCondition new];
		_blocks = [NSMutableArray new];
		// As on macOS, a promise stays alive until it is finished, even if nothing else refers to it.
		_unfinishedSelf = self;
	}
	return self;
}

- (instancetype)initWithTimeout:(NSTimeInterval)timeout
{
	if ((self = [self init]) && timeout > 0) {
		// the limit, about 30 years, is for DBL_MAX and the like
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, MIN(timeout, 1e9) * NSEC_PER_SEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
			[self finishWithError:timedOutError()];
		});
	}
	return self;
}

- (BOOL)_finishWithResult:(id)result error:(NSError *)error
{
	__attribute__((objc_precise_lifetime)) AMSPromise *promise = self;
	[_condition lock];
	if (_finished) {
		[_condition unlock];
		return NO;
	}
	_finished = YES;
	_result = result;
	_error = error;
	promise->_unfinishedSelf = nil;
	NSArray<FinishBlock> *blocks = _blocks;
	_blocks = nil;
	[_condition broadcast];
	[_condition unlock];

	for (FinishBlock block in blocks)
		block(result, error);
	return YES;
}

+ (instancetype)promiseWithResult:(id)result
{
	AMSPromise *promise = [self new];
	[promise _finishWithResult:result error:nil];
	return promise;
}

+ (instancetype)promiseWithError:(NSError *)error
{
	AMSPromise *promise = [self new];
	[promise _finishWithResult:nil error:error];
	return promise;
}

- (BOOL)finishWithResult:(id)result error:(NSError *)error
{
	if (result != nil)
		return [self _finishWithResult:result error:nil];
	return [self _finishWithResult:nil error:error ?: nothingToFinishWithError()];
}

- (BOOL)finishWithResult:(id)result
{
	return [self finishWithResult:result error:nil];
}

- (BOOL)finishWithError:(NSError *)error
{
	return [self finishWithResult:nil error:error];
}

- (BOOL)finishWithPromise:(AMSPromise *)promise
{
	[promise addFinishBlock:^(id result, NSError *error) {
		[self _finishWithResult:result error:error];
	}];
	return YES;
}

- (BOOL)cancel
{
	return [self finishWithError:[NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil]];
}

- (void (^)(id, NSError *))completionHandlerAdapter
{
	return ^(id result, NSError *error) {
		[self finishWithResult:result error:error];
	};
}

- (BOOL)isFinished
{
	[_condition lock];
	BOOL finished = _finished;
	[_condition unlock];
	return finished;
}

- (BOOL)isCancelled
{
	[_condition lock];
	NSError *error = _error;
	[_condition unlock];
	return [error.domain isEqual:NSCocoaErrorDomain] && error.code == NSUserCancelledError;
}

- (id)resultBeforeDate:(NSDate *)date error:(NSError **)outError
{
	[_condition lock];
	while (!_finished && [_condition waitUntilDate:date])
		;
	id result = _result;
	NSError *error = _finished ? _error : timedOutError();
	[_condition unlock];
	// as on macOS, unchanged if there is no error
	if (outError && error)
		*outError = error;
	return result;
}

- (id)resultWithError:(NSError **)error
{
	return [self resultBeforeDate:[NSDate distantFuture] error:error];
}

- (id)resultWithTimeout:(NSTimeInterval)timeout error:(NSError **)error
{
	return [self resultBeforeDate:[NSDate dateWithTimeIntervalSinceNow:timeout] error:error];
}

- (void)waitUntilFinished
{
	[self resultWithError:NULL];
}

- (void)waitUntilFinishedWithTimeout:(NSTimeInterval)timeout
{
	[self resultWithTimeout:timeout error:NULL];
}

- (void)resultWithCompletion:(FinishBlock)completion
{
	[self addFinishBlock:completion];
}

- (void)addFinishBlock:(FinishBlock)block
{
	[_condition lock];
	if (!_finished) {
		[_blocks addObject:block];
		[_condition unlock];
		return;
	}
	[_condition unlock];
	block(_result, _error);
}

- (void)addSuccessBlock:(void (^)(id))block
{
	[self addFinishBlock:^(id result, NSError *error) {
		if (error == nil)
			block(result);
	}];
}

- (void)addErrorBlock:(void (^)(NSError *))block
{
	[self addFinishBlock:^(id result, NSError *error) {
		if (error != nil)
			block(error);
	}];
}

- (AMSPromise *)promiseWithTimeout:(NSTimeInterval)timeout
{
	AMSPromise *promise = [[AMSMutablePromise alloc] initWithTimeout:timeout];
	[promise finishWithPromise:self];
	return promise;
}

- (AMSPromise *)continueWithBlock:(AMSPromise *(^)(id, NSError *))block
{
	if (self.finished)
		return block(_result, _error);
	// As on macOS, the new promise never finishes if the block returns nil.
	AMSPromise *promise = [AMSMutablePromise new];
	[self addFinishBlock:^(id result, NSError *error) {
		[promise finishWithPromise:block(result, error)];
	}];
	return promise;
}

- (AMSPromise *)thenWithBlock:(AMSPromise *(^)(id))block
{
	return [self continueWithBlock:^AMSPromise *(id result, NSError *error) {
		return error == nil ? block(result) ?: [AMSMutablePromise new] : [AMSPromise promiseWithError:error];
	}];
}

- (AMSPromise *)catchWithBlock:(AMSPromise *(^)(NSError *))block
{
	return [self continueWithBlock:^AMSPromise *(id result, NSError *error) {
		return error != nil ? block(error) ?: [AMSMutablePromise new] : [AMSPromise promiseWithResult:result];
	}];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation AMSMutablePromise
@end
