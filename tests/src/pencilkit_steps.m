/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The points that PKStrokePath enumerates in a range, as measured on macOS 26.7.3, and an archived ink. */

#import <AppKit/AppKit.h>
#import <PencilKit/PencilKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expect(const char *what, const double *expected, int count, void (^walk)(void (^)(PKStrokePoint *, BOOL *)))
{
	__block int found = 0;
	__block BOOL right = YES;
	walk(^(PKStrokePoint *point, BOOL *stop) {
		if (found >= count || fabs(point.location.x / 30 - expected[found]) > 0.002)
			right = NO;
		if (++found > count)
			*stop = YES;
	});
	right = right && found == count;
	printf("%s: %s\n", right ? "ok" : "FAIL", what);
	failures += !right;
}

int main(void)
{
	@autoreleasepool {
		NSMutableArray<PKStrokePoint *> *points = [NSMutableArray array];
		for (int i = 0; i < 4; ++i)
			[points addObject:[[PKStrokePoint alloc] initWithLocation:CGPointMake(i * 30, 0) timeOffset:i * 0.1 size:CGSizeMake(4, 4)
									   opacity:1 force:1 azimuth:0 altitude:1]];
		PKStrokePath *path = [[PKStrokePath alloc] initWithControlPoints:points creationDate:[NSDate date]];
		PKFloatRange *whole = [[PKFloatRange alloc] initWithLowerBound:0 upperBound:3];
		PKFloatRange *part = [[PKFloatRange alloc] initWithLowerBound:0.5 upperBound:2];

		expect("steps, whole path", (double[]){ 0, 0.4, 0.8, 1.2, 1.6, 2, 2.4, 2.8, 3 }, 9, ^(void (^block)(PKStrokePoint *, BOOL *)) {
			[path enumerateInterpolatedPointsInRange:whole strideByParametricStep:0.4 usingBlock:block];
		});
		expect("steps, a part", (double[]){ 0.5, 0.9, 1.3, 1.7, 2 }, 5, ^(void (^block)(PKStrokePoint *, BOOL *)) {
			[path enumerateInterpolatedPointsInRange:part strideByParametricStep:0.4 usingBlock:block];
		});
		expect("time, a part", (double[]){ 0.5, 1.2, 1.9, 2 }, 4, ^(void (^block)(PKStrokePoint *, BOOL *)) {
			[path enumerateInterpolatedPointsInRange:part strideByTime:0.07 usingBlock:block];
		});
		expect("distance, a part", (double[]){ 0.5, 1.1667, 1.8333, 2 }, 4, ^(void (^block)(PKStrokePoint *, BOOL *)) {
			[path enumerateInterpolatedPointsInRange:part strideByDistance:20 usingBlock:block];
		});
		__block int calls = 0;
		[path enumerateInterpolatedPointsInRange:whole strideByParametricStep:0.4 usingBlock:^(PKStrokePoint *point, BOOL *stop) {
			*stop = ++calls == 2;
		}];
		printf("%s: a walk can be stopped\n", calls == 2 ? "ok" : "FAIL");
		failures += calls != 2;

		PKInk *ink = [[PKInk alloc] initWithInkType:PKInkTypeMarker color:[NSColor blackColor]];
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject:ink requiringSecureCoding:YES error:NULL];
		PKInk *back = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[PKInk class] fromData:data error:NULL] : nil;
		BOOL same = [back.inkType isEqual:PKInkTypeMarker] && fabs(back.color.alphaComponent - 1) < 0.001 && [back isEqual:ink];
		printf("%s: an ink survives an archive\n", same ? "ok" : "FAIL");
		failures += !same;
	}
	printf(failures ? "FAIL: %d checks\n" : "PASS: pencilkit_steps\n", failures);
	return failures != 0;
}
