/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NetAppsUtilities/NetAppsUtilities.h>

@protocol DarlingNASchedulerLike
- (void)performBlock:(void (^)(void))block;
@end

/* GUESS: standard promise/future semantics; not directly measured on macOS 26. */
@implementation NAFuture
#if defined(__LP64__)
{
	BOOL _finished;
	BOOL _cancelled;
	id _resultValue;
	NSError *_resultError;
	NSMutableArray *_completionBlocks;
	unsigned char _na_pad[16];
}
#endif

- (instancetype)init
{
	if ((self = [super init])) {
		_completionBlocks = [[NSMutableArray alloc] init];
	}
	return self;
}

- (void)dealloc
{
	[_resultValue release];
	[_resultError release];
	[_completionBlocks release];
	[super dealloc];
}

+ (instancetype)futureWithResult:(id)result
{
	NAFuture *future = [[[self alloc] init] autorelease];
	[future finishWithResult:result];
	return future;
}

+ (instancetype)futureWithNoResult
{
	return [self futureWithResult:NAEmptyResult()];
}

+ (instancetype)futureWithError:(NSError *)error
{
	NAFuture *future = [[[self alloc] init] autorelease];
	[future finishWithError:error];
	return future;
}

- (BOOL)isFinished
{
	@synchronized(self) {
		return _finished;
	}
}

- (BOOL)isCancelled
{
	@synchronized(self) {
		return _cancelled;
	}
}

- (BOOL)_finishWithResult:(id)result error:(NSError *)error cancelled:(BOOL)cancelled
{
	NSMutableArray *blocks = nil;
	id finalResult = nil;
	NSError *finalError = nil;
	@synchronized(self) {
		if (_finished)
			return NO;
		_finished = YES;
		_cancelled = cancelled;
		NSError *storedError = cancelled
			? [[NSError alloc] initWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil]
			: [error retain];
		if (storedError != nil) {
			_resultError = storedError;
			finalError = [_resultError retain];
		} else {
			_resultValue = [result retain];
			finalResult = [_resultValue retain];
		}
		blocks = _completionBlocks;
		_completionBlocks = nil;
	}
	@try {
		for (void (^block)(id, NSError *) in blocks)
			block(finalResult, finalError);
	} @finally {
		[finalResult release];
		[finalError release];
		[blocks release];
	}
	return YES;
}

- (BOOL)cancel
{
	return [self _finishWithResult:nil error:nil cancelled:YES];
}

- (BOOL)finishWithResult:(id)result error:(NSError *)error
{
	return [self _finishWithResult:result error:error cancelled:NO];
}

- (BOOL)finishWithResult:(id)result
{
	return [self _finishWithResult:result error:nil cancelled:NO];
}

- (BOOL)finishWithNoResult
{
	return [self _finishWithResult:NAEmptyResult() error:nil cancelled:NO];
}

- (BOOL)finishWithError:(NSError *)error
{
	NSError *effectiveError = error ?: [NSError errorWithDomain:NAErrorDomain code:0 userInfo:nil];
	return [self _finishWithResult:nil error:effectiveError cancelled:NO];
}

- (instancetype)addCompletionBlock:(void (^)(id result, NSError *error))block
{
	if (!block)
		return self;
	void (^copied)(id, NSError *) = [block copy];
	BOOL alreadyFinished = NO;
	id result = nil;
	NSError *error = nil;
	@synchronized(self) {
		if (_finished) {
			alreadyFinished = YES;
			result = [_resultValue retain];
			error = [_resultError retain];
		} else {
			[_completionBlocks addObject:copied];
		}
	}
	@try {
		if (alreadyFinished)
			copied(result, error);
	} @finally {
		[result release];
		[error release];
		[copied release];
	}
	return self;
}

- (instancetype)addSuccessBlock:(void (^)(id result))block
{
	if (!block)
		return self;
	return [self addCompletionBlock:^(id result, NSError *error) {
		if (!error)
			block(result);
	}];
}

- (instancetype)addFailureBlock:(void (^)(NSError *error))block
{
	if (!block)
		return self;
	return [self addCompletionBlock:^(id result, NSError *error) {
		(void)result;
		if (error)
			block(error);
	}];
}

- (NAFuture *)flatMap:(NAFuture *(^)(id result))block
{
	NAFuture *next = [[[NAFuture alloc] init] autorelease];
	[self addCompletionBlock:^(id result, NSError *error) {
		if (error) {
			[next finishWithError:error];
			return;
		}
		NAFuture *chained = block ? block(result) : nil;
		if (!chained) {
			[next finishWithNoResult];
			return;
		}
		[chained addCompletionBlock:^(id innerResult, NSError *innerError) {
			[next finishWithResult:innerResult error:innerError];
		}];
	}];
	return next;
}

- (NAFuture *)recover:(NAFuture *(^)(NSError *error))block
{
	NAFuture *next = [[[NAFuture alloc] init] autorelease];
	[self addCompletionBlock:^(id result, NSError *error) {
		if (!error) {
			[next finishWithResult:result];
			return;
		}
		NAFuture *recovered = block ? block(error) : nil;
		if (!recovered) {
			[next finishWithError:error];
			return;
		}
		[recovered addCompletionBlock:^(id innerResult, NSError *innerError) {
			[next finishWithResult:innerResult error:innerError];
		}];
	}];
	return next;
}

- (NAFuture *)reschedule:(id)scheduler
{
	NAFuture *next = [[[NAFuture alloc] init] autorelease];
	[self addCompletionBlock:^(id result, NSError *error) {
		if (scheduler) {
			[(id<DarlingNASchedulerLike>)scheduler performBlock:^{
				[next finishWithResult:result error:error];
			}];
		} else {
			[next finishWithResult:result error:error];
		}
	}];
	return next;
}

@end
