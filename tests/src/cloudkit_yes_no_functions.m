// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* Small functions that CloudKit's clients ask, with the answers of macOS 26.7.3. */
#import <CloudKit/CloudKit.h>
#include <stdio.h>

BOOL CKObjectsAreBothNilOrEqual(id first, id second);
BOOL CKCurrentQueueIsMainQueue(void);
BOOL CKQoSIsBackground(qos_class_t qosClass);
BOOL CKErrorIsCode(NSError *error, CKErrorCode code);
BOOL CKCanRetryForError(NSError *error);
NSTimeInterval CKRetryAfterSecondsForError(NSError *error);

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static NSError *errorWithCode(NSInteger code, NSDictionary *userInfo)
{
	return [NSError errorWithDomain:CKErrorDomain code:code userInfo:userInfo];
}

int main(void)
{
	@autoreleasepool {
		CHECK(CKObjectsAreBothNilOrEqual(nil, nil) && CKObjectsAreBothNilOrEqual(@"text", [NSMutableString stringWithString:@"text"]));
		CHECK(!CKObjectsAreBothNilOrEqual(nil, @"text") && !CKObjectsAreBothNilOrEqual(@"text", nil) && !CKObjectsAreBothNilOrEqual(@"text", @1));

		__block BOOL onOther = YES;
		dispatch_sync(dispatch_queue_create("other", NULL), ^{ onOther = CKCurrentQueueIsMainQueue(); });
		CHECK(CKCurrentQueueIsMainQueue() && !onOther);
		__block BOOL onTargeting = NO;
		dispatch_queue_t targeting = dispatch_queue_create("targeting", NULL);
		dispatch_set_target_queue(targeting, dispatch_get_main_queue());
		dispatch_async(targeting, ^{
			onTargeting = CKCurrentQueueIsMainQueue();
			CFRunLoopStop(CFRunLoopGetMain());
		});
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 10, false);
		CHECK(onTargeting);

		CHECK(CKQoSIsBackground(QOS_CLASS_BACKGROUND) && CKQoSIsBackground(QOS_CLASS_UTILITY));
		CHECK(!CKQoSIsBackground(QOS_CLASS_UNSPECIFIED) && !CKQoSIsBackground(QOS_CLASS_DEFAULT) && !CKQoSIsBackground(QOS_CLASS_USER_INITIATED));

		NSError *partial = errorWithCode(CKErrorPartialFailure, @{CKPartialErrorsByItemIDKey: @{@"item": errorWithCode(CKErrorZoneNotFound, nil)}});
		NSError *foreign = [NSError errorWithDomain:NSCocoaErrorDomain code:CKErrorNetworkUnavailable userInfo:nil];
		CHECK(CKErrorIsCode(errorWithCode(CKErrorNetworkUnavailable, nil), CKErrorNetworkUnavailable) && CKErrorIsCode(partial, CKErrorPartialFailure));
		CHECK(!CKErrorIsCode(nil, CKErrorNetworkUnavailable) && !CKErrorIsCode(foreign, CKErrorNetworkUnavailable) && !CKErrorIsCode(partial, CKErrorZoneNotFound));

		NSMutableIndexSet *retried = [NSMutableIndexSet indexSet], *expected = [NSMutableIndexSet indexSet];
		for (NSInteger code = 0; code < 150; code++)
			if (CKCanRetryForError(errorWithCode(code, nil))) [retried addIndex:code];
		for (NSNumber *code in @[@3, @4, @5, @6, @7, @9, @20, @23, @25, @115]) [expected addIndex:[code integerValue]];
		CHECK([retried isEqual:expected]);
		CHECK(!CKCanRetryForError(nil) && !CKCanRetryForError(foreign));
		CHECK(!CKCanRetryForError(errorWithCode(CKErrorInternalError, @{CKErrorRetryAfterKey: @3})));

		NSError *none = errorWithCode(CKErrorServiceUnavailable, nil);
		NSError *three = errorWithCode(CKErrorServiceUnavailable, @{CKErrorRetryAfterKey: @3}), *nine = errorWithCode(CKErrorInternalError, @{CKErrorRetryAfterKey: @9.5});
		CHECK(CKRetryAfterSecondsForError(nil) == 0 && CKRetryAfterSecondsForError(none) == 0 && CKRetryAfterSecondsForError(three) == 3 && CKRetryAfterSecondsForError(nine) == 9.5);
		CHECK(CKRetryAfterSecondsForError([NSError errorWithDomain:NSCocoaErrorDomain code:6 userInfo:@{CKErrorRetryAfterKey: @3}]) == 0);
		CHECK(CKRetryAfterSecondsForError(errorWithCode(CKErrorPartialFailure, @{CKPartialErrorsByItemIDKey: @{@"a": nine, @"b": three, @"c": none}})) == 3);
		CHECK(CKRetryAfterSecondsForError(errorWithCode(CKErrorPartialFailure, @{CKErrorRetryAfterKey: @2, CKPartialErrorsByItemIDKey: @{@"a": nine}})) == 9.5);
		CHECK(CKRetryAfterSecondsForError(errorWithCode(CKErrorPartialFailure, @{CKErrorRetryAfterKey: @2, CKPartialErrorsByItemIDKey: @{@"a": none}})) == 0);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
