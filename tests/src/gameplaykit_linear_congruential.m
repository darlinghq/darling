// CFLAGS: -framework Foundation -framework GameplayKit
// Copyright (C) 2026 Darling developers
//
// GKLinearCongruentialRandomSource is documented to give the sequence of
// java.util.Random for the same seed; the expected numbers follow the Java API
// specification. GUESS: which method matches which Java method, so these numbers
// are not confirmed on macOS. Without the class this program does not link.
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

	GKLinearCongruentialRandomSource *source = [[[GKLinearCongruentialRandomSource alloc] initWithSeed: 0] autorelease];
	CHECK([source seed] == 0);
	CHECK([source nextInt] == -1155484576);
	// The seed is the state: it has moved, and another source set to it continues from here.
	CHECK([source seed] != 0);
	GKLinearCongruentialRandomSource *resumed = [[[GKLinearCongruentialRandomSource alloc] initWithSeed: [source seed]] autorelease];
	CHECK([resumed nextInt] == -723955400);
	CHECK([source nextInt] == -723955400);
	CHECK([source nextInt] == 1033096058);

	[source setSeed: 42];
	CHECK([source nextIntWithUpperBound: 10] == 0);
	CHECK([source nextIntWithUpperBound: 10] == 3);
	CHECK([source nextIntWithUpperBound: 10] == 8);
	CHECK([source nextIntWithUpperBound: 10] == 4);
	[source setSeed: 42];
	CHECK([source nextIntWithUpperBound: 16] == 11);
	float uniform = [source nextUniform];
	CHECK(uniform > 0.0546f && uniform < 0.0547f);
	CHECK([source nextBool] == YES);
	// A bound just above 2^30 rejects about half of the draws.
	[source setSeed: 42];
	CHECK([source nextIntWithUpperBound: (1 << 30) + 1] == 117392763);
	CHECK([source nextIntWithUpperBound: (1 << 30) + 1] == 102948884);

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
