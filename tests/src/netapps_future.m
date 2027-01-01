/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* NAFuture of NetAppsUtilities. Not yet directly measured on macOS 26. */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

@interface NAFuture : NSObject
+ (instancetype)futureWithResult:(id)result;
+ (instancetype)futureWithNoResult;
+ (instancetype)futureWithError:(NSError *)error;
- (BOOL)isFinished;
- (BOOL)isCancelled;
- (BOOL)cancel;
- (BOOL)finishWithResult:(id)result error:(NSError *)error;
- (BOOL)finishWithResult:(id)result;
- (BOOL)finishWithNoResult;
- (BOOL)finishWithError:(NSError *)error;
- (instancetype)addCompletionBlock:(void (^)(id result, NSError *error))block;
- (instancetype)addSuccessBlock:(void (^)(id result))block;
- (instancetype)addFailureBlock:(void (^)(NSError *error))block;
- (NAFuture *)flatMap:(NAFuture *(^)(id result))block;
- (NAFuture *)recover:(NAFuture *(^)(NSError *error))block;
- (NAFuture *)reschedule:(id)scheduler;
@end

@interface TestScheduler : NSObject {
@public
	int calls;
}
- (void)performBlock:(void (^)(void))block;
@end

@implementation TestScheduler
- (void)performBlock:(void (^)(void))block
{
	calls++;
	block();
}
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	@autoreleasepool {
		void *handle = dlopen("/System/Library/PrivateFrameworks/NetAppsUtilities.framework/NetAppsUtilities", RTLD_NOW);
		expect(handle != NULL, "dlopen NetAppsUtilities");
		if (!handle) {
			puts("FAIL");
			return 1;
		}
		Class Future = objc_getClass("NAFuture");
		expect(Future != Nil && [Future respondsToSelector:@selector(futureWithNoResult)],
			"NAFuture respondsToSelector:futureWithNoResult");
		if (!Future || ![Future respondsToSelector:@selector(futureWithNoResult)]) {
			puts("FAIL");
			return 1;
		}

		/* futureWithNoResult, nil block guards, return self */
		NAFuture *empty = [Future futureWithNoResult];
		expect(empty != nil && [empty isFinished] && ![empty isCancelled], "futureWithNoResult is finished");
		expect([empty addCompletionBlock:nil] == empty, "addCompletionBlock:nil returns self");
		expect([empty addSuccessBlock:nil] == empty, "addSuccessBlock:nil returns self");
		expect([empty addFailureBlock:nil] == empty, "addFailureBlock:nil returns self");
		__block id seenResult = nil;
		__block NSError *seenError = nil;
		__block int successCalls = 0, failureCalls = 0;
		expect([empty addSuccessBlock:^(id result) {
			successCalls++;
			seenResult = result;
		}] == empty, "addSuccessBlock returns self");
		expect([empty addFailureBlock:^(NSError *error) {
			failureCalls++;
			seenError = error;
		}] == empty, "addFailureBlock returns self");
		expect(successCalls == 1 && seenResult == [NSNull null] && failureCalls == 0 && seenError == nil,
			"futureWithNoResult invokes success block with NSNull");

		/* Pending future, re-entrant callback, second finish/cancel ignored */
		NAFuture *pending = [[[Future alloc] init] autorelease];
		expect(![pending isFinished] && ![pending isCancelled], "new future is unfinished");
		__block NSString *pendingVal = nil;
		__block int reentrantCalls = 0;
		[pending addSuccessBlock:^(id result) {
			pendingVal = [result retain];
			[pending addSuccessBlock:^(id inner) {
				if ([inner isEqualToString:@"hello"])
					reentrantCalls++;
			}];
		}];
		expect(pendingVal == nil, "pending callback does not fire before finish");
		expect([pending finishWithResult:@"hello"], "first finishWithResult returns YES");
		expect(![pending finishWithResult:@"second"], "second finishWithResult returns NO");
		expect(![pending cancel], "cancel after finish returns NO");
		expect([pending isFinished] && ![pending isCancelled] && [pendingVal isEqualToString:@"hello"] && reentrantCalls == 1,
			"pending and re-entrant callbacks receive first result");
		[pendingVal release];

		/* nil result, nil error fallback, both-non-nil finishWithResult:error: */
		NAFuture *nilRes = [Future futureWithResult:nil];
		__block BOOL nilResCalled = NO;
		__block id nilResVal = @"sentinel";
		[nilRes addCompletionBlock:^(id result, NSError *error) {
			nilResCalled = (error == nil);
			nilResVal = result;
		}];
		expect(nilResCalled && nilResVal == nil, "futureWithResult:nil delivers nil result with nil error");

		NAFuture *nilErr = [Future futureWithError:nil];
		__block NSString *nilErrDomain = nil;
		[nilErr addFailureBlock:^(NSError *error) {
			nilErrDomain = [error.domain retain];
		}];
		expect([nilErrDomain isEqualToString:@"NAErrorDomain"], "finishWithError:nil falls back to NAErrorDomain");
		[nilErrDomain release];

		NSError *err = [NSError errorWithDomain:@"TestDomain" code:42 userInfo:nil];
		NAFuture *both = [[[Future alloc] init] autorelease];
		expect([both finishWithResult:@"ignored" error:err], "finishWithResult:error: with both non-nil succeeds");
		__block id bothRes = @"sentinel";
		__block NSInteger bothCode = 0;
		[both addCompletionBlock:^(id result, NSError *error) {
			bothRes = result;
			bothCode = error.code;
		}];
		expect(bothRes == nil && bothCode == 42, "finishWithResult:error: prefers error when non-nil");

		/* flatMap: success, pending inner, failing inner, nil block, returning nil, error pass-through */
		__block id mappedVal = nil;
		NAFuture *innerPending = [[[Future alloc] init] autorelease];
		NAFuture *mapped = [[Future futureWithResult:@10] flatMap:^NAFuture *(id result) {
			(void)result;
			return innerPending;
		}];
		[mapped addSuccessBlock:^(id result) { mappedVal = [result retain]; }];
		expect(![mapped isFinished] && mappedVal == nil, "flatMap waits for pending inner future");
		[innerPending finishWithResult:@20];
		expect([mapped isFinished] && [mappedVal isEqual:@20], "flatMap resolves when inner finishes");
		[mappedVal release];

		__block NSInteger fmInnerErr = 0;
		[[[Future futureWithResult:@1] flatMap:^NAFuture *(id result) {
			(void)result;
			return [Future futureWithError:err];
		}] addFailureBlock:^(NSError *error) { fmInnerErr = error.code; }];
		expect(fmInnerErr == 42, "flatMap propagates failing inner future");

		__block id fmNilVal = nil;
		[[[Future futureWithResult:@1] flatMap:nil] addSuccessBlock:^(id result) { fmNilVal = result; }];
		expect(fmNilVal == [NSNull null], "flatMap:nil finishes with NSNull");

		__block id fmRetNil = nil;
		[[[Future futureWithResult:@1] flatMap:^NAFuture *(id result) { (void)result; return nil; }]
			addSuccessBlock:^(id result) { fmRetNil = result; }];
		expect(fmRetNil == [NSNull null], "flatMap returning nil finishes with NSNull");

		__block NSInteger fmPassErr = 0;
		[[[Future futureWithError:err] flatMap:^NAFuture *(id result) { (void)result; return [Future futureWithResult:@9]; }]
			addFailureBlock:^(NSError *error) { fmPassErr = error.code; }];
		expect(fmPassErr == 42, "flatMap passes through upstream error");

		/* recover: error -> success, success pass-through, nil block, returning nil, failing inner */
		__block id recoveredVal = nil;
		[[[Future futureWithError:err] recover:^NAFuture *(NSError *error) {
			return [Future futureWithResult:@(error.code + 1)];
		}] addSuccessBlock:^(id result) { recoveredVal = [result retain]; }];
		expect([recoveredVal isEqual:@43], "recover chains error into success");
		[recoveredVal release];

		__block id recPassVal = nil;
		[[[Future futureWithResult:@7] recover:^NAFuture *(NSError *error) { (void)error; return [Future futureWithResult:@9]; }]
			addSuccessBlock:^(id result) { recPassVal = [result retain]; }];
		expect([recPassVal isEqual:@7], "recover passes through upstream success");
		[recPassVal release];

		__block NSInteger recNilErr = 0;
		[[[Future futureWithError:err] recover:nil] addFailureBlock:^(NSError *error) { recNilErr = error.code; }];
		expect(recNilErr == 42, "recover:nil preserves original error");

		__block NSInteger recRetNil = 0;
		[[[Future futureWithError:err] recover:^NAFuture *(NSError *error) { (void)error; return nil; }]
			addFailureBlock:^(NSError *error) { recRetNil = error.code; }];
		expect(recRetNil == 42, "recover returning nil preserves original error");

		/* cancel & finish after cancel */
		NAFuture *cancellable = [[[Future alloc] init] autorelease];
		__block NSError *cancelErr = nil;
		[cancellable addFailureBlock:^(NSError *error) { cancelErr = [error retain]; }];
		expect([cancellable cancel], "cancel on unfinished returns YES");
		expect(![cancellable cancel], "second cancel returns NO");
		expect(![cancellable finishWithResult:@"late"], "finishWithResult after cancel returns NO");
		expect([cancellable isFinished] && [cancellable isCancelled]
			&& [cancelErr.domain isEqualToString:NSCocoaErrorDomain] && cancelErr.code == NSUserCancelledError,
			"cancel finishes with NSUserCancelledError");
		[cancelErr release];

		/* reschedule: with scheduler, nil scheduler, and failed future */
		TestScheduler *sched = [[[TestScheduler alloc] init] autorelease];
		__block id reschedVal = nil;
		[[[Future futureWithResult:@"ok"] reschedule:sched] addSuccessBlock:^(id result) { reschedVal = [result retain]; }];
		expect(sched->calls == 1 && [reschedVal isEqualToString:@"ok"], "reschedule delivers via scheduler");
		[reschedVal release];

		__block NSInteger reschedNilErr = 0;
		[[[Future futureWithError:err] reschedule:nil] addFailureBlock:^(NSError *error) { reschedNilErr = error.code; }];
		expect(reschedNilErr == 42, "reschedule:nil forwards failure directly");
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
