/*
 * Regression test for -[SUSoftwareUpdateController initWithDelegate:localizedProductName:]
 * and -[SUSoftwareUpdateController initiateBackgroundScanIfNecessary:replyWhenDone:].
 *   clang -fno-objc-arc -framework Foundation \
 *         -o /tmp/softwareupdate-controller-init \
 *         src/private-frameworks/SoftwareUpdate/tests/softwareupdate-controller-init.m
 * Exits non-zero on failure.
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (SoftwareUpdateTest)
- (instancetype)initWithDelegate:(id)delegate localizedProductName:(NSString *)productName;
- (void)initiateBackgroundScanIfNecessary:(BOOL)necessary replyWhenDone:(id)reply;
- (void)checkForUpdatesWithCompletion:(void (^)(id update))completion;
- (BOOL)applyUpdate:(id)update error:(NSError **)error;
@end

static int fail;
static BOOL gDelegateDeallocated;
static int gNameCopyCount;
static BOOL gNameCopyDeallocated;

static void report(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		fail = 1;
}

@interface SUTestDelegateProbe : NSObject
@end

@implementation SUTestDelegateProbe
- (void)dealloc
{
	gDelegateDeallocated = YES;
	[super dealloc];
}
@end

@interface SUTestNameCopy : NSString
@end

@implementation SUTestNameCopy
- (NSUInteger)length { return 4; }
- (unichar)characterAtIndex:(NSUInteger)index { return (unichar)("Test"[index]); }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
- (void)dealloc
{
	gNameCopyDeallocated = YES;
	[super dealloc];
}
@end

@interface SUTestNameProbe : NSString
@end

@implementation SUTestNameProbe
- (NSUInteger)length { return 4; }
- (unichar)characterAtIndex:(NSUInteger)index { return (unichar)("Test"[index]); }
- (id)copyWithZone:(NSZone *)zone
{
	gNameCopyCount++;
	return [[SUTestNameCopy allocWithZone:zone] init];
}
@end

int main(void)
{
	void *handle = dlopen("/System/Library/PrivateFrameworks/SoftwareUpdate.framework/Versions/A/SoftwareUpdate", RTLD_NOW);
	report(handle != NULL, "dlopen SoftwareUpdate succeeds");
	if (!handle)
		return 1;

	Class suClass = NSClassFromString(@"SUSoftwareUpdateController");
	report(suClass != Nil, "SUSoftwareUpdateController class is loaded");
	if (suClass == Nil)
		return 1;

	BOOL hasInit = [suClass instancesRespondToSelector:@selector(initWithDelegate:localizedProductName:)];
	BOOL hasScan = [suClass instancesRespondToSelector:@selector(initiateBackgroundScanIfNecessary:replyWhenDone:)];
	report(hasInit, "SUSoftwareUpdateController responds to initWithDelegate:localizedProductName:");
	report(hasScan, "SUSoftwareUpdateController responds to initiateBackgroundScanIfNecessary:replyWhenDone:");

	@autoreleasepool {
		id plain = [[suClass alloc] init];
		report(plain != nil && [plain isKindOfClass:suClass], "default init returns instance");
		[plain checkForUpdatesWithCompletion:nil];
		report(![plain applyUpdate:nil error:NULL], "applyUpdate:nil error:NULL returns NO");
		[plain release];

		if (hasInit) {
			gDelegateDeallocated = NO;
			gNameCopyCount = 0;
			gNameCopyDeallocated = NO;
			SUTestDelegateProbe *delegate = [[SUTestDelegateProbe alloc] init];
			SUTestNameProbe *name = [[SUTestNameProbe alloc] init];
			id controller = nil;
			@autoreleasepool {
				controller = [[suClass alloc] initWithDelegate:delegate localizedProductName:name];
			}
			[name release];
			report(controller != nil, "initWithDelegate:localizedProductName: returns non-nil");
			report([controller isKindOfClass:suClass], "result is SUSoftwareUpdateController instance");
			report(gNameCopyCount == 1, "initWithDelegate:localizedProductName: copies productName");
			report(!gNameCopyDeallocated, "controller retains copied productName while alive");

			[delegate release];
			report(gDelegateDeallocated, "initWithDelegate: does not retain delegate");

			if (hasScan) {
				[controller initiateBackgroundScanIfNecessary:YES replyWhenDone:nil];
				[controller initiateBackgroundScanIfNecessary:NO replyWhenDone:^{}];
				report(YES, "initiateBackgroundScanIfNecessary:replyWhenDone: completes without crashing");
			}

			__block BOOL completionCalled = NO;
			__block id completionUpdate = (id)0x1;
			[controller checkForUpdatesWithCompletion:^(id update) {
				completionCalled = YES;
				completionUpdate = update;
			}];
			report(completionCalled && completionUpdate == nil, "checkForUpdatesWithCompletion: calls block with nil");

			NSError *err = (NSError *)0x1;
			BOOL applied = [controller applyUpdate:nil error:&err];
			report(!applied && err == nil, "applyUpdate:error: returns NO and clears error");

			@autoreleasepool {
				[controller release];
			}
			report(gNameCopyDeallocated, "dealloc releases copied productName without leak");

			id nilArgs = [[suClass alloc] initWithDelegate:nil localizedProductName:nil];
			report(nilArgs != nil && [nilArgs isKindOfClass:suClass],
			       "initWithDelegate:nil localizedProductName:nil returns instance");
			[nilArgs release];
		}
	}
	return fail;
}
