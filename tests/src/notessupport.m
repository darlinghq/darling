// CFLAGS: -Isrc/private-frameworks/NotesSupport/include -fno-objc-arc -fblocks -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesSupport -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		++failures;
	}
}

static BOOL sameRect(CGRect a, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
	return a.origin.x == x && a.origin.y == y && a.size.width == w && a.size.height == h;
}

@interface Target : NSObject {
@public
	int fired;
	BOOL onMainThread;
	dispatch_semaphore_t done;
}
@end

@implementation Target
- (void)fire:(id)sender
{
	(void)sender;
	onMainThread = [NSThread isMainThread];
	++fired;
	if (done)
		dispatch_semaphore_signal(done);
}
@end

static int ownerFired, ownerDeallocated;

@interface Owner : NSObject {
@public
	ICSelectorDelayer *delayer;
}
@end

@implementation Owner
- (void)fire:(id)sender
{
	(void)sender;
	++ownerFired;
}

- (void)dealloc
{
	++ownerDeallocated;
	[delayer release];
	[super dealloc];
}
@end

@interface Observed : NSObject
@property (nonatomic, assign) NSString *value;
@end

@implementation Observed
@end

@interface Observer : NSObject {
@public
	NSDictionary *change;
	void *context;
}
@end

@implementation Observer
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)newChange context:(void *)newContext
{
	(void)keyPath;
	(void)object;
	change = [newChange retain];
	context = newContext;
}

- (void)dealloc
{
	[change release];
	[super dealloc];
}
@end

static void runFor(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface Rearming : Target {
@public
	ICSelectorDelayer *delayer;
}
@end

@implementation Rearming
- (void)fire:(id)sender
{
	[super fire:sender];
	if (fired == 1)
		[delayer requestFire];
}
@end

static void checkDelayerModes(void)
{
	Target *last = [[Target alloc] init];
	Target *first = [[Target alloc] init];
	ICSelectorDelayer *restarting = [[ICSelectorDelayer alloc] initWithTarget:last selector:@selector(fire:) delay:0.6
	    waitToFireUntilRequestsStop:YES callOnMainThread:YES];
	ICSelectorDelayer *keeping = [[ICSelectorDelayer alloc] initWithTarget:first selector:@selector(fire:) delay:0.6
	    waitToFireUntilRequestsStop:NO callOnMainThread:YES];
	[restarting requestFire];
	[keeping requestFire];
	runFor(0.4);
	[restarting requestFire];
	[keeping requestFire];
	runFor(0.4);
	expect(last->fired == 0, "a request restarts the delay");
	expect(first->fired == 1, "the first delay is kept");
	runFor(0.6);
	expect(last->fired == 1 && first->fired == 1, "one firing for both requests");
	[keeping requestFire];
	runFor(0.8);
	expect(first->fired == 2, "fires again for a later request");
	expect(last->onMainThread && first->onMainThread, "fires on the main thread");

	Rearming *rearming = [[Rearming alloc] init];
	rearming->delayer = [[ICSelectorDelayer alloc] initWithTarget:rearming selector:@selector(fire:) delay:0.05
	    waitToFireUntilRequestsStop:NO callOnMainThread:YES];
	[rearming->delayer requestFire];
	runFor(0.5);
	expect(rearming->fired == 2, "a request from the callback arrives");
	[rearming->delayer release];
	[rearming release];
	[restarting release];
	[keeping release];

	last->done = dispatch_semaphore_create(0);
	ICSelectorDelayer *background = [[ICSelectorDelayer alloc] initWithTarget:last selector:@selector(fire:) delay:0.05
	    waitToFireUntilRequestsStop:YES callOnMainThread:NO];
	[background requestFire];
	long waited = dispatch_semaphore_wait(last->done, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC));
	expect(waited == 0 && last->fired == 2 && !last->onMainThread, "fires off the main thread");
	if (waited == 0) {
		dispatch_release(last->done);
		last->done = NULL;
	}
	[background release];
	[last release];
	[first release];
}

static void checkAssert(void)
{
	int ends[2];
	char output[1024] = {0};
	if (pipe(ends) != 0) {
		expect(NO, "pipe");
		return;
	}
	fcntl(ends[0], F_SETFL, O_NONBLOCK);
	int saved = dup(STDERR_FILENO);
	dup2(ends[1], STDERR_FILENO);
	[ICAssert handleFailedAssertWithCondition:"x" functionName:"f" simulateCrash:YES showAlert:YES format:@"value %d %@", 7, @"seven"];
	dup2(saved, STDERR_FILENO);
	close(saved);
	close(ends[1]);
	ssize_t length = read(ends[0], output, sizeof(output) - 1);
	close(ends[0]);
	expect(length > 0 && strstr(output, "value 7 seven") != NULL, "assertion message is logged");
}

