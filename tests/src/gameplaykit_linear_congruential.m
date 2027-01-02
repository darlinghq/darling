// CFLAGS: -framework Foundation -framework GameplayKit
// Copyright (C) 2026 Darling developers
//
// GKLinearCongruentialRandomSource for given seeds: the numbers are what macOS 26.7.3 gives.
// Without the class this program does not link.
#import <Foundation/Foundation.h>
#import <GameplayKit/GameplayKit.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

@interface CountingSource : GKRandomSource
{
@public
	int _count;
}
@end

@implementation CountingSource
@end

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	GKLinearCongruentialRandomSource *source = [[[GKLinearCongruentialRandomSource alloc] initWithSeed: 12345] autorelease];
	CHECK([source seed] == 12345);
	CHECK([source nextInt] == 454757875);
	CHECK([source nextInt] == -866467965);
	CHECK([source nextInt] == 68972694);
	CHECK([source nextInt] == -1442951559);
	// The seed is the state: another source set to it continues from here.
	CHECK([source seed] == 186909703350221ULL);
	GKLinearCongruentialRandomSource *resumed = [[[GKLinearCongruentialRandomSource alloc] initWithSeed: [source seed]] autorelease];
	CHECK([resumed nextInt] == 184400468);
	CHECK([source nextInt] == 184400468);

	[source setSeed: UINT64_MAX];
	CHECK([source seed] == UINT64_MAX);
	CHECK([source nextInt] == -384749);
	CHECK([source seed] == 281449761806750ULL);

	[source setSeed: 12345];
	CHECK([source nextIntWithUpperBound: 100] == 75);
	CHECK([source nextIntWithUpperBound: 100] == 31);
	CHECK([source nextIntWithUpperBound: 100] == 94);
	[source setSeed: 12345];
	CHECK([source nextIntWithUpperBound: 64] == 6);
	CHECK([source nextIntWithUpperBound: 64] == 51);
	CHECK([source nextIntWithUpperBound: 64] == 1);
	[source setSeed: 12345];
	CHECK([source nextIntWithUpperBound: 3000000000u] == 454757875);
	CHECK([source nextIntWithUpperBound: 3000000000u] == 428499331);
	[source setSeed: 12345];
	CHECK([source nextIntWithUpperBound: 0] == 0);
	CHECK([source nextInt] == -866467965);
	[source setSeed: 12345];
	float uniform = [source nextUniform];
	CHECK(uniform > 0.105881f && uniform < 0.105882f);
	[source setSeed: 12345];
	CHECK([source nextBool] == NO);
	CHECK([source nextBool] == YES);
	CHECK([source nextBool] == NO);
	CHECK([source nextBool] == YES);

	[source setSeed: 12345];
	NSArray *numbers = [NSArray arrayWithObjects: @0, @1, @2, @3, @4, @5, @6, @7, nil];
	NSString *order = [[source arrayByShufflingObjectsInArray: numbers] componentsJoinedByString: @","];
	CHECK([order isEqualToString: @"2,7,3,5,0,6,4,1"]);

	// A copy and an archived source continue where the original is.
	GKLinearCongruentialRandomSource *copy = [[source copy] autorelease];
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject: source requiringSecureCoding: YES error: NULL];
	GKLinearCongruentialRandomSource *decoded = [NSKeyedUnarchiver
		unarchivedObjectOfClass: [GKLinearCongruentialRandomSource class] fromData: data error: NULL];
	CHECK(decoded != nil);
	CHECK([source seed] != 42);
	CHECK([copy seed] == [source seed] && [decoded seed] == [source seed]);
	NSInteger next = [source nextInt];
	CHECK([copy nextInt] == next);
	CHECK([decoded nextInt] == next);

	NSArray *array = [NSArray arrayWithObjects: @"a", @"b", @"c", @"d", @"e", nil];
	NSArray *shuffled = [source arrayByShufflingObjectsInArray: array];
	CHECK([shuffled count] == 5);
	CHECK([[NSSet setWithArray: shuffled] isEqualToSet: [NSSet setWithArray: array]]);

	GKRandomSource *any = [[[GKRandomSource alloc] init] autorelease];
	CHECK([any nextIntWithUpperBound: 5] < 5);
	CHECK([GKRandomSource sharedRandom] == [GKRandomSource sharedRandom]);
	// The copy of a subclass is an object of its own.
	CountingSource *counting = [[[CountingSource alloc] init] autorelease];
	CountingSource *other = [[counting copy] autorelease];
	counting->_count = 1;
	CHECK([other isKindOfClass: [CountingSource class]] && other != counting && other->_count == 0);
	CHECK([[GKRandomSource sharedRandom] nextIntWithUpperBound: 5] < 5);

	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
