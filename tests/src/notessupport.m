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
static int trackedDeallocated;

@interface TrackedObject : NSObject
@end

@implementation TrackedObject
- (void)dealloc
{
	++trackedDeallocated;
	[super dealloc];
}
@end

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
	BOOL recognizedInCallback;
}
@property (nonatomic, assign) NSString *value;
@end

@implementation Observer
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)newChange context:(void *)newContext
{
	(void)keyPath;
	(void)object;
	[change release];
	change = [newChange retain];
	context = newContext;
	recognizedInCallback = [self ic_didAddObserverForContext:newContext inScope:"callback"];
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
	ICLaunchConfiguration *config = [ICLaunchConfiguration currentConfiguration];
	expect(config != nil && config == [ICLaunchConfiguration currentConfiguration], "current configuration");
	expect([config environment] == 0, "default launch environment");
	expect([config cloudAccountArchiveName] == nil, "no cloud launch archive");
	expect([config localAccountArchiveName] == nil, "no local launch archive");
	expect(![ICDeviceSupport isRunningUnitTests], "not running unit tests");
	ICAccountUtilities *accountUtilities = [ICAccountUtilities sharedInstance];
	expect(accountUtilities != nil && accountUtilities == [ICAccountUtilities sharedInstance], "shared account utilities");
	expect([[accountUtilities allICloudACAccounts] isEqual:[NSArray array]], "no iCloud ACAccounts");
	expect(![accountUtilities primaryICloudAccountEnabled], "primary iCloud account disabled");
	expect(![accountUtilities didChooseToMigratePrimaryICloudAccount], "primary iCloud account not migrated");
	expect([accountUtilities primaryICloudACAccount] == nil, "no primary iCloud ACAccount");
	[ICAccountUtilities registerStateHandler];
	[ICIndexerStateHandler registerStateHandler];
	[ICStateHandler addStateHandlerWithName:@"test" sysdiagnoseOnly:YES stateBlock:nil];
	ICSearchIndexer *searchIndexer = [ICSearchIndexer sharedIndexer];
	expect(searchIndexer != nil && searchIndexer == [ICSearchIndexer sharedIndexer], "shared search indexer");
	trackedDeallocated = 0;
	TrackedObject *indexerDelegate = [[TrackedObject alloc] init];
	[searchIndexer reindexIfNecessaryWithDelegate:indexerDelegate];
	[searchIndexer reindexIfNecessaryWithDelegate:nil];
	[indexerDelegate release];
	expect(trackedDeallocated == 1, "reindexIfNecessaryWithDelegate does not retain or leak delegate");
	NSString *settingsKey = @"com.darlinghq.notessupport.test.key";
	[ICSettingsUtilities setObject:@"v1" forKey:settingsKey];
	expect([[ICSettingsUtilities objectForKey:settingsKey] isEqual:@"v1"], "settings object stored");
	[ICSettingsUtilities setObject:nil forKey:settingsKey];
	expect([ICSettingsUtilities objectForKey:settingsKey] == nil, "settings object cleared");
	expect([ICSettingsUtilities objectForKey:nil] == nil, "nil settings key returns nil");
	[ICSettingsUtilities setObject:@"ignored" forKey:nil];
	NSString *boolKey = @"com.darlinghq.notessupport.test.boolKey";
	[ICSettingsUtilities setBool:YES forKey:boolKey];
	expect([[ICSettingsUtilities objectForKey:boolKey] boolValue], "settings bool stored as YES");
	[ICSettingsUtilities setBool:NO forKey:boolKey];
	expect([ICSettingsUtilities objectForKey:boolKey] != nil && ![[ICSettingsUtilities objectForKey:boolKey] boolValue], "settings bool stored as NO");
	[ICSettingsUtilities setObject:nil forKey:boolKey];
	expect([ICSettingsUtilities objectForKey:boolKey] == nil, "settings bool cleared");
	[ICSettingsUtilities setBool:YES forKey:nil];
	NSMutableAttributedString *multi = [[[NSMutableAttributedString alloc] initWithString:@" \t\nab\n "] autorelease];
	[multi addAttribute:@"k" value:@"first" range:NSMakeRange(3, 1)];
	[multi addAttribute:@"k" value:@"second" range:NSMakeRange(4, 1)];
	NSAttributedString *trimmed = [multi ic_stringByTrimmingLeadingTrailingWhitespace];
	expect([[trimmed string] isEqual:@"ab"]
	    && [[trimmed attribute:@"k" atIndex:0 effectiveRange:NULL] isEqual:@"first"]
	    && [[trimmed attribute:@"k" atIndex:1 effectiveRange:NULL] isEqual:@"second"], "trimmed attributed string keeps attribute offsets");
	NSAttributedString *leadOnly = [[[NSAttributedString alloc] initWithString:@"  hi"] autorelease];
	expect([[[leadOnly ic_stringByTrimmingLeadingTrailingWhitespace] string] isEqual:@"hi"], "leading-only whitespace trimmed");
	NSAttributedString *trailOnly = [[[NSAttributedString alloc] initWithString:@"hi \n"] autorelease];
	expect([[[trailOnly ic_stringByTrimmingLeadingTrailingWhitespace] string] isEqual:@"hi"], "trailing-only whitespace trimmed");
	NSAttributedString *noSpace = [[[NSAttributedString alloc] initWithString:@"plain"] autorelease];
	expect([[[noSpace ic_stringByTrimmingLeadingTrailingWhitespace] string] isEqual:@"plain"], "unpadded immutable string preserved");
	NSMutableAttributedString *mutPlain = [[[NSMutableAttributedString alloc] initWithString:@"keep"] autorelease];
	NSAttributedString *mutTrimmed = [mutPlain ic_stringByTrimmingLeadingTrailingWhitespace];
	[[mutPlain mutableString] appendString:@"!"];
	expect([[mutTrimmed string] isEqual:@"keep"], "no-whitespace trim returns independent copy");
	NSAttributedString *onlySpace = [[[NSAttributedString alloc] initWithString:@" \n\t "] autorelease];
	expect([[[onlySpace ic_stringByTrimmingLeadingTrailingWhitespace] string] length] == 0, "all-whitespace trims to empty");
	NSAttributedString *emptyAttr = [[[NSAttributedString alloc] init] autorelease];
	expect([[[emptyAttr ic_stringByTrimmingLeadingTrailingWhitespace] string] length] == 0, "empty attributed string trims to empty");
	NSDate *earlier = [NSDate dateWithTimeIntervalSinceReferenceDate:100];
	NSDate *later = [NSDate dateWithTimeIntervalSinceReferenceDate:200];
	expect([earlier ic_isEarlierThanDate:later], "earlier date is earlier than later date");
	expect(![later ic_isEarlierThanDate:earlier], "later date is not earlier than earlier date");
	expect(![earlier ic_isEarlierThanDate:earlier], "same date is not earlier than itself");
	expect(![earlier ic_isEarlierThanDate:nil], "nil date is not later");
	ICModelAvailabilityManager *availability = [ICModelAvailabilityManager sharedInstance];
	expect(availability != nil && availability == [ICModelAvailabilityManager sharedInstance], "model availability manager");
	[availability fetchAndCacheAsyncAvailabilities:nil];
	expect(![availability supportsCallTranscription], "call transcription unsupported");
	expect(![availability supportsPrivateCloudComputeSummary], "private cloud compute summary unsupported");
	ICWidget *widget = [ICWidget sharedWidget];
	expect(widget != nil && widget == [ICWidget sharedWidget], "shared widget");
	[widget setReloadsTimelinesAutomatically:YES];
	expect([[widget valueForKey:@"reloadsTimelinesAutomatically"] boolValue], "widget reloads timelines flag");
	[widget setReloadsTimelinesAutomatically:NO];
	expect(![[widget valueForKey:@"reloadsTimelinesAutomatically"] boolValue], "widget reloads timelines flag resets");
	ICReachability *reachability = [ICReachability sharedReachabilityForInternetConnection];
	expect(reachability != nil && reachability == [ICReachability sharedReachabilityForInternetConnection], "shared reachability");
	expect([reachability currentReachabilityStatus] == 0, "reachability status");
	expect(![reachability startNotifier], "reachability notifier");
	expect([ICAppGroupDefaults sharedAppGroupDefaults] == [NSUserDefaults standardUserDefaults], "app group defaults");
	[ICNoteListSortUtilities upgradeLegacySortTypeToNewSortTypeIfNecessary];
	expect([[ICNoteListSortUtilities sortDescriptorsForCurrentTypeIncludingPinnedNotes:YES] isEqual:[NSArray array]], "sort descriptors");
	expect([ICNoteListSortUtilities currentNoteListSortType] == 0, "default note list sort type");
	expect([ICNoteListSortUtilities tagForSortType:2] == 2, "note list sort type tag");
	expect([ICDateHeadersUtilities defaultDateHeadersType] == 0, "default date headers type");
	[ICDateHeadersUtilities setDefaultDateHeadersType:2];
	expect([ICDateHeadersUtilities defaultDateHeadersType] == 2, "setDefaultDateHeadersType updates defaultDateHeadersType");
	[ICDateHeadersUtilities setDefaultDateHeadersType:0];
	expect([ICDateHeadersUtilities defaultDateHeadersType] == 0, "setDefaultDateHeadersType restores default");
	NSUndoManager *sharedUndo = [NSUndoManager shared];
	expect(sharedUndo != nil && [sharedUndo isKindOfClass:[NSUndoManager class]] && sharedUndo == [NSUndoManager shared], "shared undo manager");
	trackedDeallocated = 0;
	ICPersistenceConfiguration *persist = [[ICPersistenceConfiguration alloc] init];
	TrackedObject *modernCtx = [[TrackedObject alloc] init];
	TrackedObject *legacyCtx = [[TrackedObject alloc] init];
	TrackedObject *legacyCtx2 = [[TrackedObject alloc] init];
	TrackedObject *modernBlkCap = [[TrackedObject alloc] init];
	TrackedObject *legacyBlkCap = [[TrackedObject alloc] init];
	__block int factoryCalls = 0;
	id (^modernFactory)(void) = ^{ ++factoryCalls; return (id)modernBlkCap; };
	id (^legacyFactory)(void) = ^{ ++factoryCalls; return (id)legacyBlkCap; };
	[persist setModernViewContext:modernCtx];
	[persist setLegacyViewContext:legacyCtx];
	[modernCtx release];
	[legacyCtx release];
	[persist setMakeModernBackgroundContext:modernFactory];
	[persist setMakeLegacyBackgroundContext:legacyFactory];
	[modernBlkCap release];
	[legacyBlkCap release];
	expect([persist modernViewContext] == modernCtx && [persist legacyViewContext] == legacyCtx && trackedDeallocated == 0, "persistence config retains view contexts and copies factory blocks");
	expect([persist makeModernBackgroundContext] != nil && [persist makeLegacyBackgroundContext] != nil, "persistence config stores background factories");
	expect([persist modernBackgroundContext] == nil && [persist legacyBackgroundContext] == nil && factoryCalls == 0, "background context getters return nil without invoking factories");
	[persist setModernViewContext:modernCtx];
	[persist setLegacyViewContext:legacyCtx];
	expect([persist modernViewContext] == modernCtx && [persist legacyViewContext] == legacyCtx && trackedDeallocated == 0, "self-assignment keeps view contexts");
	[persist setLegacyViewContext:legacyCtx2];
	[legacyCtx2 release];
	expect([persist legacyViewContext] == legacyCtx2 && trackedDeallocated == 1, "replacing legacy context releases previous");
	[persist setMakeModernBackgroundContext:nil];
	expect([persist makeModernBackgroundContext] == nil && trackedDeallocated == 2, "clearing modern factory block releases captured object");
	[persist release];
	expect(trackedDeallocated == 5, "persistence config dealloc releases remaining contexts and copied blocks");
	[ICSettingsUtilities synchronizeSettingsWithUserDefaultsForKeys:[NSArray arrayWithObject:@"k"]];
	expect([[ICArchive userDefaultsKey] isEqual:@"userDefaultsKey"], "archive key");
	expect([[ICArchive universalTypeIdentifier] isEqualToString:@"public.archive"], "archive universal type identifier");
	NSArray *mapped = [[NSArray arrayWithObjects:@"a", @"bb", @"ccc", nil] ic_map:^id(id obj) {
		NSString *s = obj;
		return [s length] > 1 ? [NSNumber numberWithUnsignedInteger:[s length]] : nil;
	}];
	expect([mapped isEqualToArray:[NSArray arrayWithObjects:[NSNumber numberWithUnsignedInteger:2], [NSNumber numberWithUnsignedInteger:3], nil]], "ic_map transforms elements and omits nil results");
	expect([[[NSArray arrayWithObject:@"a"] ic_map:nil] isEqualToArray:[NSArray array]], "ic_map with nil block returns empty array");
	__block int emptyMapCalls = 0;
	expect([[[NSArray array] ic_map:^id(id obj) { ++emptyMapCalls; return obj; }] isEqualToArray:[NSArray array]] && emptyMapCalls == 0, "ic_map on empty array does not invoke block");
	trackedDeallocated = 0;
	@autoreleasepool {
		NSArray *trackedMapped = [[NSArray arrayWithObject:@"x"] ic_map:^id(id obj) {
			(void)obj;
			return [[[TrackedObject alloc] init] autorelease];
		}];
		expect([trackedMapped count] == 1 && trackedDeallocated == 0, "ic_map retains mapped element in returned array");
	}
	expect(trackedDeallocated == 1, "ic_map does not leak intermediate array or mapped elements");

	NSCharacterSet *punct = [NSCharacterSet characterSetWithCharactersInString:@",;"];
	expect([[@"a,b;c" ic_stringByReplacingCharactersInSet:punct withString:@"-"] isEqualToString:@"a-b-c"], "replace characters in set");
	expect([[@"a,,b" ic_stringByReplacingCharactersInSet:punct withString:@"X"] isEqualToString:@"aXXb"], "replace each consecutive character in set");
	expect([[@"abc" ic_stringByReplacingCharactersInSet:nil withString:@"X"] isEqualToString:@"abc"], "nil character set leaves string unchanged");
	NSMutableString *mutStr = [NSMutableString stringWithString:@"abc"];
	NSString *detached = [mutStr ic_stringByReplacingCharactersInSet:nil withString:@"X"];
	[mutStr appendString:@"def"];
	expect([detached isEqualToString:@"abc"], "nil character set detaches from mutable receiver");
	expect([[@"" ic_stringByReplacingCharactersInSet:punct withString:@"X"] isEqualToString:@""], "empty string stays empty on character-set replace");
	expect([[@"a,b" ic_stringByReplacingCharactersInSet:punct withString:nil] isEqualToString:@"ab"], "nil replacement deletes matching characters");
	unichar attachChars[5] = { 'a', 0xFFFC, 'b', 0xFFFC, 'c' };
	NSString *withAttach = [NSString stringWithCharacters:attachChars length:5];
	expect([[withAttach ic_stringByRemovingAttachmentCharacters] isEqualToString:@"abc"], "removes U+FFFC attachment characters");
	expect([[@"plain" ic_stringByRemovingAttachmentCharacters] isEqualToString:@"plain"], "leaves string without attachment characters unchanged");
	expect([[@"" ic_stringByRemovingAttachmentCharacters] isEqualToString:@""], "empty string stays empty on attachment removal");
	expect([[@"  \t hello world \n " ic_trimmedString] isEqualToString:@"hello world"], "trims surrounding whitespace and newlines");
	expect([[@" \t\n " ic_trimmedString] isEqualToString:@""], "whitespace-only string trims to empty");
	expect([[@"" ic_trimmedString] isEqualToString:@""], "empty string trims to empty");
	NSMutableString *mutTrim = [NSMutableString stringWithString:@"plain"];
	NSString *trimmedCopy = [mutTrim ic_trimmedString];
	[mutTrim appendString:@"!"];
	expect([trimmedCopy isEqualToString:@"plain"], "trimmed string detaches from mutable receiver");

	NSArray *letters = [NSArray arrayWithObjects:@"a", @"b", @"c", nil];
	BOOL (^notA)(id, NSUInteger, BOOL *) = ^BOOL(id object, NSUInteger index, BOOL *stop) {
		(void)index;
		(void)stop;
		return ![object isEqual:@"a"];
	};
	expect([[letters ic_objectsPassingTest:notA] isEqual:[NSArray arrayWithObjects:@"b", @"c", nil]], "objects passing test");
	expect([[letters ic_objectPassingTest:notA] isEqual:@"b"], "object passing test");
	expect([[NSArray array] ic_objectPassingTest:notA] == nil, "no object passing test");
	expect([[NSArray ic_arrayFromNonNilObject:@"x"] isEqual:[NSArray arrayWithObject:@"x"]], "array from non-nil object");
	expect([[NSArray ic_arrayFromNonNilObject:nil] isEqual:[NSArray array]], "array from nil object");
	NSMutableArray *mutableFromObj = [NSMutableArray ic_arrayFromNonNilObject:@"x"];
	[mutableFromObj addObject:@"y"];
	expect([mutableFromObj isEqual:[NSArray arrayWithObjects:@"x", @"y", nil]], "mutable array from non-nil object");
	NSMutableArray *mutableFromNil = [NSMutableArray ic_arrayFromNonNilObject:nil];
	[mutableFromNil addObject:@"z"];
	expect([mutableFromNil isEqual:[NSArray arrayWithObject:@"z"]], "mutable array from nil object");
	NSArray *mixed = [NSArray arrayWithObjects:@"a", [NSNumber numberWithInt:1], @"b", nil];
	expect([[mixed ic_objectsOfClass:[NSString class]] isEqual:[NSArray arrayWithObjects:@"a", @"b", nil]], "objects of class");
	expect([[mixed ic_objectsOfClass:Nil] isEqual:[NSArray array]], "objects of Nil class");
	expect([[ICFolderCustomNoteSortType sortTypeOrderValues] isEqual:[NSArray array]], "sort type order values");
	expect([ICFolderCustomNoteSortType tagForSortTypeDirection:2] == 2, "sort type direction tag");

	Observed *observed = [[Observed alloc] init];
	Observer *observer = [[Observer alloc] init];
	static int marker, secondMarker, explicitMarker, otherMarker;
	expect(![observer ic_didAddObserverForContext:&marker inScope:"test"], "context not registered yet");
	expect(![observer ic_didAddObserverForContext:NULL inScope:NULL], "NULL context not registered yet");
	observed.value = @"old";
	[observed ic_addObserver:observer forKeyPath:@"value" context:&marker];
	[observed ic_addObserver:observer forKeyPath:@"value" context:&secondMarker];
	[observed ic_addObserver:observer forKeyPath:@"value" context:NULL];
	[observed ic_addObserver:observer forKeyPath:@"value" context:&explicitMarker explicitOptions:NSKeyValueObservingOptionInitial | NSKeyValueObservingOptionNew];
	expect([observer ic_didAddObserverForContext:&explicitMarker inScope:"explicit"], "explicit-options context is registered");
	expect(observer->recognizedInCallback && observer->context == &explicitMarker, "explicit-options initial notification fired");
	[observer ic_addObserver:observer forKeyPath:@"value" context:&marker];
	expect([observer ic_didAddObserverForContext:&marker inScope:"test"], "registered observer context is recognized");
	expect([observer ic_didAddObserverForContext:&secondMarker inScope:NULL], "second registered context is recognized with NULL scope");
	expect([observer ic_didAddObserverForContext:NULL inScope:NULL], "NULL context is recognized once registered");
	expect(![observer ic_didAddObserverForContext:&otherMarker inScope:"test"], "unregistered context is rejected");
	NSMutableString *copySame = [NSMutableString stringWithString:@"same"];
	NSDictionary *sameChange = [NSDictionary dictionaryWithObjectsAndKeys:@"same", NSKeyValueChangeOldKey, copySame, NSKeyValueChangeNewKey, nil];
	NSDictionary *nullChange = [NSDictionary dictionaryWithObjectsAndKeys:[NSNull null], NSKeyValueChangeOldKey, [NSNull null], NSKeyValueChangeNewKey, nil];
	NSDictionary *nullToValueChange = [NSDictionary dictionaryWithObjectsAndKeys:[NSNull null], NSKeyValueChangeOldKey, @"x", NSKeyValueChangeNewKey, nil];
	NSDictionary *diffChange = [NSDictionary dictionaryWithObjectsAndKeys:@"old", NSKeyValueChangeOldKey, @"new", NSKeyValueChangeNewKey, nil];
	NSDictionary *onlyNewChange = [NSDictionary dictionaryWithObject:@"new" forKey:NSKeyValueChangeNewKey];
	NSDictionary *onlyOldChange = [NSDictionary dictionaryWithObject:@"old" forKey:NSKeyValueChangeOldKey];
	expect([observer ic_shouldIgnoreObserveValue:sameChange ofObject:observed forKeyPath:@"value"], "equal distinct old and new values are ignored");
	expect([observer ic_shouldIgnoreObserveValue:nullChange ofObject:observed forKeyPath:@"value"], "null to null change is ignored");
	expect(![observer ic_shouldIgnoreObserveValue:nullToValueChange ofObject:observed forKeyPath:@"value"], "null to value change is not ignored");
	expect(![observer ic_shouldIgnoreObserveValue:diffChange ofObject:observed forKeyPath:@"value"], "different old and new values are not ignored");
	expect(![observer ic_shouldIgnoreObserveValue:onlyNewChange ofObject:observed forKeyPath:@"value"], "change without old value is not ignored");
	expect(![observer ic_shouldIgnoreObserveValue:onlyOldChange ofObject:observed forKeyPath:@"value"], "change without new value is not ignored");
	expect(![observer ic_shouldIgnoreObserveValue:nil ofObject:observed forKeyPath:@"value"], "nil change is not ignored");
	observed.value = @"new";
	expect([[observer->change objectForKey:NSKeyValueChangeOldKey] isEqual:@"old"] && [[observer->change objectForKey:NSKeyValueChangeNewKey] isEqual:@"new"], "old and new values are observed");
	expect(observer->recognizedInCallback, "observer context recognized inside KVO callback");
	observer->recognizedInCallback = NO;
	observer.value = @"self";
	expect(observer->recognizedInCallback && observer->context == &marker, "KVO-swizzled self-observer recognizes context in callback");
	[observer removeObserver:observer forKeyPath:@"value" context:&marker];
	[observed removeObserver:observer forKeyPath:@"value" context:&explicitMarker];
	[observed removeObserver:observer forKeyPath:@"value" context:NULL];
	[observed removeObserver:observer forKeyPath:@"value" context:&secondMarker];
	[observed removeObserver:observer forKeyPath:@"value" context:&marker];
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
	expect([ICKeyPathFromSelectors(NULL) isEqual:@""], "empty key path from selectors");
	expect([ICKeyPathFromSelectors(@selector(length), NULL) isEqual:@"length"], "single key path from selectors");
	expect([ICKeyPathFromSelectors(@selector(description), @selector(length), NULL) isEqual:@"description.length"], "joined key path from selectors");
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
	expect(!flag.value, "value starts off");
	flag.boolValue = YES;
	expect(flag.boolValue, "flag is set");
	expect(flag.value, "value follows setBoolValue:");
	[flag setValue:NO];
	expect(!flag.boolValue, "setValue:NO clears flag");
	expect(!flag.value, "value follows setValue:NO");
	[flag setValue:YES];
	expect(flag.boolValue, "setValue:YES sets flag");
	expect(flag.value, "value follows setValue:YES");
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
