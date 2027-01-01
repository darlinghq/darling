// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -framework Foundation -framework CoreGraphics
// What a collection view loads when it takes its visible part from the scroll view around it.
#import <UIKit/UIKit.h>
#include <stdio.h>

@interface UICollectionView (Private)
- (BOOL)_shouldDeriveVisibleBoundsFromContainingScrollView;
- (void)_setShouldDeriveVisibleBoundsFromContainingScrollView:(BOOL)derives;
@end

@interface Source : NSObject <UICollectionViewDataSource>
@end
@implementation Source
- (NSInteger)collectionView:(UICollectionView *)view numberOfItemsInSection:(NSInteger)section { return 100; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)view cellForItemAtIndexPath:(NSIndexPath *)path
{
	return [view dequeueReusableCellWithReuseIdentifier:@"cell" forIndexPath:path];
}
@end

static int failures;
// The items that are loaded after a layout, as "first-last".
static void expect(const char *what, UICollectionView *view, NSString *wanted)
{
	[view layoutIfNeeded];
	NSArray<NSIndexPath *> *paths = [[view indexPathsForVisibleItems] sortedArrayUsingSelector:@selector(compare:)];
	NSString *loaded = paths.count ? [NSString stringWithFormat:@"%ld-%ld", (long)[paths firstObject].item, (long)[paths lastObject].item] : @"none";
	BOOL right = [loaded isEqualToString:wanted];
	printf("%s %s: %s, expected %s\n", right ? "PASS" : "FAIL", what, loaded.UTF8String, wanted.UTF8String);
	failures += !right;
}

int main(void)
{
	@autoreleasepool {
		UIScrollView *outer = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 200)];
		outer.contentSize = CGSizeMake(100, 9000);
		UIView *between = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 9000)];
		[outer addSubview:between];
		UICollectionViewFlowLayout *layout = [[UICollectionViewFlowLayout alloc] init];
		layout.itemSize = CGSizeMake(100, 50);
		layout.minimumLineSpacing = layout.minimumInteritemSpacing = 0;
		UICollectionView *view = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 100, 5000) collectionViewLayout:layout];
		Source *source = [[Source alloc] init];
		view.dataSource = source;
		[view registerClass:[UICollectionViewCell class] forCellWithReuseIdentifier:@"cell"];
		[between addSubview:view];

		BOOL off = ![view _shouldDeriveVisibleBoundsFromContainingScrollView];
		printf("%s off by default\n", off ? "PASS" : "FAIL");
		failures += !off;
		view.scrollEnabled = NO;
		expect("off", view, @"0-99");
		[view _setShouldDeriveVisibleBoundsFromContainingScrollView:YES];
		expect("on", view, @"0-3");
		outer.contentOffset = CGPointMake(0, 1000);
		expect("scrolled", view, @"20-23");
		outer.contentOffset = CGPointMake(0, 1020);
		expect("scrolled between cells", view, @"20-24");
		view.frame = CGRectMake(0, 1100, 100, 5000);
		outer.contentOffset = CGPointMake(0, 1030);
		expect("lower, partly in view", view, @"0-2");
		outer.contentOffset = CGPointZero;
		expect("below the visible part", view, @"0-0");
		outer.contentOffset = CGPointMake(0, 7000);
		expect("above the visible part", view, @"0-0");
		outer.contentOffset = CGPointMake(0, 1100);
		expect("back in view", view, @"0-3");
		view.scrollEnabled = YES;
		expect("scrolls itself", view, @"0-99");
		view.scrollEnabled = NO;
		expect("no longer scrolls itself", view, @"0-3");
		outer.frame = CGRectMake(0, 0, 100, 400);
		outer.contentOffset = CGPointMake(0, 1150);
		expect("larger scroll view", view, @"1-8");
		view.frame = CGRectMake(0, 1100, 100, 0);
		outer.contentOffset = CGPointMake(0, 1100);
		expect("no height", view, @"0-0");
		view.frame = CGRectMake(0, 1100, 100, 5000);
		[view _setShouldDeriveVisibleBoundsFromContainingScrollView:NO];
		expect("off again", view, @"0-99");
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
