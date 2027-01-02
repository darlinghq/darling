// CFLAGS: -fobjc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework AppleMediaServices
/* AMSPromise, and the promise that a bag value returns. Expected values: macOS 26.7.3. */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <unistd.h>

@interface AMSPromise : NSObject
@property (readonly, getter=isFinished) BOOL finished;
@property (readonly, getter=isCancelled) BOOL cancelled;
+ (AMSPromise *)promiseWithResult:(id)result;
+ (AMSPromise *)promiseWithError:(NSError *)error;
- (instancetype)initWithTimeout:(double)timeout;
- (AMSPromise *)promiseWithTimeout:(double)timeout;
- (BOOL)finishWithResult:(id)result;
- (BOOL)finishWithError:(NSError *)error;
- (BOOL)finishWithResult:(id)result error:(NSError *)error;
- (BOOL)finishWithPromise:(AMSPromise *)promise;
- (BOOL)cancel;
- (void (^)(id, NSError *))completionHandlerAdapter;
- (id)resultWithError:(NSError **)error;
- (id)resultWithTimeout:(double)timeout error:(NSError **)error;
- (id)resultBeforeDate:(NSDate *)date error:(NSError **)error;
- (void)waitUntilFinished;
- (void)waitUntilFinishedWithTimeout:(double)timeout;
- (void)resultWithCompletion:(void (^)(id, NSError *))completion;
- (void)addFinishBlock:(void (^)(id, NSError *))block;
- (void)addSuccessBlock:(void (^)(id))block;
- (void)addErrorBlock:(void (^)(NSError *))block;
- (AMSPromise *)thenWithBlock:(AMSPromise *(^)(id))block;
- (AMSPromise *)catchWithBlock:(AMSPromise *(^)(NSError *))block;
- (AMSPromise *)continueWithBlock:(AMSPromise *(^)(id, NSError *))block;
@end

@interface AMSMutablePromise : AMSPromise
@end

@interface AMSBagValue : NSObject
- (AMSPromise *)valuePromise;
@end

@interface AMSBag : NSObject
+ (AMSBag *)bagForProfile:(NSString *)profile profileVersion:(NSString *)version;
- (AMSBagValue *)stringForKey:(NSString *)key;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

// "result" or "domain code"
static NSString *outcome(AMSPromise *promise)
{
	NSError *error = nil;
	id result = [promise resultWithTimeout:5 error:&error];
	return error ? [NSString stringWithFormat:@"%@ %ld", error.domain, (long)error.code] : [NSString stringWithFormat:@"%@", result];
}

