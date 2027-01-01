// A button's setters ask for a layout when the value is a new one and only then. The same results on macOS 26.7.3 in a
// Mac Catalyst process.
// Copyright (C) 2026 Lubos Dolezel
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static UIView *root;
static UIButton *button;

static void settle(void)
{
	for (int i = 0; i < 3; i++) {
		[root layoutIfNeeded];
		[[root layer] layoutIfNeeded];
	}
}

static void check(const char *what, void (^set)(BOOL other))
{
	set(NO);
	settle();
	set(NO);
	if ([[button layer] needsLayout]) {
		failures++;
		printf("FAIL: %s: the same value asks for a layout\n", what);
	}
	settle();
	set(YES);
	if (![[button layer] needsLayout]) {
		failures++;
		printf("FAIL: %s: a new value asks for no layout\n", what);
	}
	settle();
	set(NO);
	settle();
}

int main(void)
{
	@autoreleasepool {
		root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
		button = [UIButton buttonWithType:UIButtonTypeCustom];
		[button setFrame:CGRectMake(0, 0, 100, 40)];
		[root addSubview:button];
		UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(8, 8)];
		UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) { [context fillRect:CGRectMake(0, 0, 8, 8)]; }];
		UIImage *image2 = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) { [context fillRect:CGRectMake(0, 0, 4, 4)]; }];
		UIEdgeInsets insets = UIEdgeInsetsMake(1, 2, 3, 4), insets2 = UIEdgeInsetsMake(2, 2, 3, 4);

		check("contentEdgeInsets", ^(BOOL other) { [button setContentEdgeInsets:other ? insets2 : insets]; });
		check("titleEdgeInsets", ^(BOOL other) { [button setTitleEdgeInsets:other ? insets2 : insets]; });
		check("imageEdgeInsets", ^(BOOL other) { [button setImageEdgeInsets:other ? insets2 : insets]; });
		check("title", ^(BOOL other) { [button setTitle:other ? @"Two" : @"One" forState:UIControlStateNormal]; });
		check("title color", ^(BOOL other) { [button setTitleColor:other ? [UIColor blueColor] : [UIColor redColor] forState:UIControlStateNormal]; });
		check("image", ^(BOOL other) { [button setImage:other ? image2 : image forState:UIControlStateNormal]; });
		check("background image", ^(BOOL other) { [button setBackgroundImage:other ? image2 : image forState:UIControlStateNormal]; });
		check("enabled", ^(BOOL other) { [button setEnabled:!other]; });
		check("selected", ^(BOOL other) { [button setSelected:other]; });
		check("highlighted", ^(BOOL other) { [button setHighlighted:other]; });
		check("attributed title", ^(BOOL other) {
			[button setAttributedTitle:[[NSAttributedString alloc] initWithString:other ? @"B" : @"A"] forState:UIControlStateNormal];
		});
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
