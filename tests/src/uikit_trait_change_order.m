/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A trait change on its way down the view tree: a view that answers it by
 * overriding its own style, one that is moved, and one with its own
 * -traitCollection.  Not checked on macOS, where views inherit traits only in a
 * window.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

static void check(BOOL ok, const char *what)
{
	if (!ok) {
		failures++;
		printf("FAIL: %s\n", what);
	}
}

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

@interface Stubborn : UIView
@end
@implementation Stubborn
- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	if (self.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark)
		self.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
}
@end

/* The old way to give a view other traits. */
@interface Large : UIView
@end
@implementation Large
- (UITraitCollection *)traitCollection
{
	return [UITraitCollection traitCollectionWithTraitsFromCollections:@[ [super traitCollection],
	    [UITraitCollection traitCollectionWithPreferredContentSizeCategory:UIContentSizeCategoryExtraLarge] ]];
}
@end

@interface Recorder : UIView
@property (nonatomic) UIContentSizeCategory category;
@property (nonatomic) UIUserInterfaceStyle last;
@end
@implementation Recorder
- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	self.last = self.traitCollection.userInterfaceStyle;
	self.category = self.traitCollection.preferredContentSizeCategory;
}
@end

int main(void)
{
	@autoreleasepool {
		UIWindow *root = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
		root.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
		UIView *plain = [UIView new];
		Stubborn *stubborn = [Stubborn new];
		Recorder *under = [Recorder new], *beside = [Recorder new], *deep = [Recorder new];
		[root addSubview:stubborn];
		[stubborn addSubview:under];
		[root addSubview:plain];
		[plain addSubview:beside];
		[beside addSubview:deep];
		Large *large = [Large new];
		Recorder *inLarge = [Recorder new];
		[root addSubview:large];
		[large addSubview:inLarge];
		[root layoutIfNeeded];

		root.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
		[root layoutIfNeeded];
		check(beside.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark, "a view two levels down is dark");
		check(deep.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark, "a view three levels down is dark");
		check(stubborn.traitCollection.userInterfaceStyle == UIUserInterfaceStyleLight, "a view that overrides its style stays light");
		check(under.traitCollection.userInterfaceStyle == UIUserInterfaceStyleLight, "and so does the view in it");
		check(under.last != UIUserInterfaceStyleDark, "which hears of no change to dark afterwards");

		check([inLarge.category isEqual:UIContentSizeCategoryExtraLarge] && inLarge.last == UIUserInterfaceStyleDark,
		    "a view under one with its own getter is told what that returns");

		[plain addSubview:under];
		[root layoutIfNeeded];
		check(under.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark, "moved to a dark view it is dark");
		root.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
		[root layoutIfNeeded];
		check(deep.traitCollection.userInterfaceStyle == UIUserInterfaceStyleLight
		    && under.traitCollection.userInterfaceStyle == UIUserInterfaceStyleLight, "all light again");
		check(root.traitCollection.displayScale == UIScreen.mainScreen.scale, "the scale is the screen's");
		printf("%d failures\n", failures);
	}
	return failures != 0;
}