static AMSMutablePromise *pending(void)
{
	return [AMSMutablePromise new];
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		NSError *bad = [NSError errorWithDomain:@"Test" code:7 userInfo:nil];
		AMSPromise *good = [AMSPromise promiseWithResult:@"r"], *failed = [AMSPromise promiseWithError:bad];
		CHECK(good.finished && !good.cancelled && [outcome(good) isEqual:@"r"]);
		CHECK(failed.finished && [outcome(failed) isEqual:@"Test 7"]);
		CHECK([outcome([AMSPromise promiseWithResult:nil]) isEqual:@"(null)"] && [outcome([AMSPromise promiseWithError:nil]) isEqual:@"(null)"]);
		NSError *unchanged = bad;
		CHECK([[good resultWithError:&unchanged] isEqual:@"r"] && unchanged == bad);

		AMSPromise *p = pending();
		CHECK(!p.finished && [p finishWithResult:@"1"] && ![p finishWithResult:@"2"] && ![p finishWithError:bad] && ![p cancel] && [outcome(p) isEqual:@"1"]);
		p = pending();
		CHECK([p finishWithResult:@"1" error:bad] && [outcome(p) isEqual:@"1"]);
		p = pending();
		CHECK([p finishWithResult:nil error:nil] && [outcome(p) isEqual:@"AMSErrorDomain 2"]);
		p = pending();
		CHECK([p finishWithResult:nil] && [outcome(p) isEqual:@"AMSErrorDomain 2"]);
		p = pending();
		[p completionHandlerAdapter](nil, bad);
		CHECK([outcome(p) isEqual:@"Test 7"]);
		p = pending();
		CHECK([p cancel] && p.cancelled && p.finished && [outcome(p) isEqual:@"NSCocoaErrorDomain 3072"]);
		p = pending();
		[p finishWithError:[NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil]];
		CHECK(p.cancelled);

		p = pending();
		NSError *error = nil;
		CHECK([p resultWithTimeout:0.1 error:&error] == nil && error.code == 1 && [error.domain isEqual:@"AMSErrorDomain"] && !p.finished);
		CHECK([outcome([p promiseWithTimeout:0.1]) isEqual:@"AMSErrorDomain 1"] && !p.finished);
		[p waitUntilFinishedWithTimeout:0.1];
		CHECK([p resultBeforeDate:[NSDate dateWithTimeIntervalSinceNow:0.1] error:&error] == nil && error.code == 1 && !p.finished);
		CHECK([outcome([good promiseWithTimeout:0.1]) isEqual:@"r"]);
		p = [[AMSMutablePromise alloc] initWithTimeout:0.1];
		CHECK([p resultWithError:&error] == nil && error.code == 1 && p.finished && ![p finishWithResult:@"late"]);
		p = [[AMSMutablePromise alloc] initWithTimeout:0];
		AMSPromise *negative = [[AMSMutablePromise alloc] initWithTimeout:-1];
		usleep(300000);
		CHECK(!p.finished && !negative.finished);

		// two waiting threads
		dispatch_group_t waiters = dispatch_group_create();
		p = pending();
		for (int i = 0; i < 2; i++) {
			dispatch_group_async(waiters, dispatch_queue_create("waiter", NULL), ^{
				[p waitUntilFinished];
			});
		}
		usleep(100000);
		CHECK(dispatch_group_wait(waiters, DISPATCH_TIME_NOW) != 0);
		[p finishWithResult:@"r"];
		CHECK(dispatch_group_wait(waiters, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);

		// nothing but the promise itself keeps it alive until it is finished
		__weak AMSPromise *lost;
		__block BOOL finished = NO;
		@autoreleasepool {
			AMSPromise *unfinished = pending();
			lost = unfinished;
			__weak AMSPromise *inside = unfinished;
			[unfinished addFinishBlock:^(id result, NSError *error) { finished = inside.finished; }];
			unfinished = nil;
		}
		CHECK(lost != nil);
		@autoreleasepool {
			[lost finishWithResult:@"r"];
		}
		CHECK(finished && lost == nil);
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		@autoreleasepool {
			[[[AMSMutablePromise alloc] initWithTimeout:0.1] addFinishBlock:^(id result, NSError *error) {
				dispatch_semaphore_signal(done);
			}];
		}
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);

		NSMutableString *order = [NSMutableString string];
		p = pending();
		[p addFinishBlock:^(id result, NSError *error) { [order appendFormat:@"finish(%@) ", result]; }];
		[p addSuccessBlock:^(id result) { [order appendFormat:@"success(%@) ", result]; }];
		[p addErrorBlock:^(NSError *error) { [order appendString:@"error "]; }];
		[p resultWithCompletion:^(id result, NSError *error) { [order appendString:@"completion"]; }];
		[p finishWithResult:@"r"];
		CHECK([order isEqual:@"finish(r) success(r) completion"]);
		order.string = @"";
		[failed addSuccessBlock:^(id result) { [order appendString:@"success "]; }];
		[failed addErrorBlock:^(NSError *error) { [order appendFormat:@"error(%ld)", (long)error.code]; }];
		CHECK([order isEqual:@"error(7)"]);

		__block BOOL ran = NO;
		AMSPromise *(^never)(id) = ^AMSPromise *(id value) { ran = YES; return nil; };
		AMSPromise *(^caught)(NSError *) = ^(NSError *error) { return [AMSPromise promiseWithResult:@(error.code)]; };
		CHECK([outcome([good thenWithBlock:^(id result) { return [AMSPromise promiseWithResult:[result stringByAppendingString:@"+"]]; }]) isEqual:@"r+"]);
		CHECK([outcome([good thenWithBlock:^(id result) { return failed; }]) isEqual:@"Test 7"]);
		CHECK([outcome([failed thenWithBlock:never]) isEqual:@"Test 7"] && !ran);
		CHECK([outcome([failed catchWithBlock:caught]) isEqual:@"7"]);
		CHECK([good continueWithBlock:^AMSPromise *(id result, NSError *error) { return nil; }] == nil);
		CHECK(![good thenWithBlock:^AMSPromise *(id result) { return nil; }].finished && ![failed catchWithBlock:^AMSPromise *(NSError *error) { return nil; }].finished);
		CHECK([outcome([good catchWithBlock:never]) isEqual:@"r"] && !ran);
		CHECK([outcome([failed continueWithBlock:^(id result, NSError *error) { return [AMSPromise promiseWithResult:[NSString stringWithFormat:@"%@/%ld", result, (long)error.code]]; }]) isEqual:@"(null)/7"]);

		p = pending();
		AMSPromise *then = [p thenWithBlock:never], *catch = [p catchWithBlock:caught];
		CHECK(!then.finished && !catch.finished);
		[p finishWithError:bad];
		CHECK([outcome(then) isEqual:@"Test 7"] && [outcome(catch) isEqual:@"7"] && !ran);
		p = pending();
		then = [p thenWithBlock:never];
		[p finishWithResult:@"r"];
		CHECK(ran && !then.finished);
		p = pending();
		then = [p thenWithBlock:never];
		CHECK([then cancel] && then.cancelled && !p.finished);

		p = pending();
		AMSPromise *other = pending();
		CHECK([p finishWithPromise:other] && !p.finished && [other finishWithResult:@"other"] && [outcome(p) isEqual:@"other"]);

		p = pending();
		CHECK([p finishWithPromise:nil] && !p.finished);

		p = [[[AMSBag bagForProfile:@"darling-no-such-profile" profileVersion:@"1"] stringForKey:@"some-key"] valuePromise];
		CHECK([p isKindOfClass:[AMSPromise class]] && [p resultWithTimeout:60 error:&error] == nil && error.code == 203 && [error.domain isEqual:@"AMSErrorDomain"]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
