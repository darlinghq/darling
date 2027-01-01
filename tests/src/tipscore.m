// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The Objective-C names of TipsCore that the Tips app imports.

#import <Foundation/Foundation.h>
#include <stdio.h>

@interface TPSAppController : NSObject @end
@interface TPSCollection : NSObject @end
@interface TPSCommonDefines : NSObject @end
@interface TPSConstellationContentUtilities : NSObject @end
@interface TPSDocument : NSObject @end
@interface TPSTip : NSObject @end
extern NSString * const TPSAnalyticsLaunchTypeAppShortcuts;

@interface NSObject (TipsCoreTestMadeUp)
- (id)darlingTestMadeUpWith:(id)a and:(id)b;
- (id)initWithDarlingTestMadeUp:(id)value;
- (id)darlingTestOwn;
@end

@interface TestTip : TPSTip {
	int _value;
}
- (int)value;
@end

@implementation TestTip
- (id)init
{
	if ((self = [super init]))
		_value = 7;
	return self;
}
- (int)value
{
	return _value;
}
- (id)darlingTestOwn
{
	return @"own";
}
@end

static int failures;

static void expect(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	@autoreleasepool {
		Class classes[] = { [TPSAppController class], [TPSCollection class], [TPSCommonDefines class],
			[TPSConstellationContentUtilities class], [TPSDocument class], [TPSTip class] };

		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
			const char *name = class_getName(classes[i]);
			id object = [[classes[i] alloc] init];

			expect(object != nil, name);
			expect([object darlingTestMadeUpWith: @"a" and: @"b"] == nil, name);
			expect([classes[i] darlingTestMadeUpWith: @"a" and: @"b"] == nil, name);
			expect([[classes[i] alloc] initWithDarlingTestMadeUp: @"a"] == nil, name);
			[object release];
		}

		TestTip *tip = [[TestTip alloc] init];
		expect(tip != nil && [tip value] == 7, "a subclass of TPSTip calls [super init]");
		expect([tip isKindOfClass: [TPSTip class]], "the subclass is a TPSTip");
		expect([[tip darlingTestOwn] isEqualToString: @"own"], "the subclass's own method");
		expect([tip darlingTestMadeUpWith: nil and: nil] == nil, "the subclass forwards");
		expect([TestTip darlingTestMadeUpWith: nil and: nil] == nil, "the subclass's class forwards");
		[tip release];

		expect([TPSAnalyticsLaunchTypeAppShortcuts length] > 0, "TPSAnalyticsLaunchTypeAppShortcuts");
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
