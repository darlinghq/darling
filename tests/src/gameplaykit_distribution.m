// Copyright (C) 2026 Lubos Dolezel
//
// GKRandomDistribution and its subclasses: the values are what macOS 26.7.3 gives for the same calls (black
// box), including the QUIRKs of nextUniform and nextIntWithUpperBound.
#import <Foundation/Foundation.h>
#import <GameplayKit/GKRandomDistribution.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static GKRandomDistribution *uniform(NSInteger low, NSInteger high)
{
	GKRandomSource *source = [[[GKLinearCongruentialRandomSource alloc] init] autorelease];
	return [[[GKRandomDistribution alloc] initWithRandomSource:source lowestValue:low highestValue:high] autorelease];
}

// nextIntWithUpperBound: gives exactly the values low .. high.
static BOOL boundGives(GKRandomDistribution *distribution, NSUInteger bound, NSUInteger low, NSUInteger high)
{
	NSUInteger seenLow = NSUIntegerMax, seenHigh = 0;
	for (int i = 0; i < 2000; i++) {
		NSUInteger value = [distribution nextIntWithUpperBound:bound];
		seenLow = MIN(seenLow, value);
		seenHigh = MAX(seenHigh, value);
	}
	return seenLow == low && seenHigh == high;
}

static BOOL boundRaises(GKRandomDistribution *distribution, NSUInteger bound)
{
	@try {
		[distribution nextIntWithUpperBound:bound];
	} @catch (NSException *exception) {
		return [exception.name isEqualToString:NSInvalidArgumentException];
	}
	return NO;
}

int main(void)
{
	@autoreleasepool {
		CHECK(boundGives(uniform(0, 5), 0, 0, 5));
		CHECK(boundGives(uniform(0, 5), 1, 0, 0));
		CHECK(boundGives(uniform(0, 5), 3, 0, 2));
		CHECK(boundGives(uniform(1, 6), 6, 1, 5));
		CHECK(boundGives(uniform(5, 10), 5, 5, 5));
		CHECK(boundGives(uniform(5, 10), 20, 5, 10));
		CHECK(boundGives(uniform(-3, 4), 1, 0, 3));
		CHECK(boundGives(uniform(-10, -5), 3, 0, 10));
		CHECK(boundRaises(uniform(5, 10), 3));
		CHECK(boundRaises(uniform(1, 6), 0));

		CHECK([uniform(4, 4) nextUniform] == 1.0f);
		CHECK(isnan([uniform(0, 0) nextUniform]));
		GKRandomDistribution *high = uniform(5, 10);
		for (int i = 0; i < 100; i++) {
			float value = [high nextUniform];
			CHECK(value >= 0.5f && value <= 1.0f);
		}

		GKRandomDistribution *reversed = uniform(7, 3);
		CHECK(reversed.lowestValue == 7 && reversed.highestValue == 3);
		CHECK(reversed.numberOfPossibleOutcomes == (NSUInteger)-3);

		GKRandomSource *source = [[[GKLinearCongruentialRandomSource alloc] init] autorelease];
		GKGaussianDistribution *gaussian = [[[GKGaussianDistribution alloc] initWithRandomSource:source mean:10.5f
			deviation:1.3f] autorelease];
		CHECK(gaussian.lowestValue == 6 && gaussian.highestValue == 14);
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
