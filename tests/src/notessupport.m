// CFLAGS: -Isrc/private-frameworks/NotesSupport/include -fno-objc-arc -fblocks -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesSupport -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>
#include <stdio.h>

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
}
@end

@implementation Target
- (void)fire:(id)sender
{
	(void)sender;
	++fired;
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