static void checkMethods(void)
{
	expect([ICLaunchConfiguration currentConfiguration] != nil && [ICLaunchConfiguration currentConfiguration] == [ICLaunchConfiguration currentConfiguration], "current configuration");
	expect([ICModelAvailabilityManager sharedInstance] != nil && [ICModelAvailabilityManager sharedInstance] == [ICModelAvailabilityManager sharedInstance], "model availability manager");
	expect([ICWidget sharedWidget] != nil && [ICWidget sharedWidget] == [ICWidget sharedWidget], "shared widget");
	expect([ICReachability sharedReachabilityForInternetConnection] != nil && [ICReachability sharedReachabilityForInternetConnection] == [ICReachability sharedReachabilityForInternetConnection], "shared reachability");
	expect([ICAppGroupDefaults sharedAppGroupDefaults] == [NSUserDefaults standardUserDefaults], "app group defaults");
	[ICNoteListSortUtilities upgradeLegacySortTypeToNewSortTypeIfNecessary];
	expect([[ICNoteListSortUtilities sortDescriptorsForCurrentTypeIncludingPinnedNotes:YES] isEqual:[NSArray array]], "sort descriptors");
	[ICSettingsUtilities synchronizeSettingsWithUserDefaultsForKeys:[NSArray arrayWithObject:@"k"]];
	expect([[ICArchive userDefaultsKey] isEqual:@"userDefaultsKey"], "archive key");

	NSArray *letters = [NSArray arrayWithObjects:@"a", @"b", @"c", nil];
	BOOL (^notA)(id, NSUInteger, BOOL *) = ^BOOL(id object, NSUInteger index, BOOL *stop) {
		(void)index;
		(void)stop;
		return ![object isEqual:@"a"];
	};
	expect([[letters ic_objectsPassingTest:notA] isEqual:[NSArray arrayWithObjects:@"b", @"c", nil]], "objects passing test");
	expect([[letters ic_objectPassingTest:notA] isEqual:@"b"], "object passing test");
	expect([[NSArray array] ic_objectPassingTest:notA] == nil, "no object passing test");

	Observed *observed = [[Observed alloc] init];
	Observer *observer = [[Observer alloc] init];
	static int marker;
	observed.value = @"old";
	[observed ic_addObserver:observer forKeyPath:@"value" context:&marker];
	observed.value = @"new";
	expect([[observer->change objectForKey:NSKeyValueChangeOldKey] isEqual:@"old"] && [[observer->change objectForKey:NSKeyValueChangeNewKey] isEqual:@"new"], "old and new values are observed");
	expect(observer->context == &marker, "observer context");
	[observed removeObserver:observer forKeyPath:@"value"];
	[observer release];
	[observed release];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	id string = @"a";
	expect(ICDynamicCast(string, [NSString class]) == string, "cast, object first");
	expect(ICDynamicCast([NSString class], string) == string, "cast, class first");
	expect(ICDynamicCast(string, [NSArray class]) == nil, "wrong class");
	expect(ICCheckedDynamicCast(nil, [NSArray class]) == nil, "nil object");
	expect(ICProtocolCast(string, @protocol(NSCopying)) == string, "protocol cast");
	expect(ICCheckedProtocolCast(@protocol(NSFastEnumeration), string) == nil, "wrong protocol");
	expect(ICClassAndProtocolCast(string, [NSString class], @protocol(NSCopying)) == string, "class and protocol");
	expect(ICClassAndProtocolCast(string, [NSArray class], @protocol(NSCopying)) == nil, "wrong class and protocol");
	expect(ICInternalSettingsIsTextKit2Enabled(), "TextKit 2 editor");

	expect([ICKeyPathFromSelector(@selector(length)) isEqual:@"length"], "key path");
	expect(ICKeyPathFromSelectors() == NULL, "unimplemented function");
	expect([ICNotesAppBundleIdentifier isEqual:@"com.apple.Notes"], "bundle identifier");
	expect([kICSearchIndexingVersionKey isEqual:@"kICSearchIndexingVersionKey"], "named constant");
	expect(ICAttachmentNameMaxLength == 255, "name length");
	expect(!ICInternalSettingsIsMathEnabled() && !ICDebugModeEnabled(), "switches are off");
	expect(ICInternalSettingsShouldPreserveImportedCallRecordingData(), "data is preserved");

	__block int ran = 0;
	performBlockOnMainThread(^{ ran++; });
	performBlockOnMainThreadAndWait(^{ ran++; });
	expect(ran == 2, "blocks run at once on the main thread");
	dispatchMainAfterDelay(0.01, ^{ ran++; });

	Target *target = [[Target alloc] init];
	ICSelectorDelayer *delayer = [[ICSelectorDelayer alloc] initWithTarget:target selector:@selector(fire:) delay:0.05];
	[delayer requestFire];
	[delayer requestFire];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
	expect(target->fired == 1, "requests are coalesced");
	expect(ran == 3, "delayed block runs");
	[delayer release];
	[target release];

	Owner *owner = [[Owner alloc] init];
	owner->delayer = [[ICSelectorDelayer alloc] initWithTarget:owner selector:@selector(fire:) delay:0.05];
	[owner->delayer requestFire];
	[owner->delayer requestFire];
	[owner release];
	expect(ownerDeallocated == 0, "a pending request keeps the target alive");
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
	expect(ownerFired == 1 && ownerDeallocated == 1, "the target is released after the request fires");

	checkDelayerModes();
	checkAssert();
	checkMethods();

	ICMutableBool *flag = [[ICMutableBool alloc] init];
	expect(!flag.boolValue, "flag starts off");
	flag.boolValue = YES;
	expect(flag.boolValue, "flag is set");
	[flag release];

	NSMutableString *key = [NSMutableString stringWithString:@"k"];
	ICNoCopyDictionary *dictionary = [[ICNoCopyDictionary alloc] init];
	[dictionary setObject:@"v" forKey:key];
	expect(dictionary.count == 1 && [[dictionary objectForKey:key] isEqual:@"v"], "stores a value");
	expect([[dictionary allKeys] objectAtIndex:0] == key, "key is not copied");
	[dictionary removeObjectForKey:key];
	expect(dictionary.count == 0, "removes a value");
	[dictionary release];

	CGRect rect = {{10, 20}, {100, 50}};
	CGPoint sum = TSDAddPoints((CGPoint){1, 2}, (CGPoint){3, 4});
	CGPoint difference = TSDSubtractPoints(sum, (CGPoint){3, 4});
	expect(sum.x == 4 && sum.y == 6 && difference.x == 1 && difference.y == 2, "point arithmetic");
	expect(TSDDistance((CGPoint){0, 0}, (CGPoint){3, 4}) == 5, "distance");
	expect(TSDDistanceToRect((CGPoint){7, 16}, rect) == 5, "distance to rect");
	expect(TSDCenterOfRect(rect).x == 60 && TSDCenterOfRect(rect).y == 45, "center");
	expect(TSDPointInRectInclusive((CGPoint){110, 70}, rect), "edge is inside");
	expect(!TSDPointInRectInclusive((CGPoint){111, 70}, rect), "outside");
	expect(sameRect(TSDClampRectToRect((CGRect){{0, 100}, {200, 10}}, rect), 10, 60, 100, 10), "clamp rect");
	expect(TSDNormalizedPointInRect((CGPoint){60, 45}, rect).x == 0.5, "normalized point");
	expect(sameRect(TSDNormalizedSubrectInRect((CGRect){{60, 45}, {50, 25}}, rect), 0.5, 0.5, 0.5, 0.5), "normalized rect");
	expect(sameRect(TSDRectUnit, 0, 0, 1, 1), "unit rect");
	expect(sameRect(TSDRectWithCenterAndSize((CGPoint){5, 5}, (CGSize){2, 4}), 4, 3, 2, 4), "rect from center");
	expect(sameRect(TSDRectWithTopLeftPoint((CGPoint){5, 5}, (CGSize){2, 4}), 5, 5, 2, 4), "rect from top left");
	expect(sameRect(TSDRectWithTopRightPoint((CGPoint){5, 5}, (CGSize){2, 4}), 3, 5, 2, 4), "rect from top right");
	expect(TSDRoundedSize((CGSize){1.4, 1.6}).width == 1 && TSDRoundedSize((CGSize){1.4, 1.6}).height == 2, "rounded size");
	expect(TSUClamp(5, 0, 3) == 3 && TSUClamp(-1, 0, 3) == 0, "clamp");

	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
