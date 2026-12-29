// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: UIView's subview calls ignore a nil view. addSubview:, the insertions, bringSubviewToFront: and
// sendSubviewToBack: with nil leave the subviews as they are, as does inserting relative to a nil sibling with a
// nil view.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIView *parent = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
		UIView *a = [[UIView alloc] initWithFrame:CGRectZero];
		UIView *b = [[UIView alloc] initWithFrame:CGRectZero];
		[parent addSubview:a];
		[parent addSubview:b];
		NSArray *before = [[parent subviews] copy];
		UIView *none = nil;
		[parent bringSubviewToFront:none];
		[parent sendSubviewToBack:none];
		[parent addSubview:none];
		[parent insertSubview:none atIndex:0];
		[parent insertSubview:none aboveSubview:a];
		[parent insertSubview:none belowSubview:b];
		[parent insertSubview:none aboveSubview:none];
		CHECK([[parent subviews] isEqualToArray:before]);
		[parent bringSubviewToFront:a];
		CHECK([[parent subviews] lastObject] == a);
		[parent sendSubviewToBack:a];
		CHECK([[parent subviews] firstObject] == a);
	}
	printf("OK: nil subview\n");
	return 0;
}
