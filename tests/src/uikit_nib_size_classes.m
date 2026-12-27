// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The size class variations of an interface file are applied again when the
 * view's traits change, not only when it is loaded: fonts, colours, hidden,
 * stack view axis and spacing, constraint constants and which subviews and
 * constraints are installed (tests/uikit-nib-fixtures/Variations.nib, ibtool
 * output for src/Variations.xib).  Passes on macOS 26.7.3 too.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface NibVariationsOwner : NSObject
@property (nonatomic, strong) UIView *view;
@property (nonatomic, strong) UILabel *label;
@property (nonatomic, strong) UIStackView *stack;
@property (nonatomic, strong) UIView *box;
@property (nonatomic, strong) UIView *extra;
@property (nonatomic, strong) NSLayoutConstraint *leadingConstraint;
@property (nonatomic, strong) UIView *hideme;
@property (nonatomic, strong) UIView *arranged;
@end
@implementation NibVariationsOwner
@end

static BOOL isColor(UIColor *color, CGFloat r, CGFloat g, CGFloat b)
{
    CGFloat cr = -1, cg = -1, cb = -1, ca = -1;
    [color getRed:&cr green:&cg blue:&cb alpha:&ca];
    return fabs(cr - r) < 0.02 && fabs(cg - g) < 0.02 && fabs(cb - b) < 0.02;
}

static void layout(NibVariationsOwner *owner)
{
    [owner.view updateTraitsIfNeeded];
    [owner.view setNeedsLayout];
    [owner.view layoutIfNeeded];
}

static void checkRegular(NibVariationsOwner *owner, BOOL reinstalled)
{
    CHECK(fabs(owner.label.font.pointSize - 24) < 0.5);
    CHECK(owner.stack.axis == UILayoutConstraintAxisHorizontal);
    CHECK(fabs(owner.stack.spacing - 30) < 0.5);
    CHECK(owner.arranged.superview == owner.stack);
    /* A view installed again is a plain subview of the stack view. */
    CHECK([owner.stack.arrangedSubviews containsObject:owner.arranged] == !reinstalled);
    CHECK(owner.extra.superview == owner.view);
    CHECK(fabs(owner.extra.frame.origin.x - 200) < 0.5 && fabs(owner.extra.frame.origin.y - 200) < 0.5);
    CHECK(fabs(owner.extra.frame.size.width - 100) < 0.5);
    CHECK(!owner.hideme.hidden);
    CHECK(isColor(owner.box.backgroundColor, 1, 1, 0));
    CHECK(fabs(owner.leadingConstraint.constant - 20) < 0.5);
    CHECK(fabs(owner.label.frame.origin.x - 20) < 0.5);
}

static void checkCompact(NibVariationsOwner *owner)
{
    CHECK(fabs(owner.label.font.pointSize - 11) < 0.5);
    CHECK(isColor(owner.label.textColor, 0, 0, 1));
    CHECK(owner.stack.axis == UILayoutConstraintAxisVertical);
    CHECK(fabs(owner.stack.spacing - 4) < 0.5);
    CHECK(owner.arranged.superview == nil);
    CHECK(![owner.stack.arrangedSubviews containsObject:owner.arranged]);
    CHECK(owner.extra.superview == nil);
    CHECK(owner.hideme.hidden);
    CHECK(isColor(owner.box.backgroundColor, 0, 1, 0));
    CHECK(fabs(owner.leadingConstraint.constant - 5) < 0.5);
    CHECK(fabs(owner.label.frame.origin.x - 5) < 0.5);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        CHECK(argc > 1);
        NSString *path = [[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Variations.nib"];
        NSData *data = [NSData dataWithContentsOfFile:path];
        CHECK(data != nil);
        NibVariationsOwner *owner = [NibVariationsOwner new];
        [[UINib nibWithData:data bundle:nil] instantiateWithOwner:owner options:nil];
        CHECK(owner.view != nil);
        owner.view.frame = CGRectMake(0, 0, 820, 600);
        layout(owner);
        checkRegular(owner, NO);
        CHECK(isColor(owner.label.textColor, 1, 0, 0));

        owner.view.traitOverrides.horizontalSizeClass = UIUserInterfaceSizeClassCompact;
        layout(owner);
        CHECK(owner.view.traitCollection.horizontalSizeClass == UIUserInterfaceSizeClassCompact);
        checkCompact(owner);

        owner.view.traitOverrides.horizontalSizeClass = UIUserInterfaceSizeClassRegular;
        layout(owner);
        checkRegular(owner, YES);
        CHECK(isColor(owner.label.textColor, 1, 0, 0));

        /* A change of another trait sets the variations again. */
        [owner.extra removeFromSuperview];
        owner.hideme.hidden = YES;
        owner.stack.spacing = 77;
        owner.leadingConstraint.constant = 9;
        owner.label.textColor = [UIColor colorWithRed:0 green:1 blue:1 alpha:1];
        owner.view.traitOverrides.userInterfaceStyle = UIUserInterfaceStyleDark;
        layout(owner);
        checkRegular(owner, YES);
        CHECK(isColor(owner.label.textColor, 1, 0, 0));

        /* And again, to the other size class and back. */
        owner.view.traitOverrides.horizontalSizeClass = UIUserInterfaceSizeClassCompact;
        layout(owner);
        checkCompact(owner);
        owner.view.traitOverrides.horizontalSizeClass = UIUserInterfaceSizeClassRegular;
        layout(owner);
        checkRegular(owner, YES);

        printf(failures ? "FAIL %d\n" : "PASS\n", failures);
        return failures != 0;
    }
}
