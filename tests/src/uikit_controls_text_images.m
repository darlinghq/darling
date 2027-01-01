/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UIControl target-action and touch tracking, UIButton content, UILabel defaults and sizing, the
 * image renderer and UIImage data round trip, UIStackView arrangement and the UIGeometry string
 * functions.  Expectations follow Apple's public documentation; the UILabel and UIStackView defaults
 * and the NSStringFromCGRect format were observed on a Mac Catalyst process on macOS 27.3.  No
 * display is needed.
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-6)

@interface Target : NSObject
@property (nonatomic) NSInteger upInside, down, valueChanged;
@end
@implementation Target
- (void)up:(id)sender { self.upInside++; }
- (void)downAction:(id)sender forEvent:(UIEvent *)event { self.down++; }
- (void)changed { self.valueChanged++; }
@end

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }

        // Target-action: sendActionsForControlEvents reaches every matching registration.
        UIControl *control = [[UIControl alloc] initWithFrame:CGRectMake(0, 0, 40, 40)];
        Target *target = [[Target alloc] init];
        [control addTarget:target action:@selector(up:) forControlEvents:UIControlEventTouchUpInside];
        [control addTarget:target action:@selector(downAction:forEvent:) forControlEvents:UIControlEventTouchDown];
        [control addTarget:target action:@selector(changed) forControlEvents:UIControlEventValueChanged];
        [control sendActionsForControlEvents:UIControlEventTouchUpInside | UIControlEventValueChanged];
        CHECK(target.upInside == 1 && target.valueChanged == 1 && target.down == 0);
        [control removeTarget:target action:@selector(up:) forControlEvents:UIControlEventTouchUpInside];
        [control sendActionsForControlEvents:UIControlEventTouchUpInside];
        CHECK(target.upInside == 1);
        CHECK(control.enabled && !control.highlighted && !control.selected);

        // UIButton: per-state titles fall back to the normal state.
        UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
        [button setTitle:@"Go" forState:UIControlStateNormal];
        CHECK([[button titleForState:UIControlStateHighlighted] isEqualToString:@"Go"]);
        [button setTitle:@"Going" forState:UIControlStateHighlighted];
        button.highlighted = YES;
        CHECK([button.currentTitle isEqualToString:@"Going"]);
        button.highlighted = NO;
        CHECK([button.currentTitle isEqualToString:@"Go"]);
        CHECK([button.titleLabel.text isEqualToString:@"Go"]);
        CHECK(button.intrinsicContentSize.width > 0);

        // UILabel defaults and sizing.
        UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
        CHECK(label.numberOfLines == 1 && label.textAlignment == NSTextAlignmentNatural);
        CHECK(!label.userInteractionEnabled);
        CHECK(NEAR(label.font.pointSize, 17));
        label.text = @"Hello";
        CGSize one = label.intrinsicContentSize;
        label.text = @"Hello Hello";
        CGSize two = label.intrinsicContentSize;
        CHECK(one.width > 0 && one.height > 0 && two.width > one.width && NEAR(one.height, two.height));
        label.text = nil;
        CHECK(NEAR(label.intrinsicContentSize.width, 0));

        // The image renderer: size and scale, pixels and a PNG round trip.
        UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat defaultFormat];
        format.scale = 2;
        UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(10, 5) format:format];
        __block BOOL contextWasCurrent = NO;
        UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
            contextWasCurrent = UIGraphicsGetCurrentContext() == context.CGContext;
            [[UIColor redColor] setFill];
            [context fillRect:CGRectMake(0, 0, 10, 5)];
        }];
        CHECK(contextWasCurrent && UIGraphicsGetCurrentContext() == NULL);
        CHECK(NEAR(image.size.width, 10) && NEAR(image.size.height, 5) && NEAR(image.scale, 2));
        CHECK(CGImageGetWidth(image.CGImage) == 20 && CGImageGetHeight(image.CGImage) == 10);
        NSData *png = UIImagePNGRepresentation(image);
        CHECK(png.length > 8);
        UIImage *decoded = [UIImage imageWithData:png scale:2];
        CHECK(decoded && NEAR(decoded.size.width, 10) && NEAR(decoded.size.height, 5));

        // UIStackView: defaults, then a horizontal fill-equally arrangement with spacing.
        UIStackView *stack = [[UIStackView alloc] initWithFrame:CGRectMake(0, 0, 110, 20)];
        CHECK(stack.axis == UILayoutConstraintAxisHorizontal && stack.distribution == UIStackViewDistributionFill
              && stack.alignment == UIStackViewAlignmentFill && NEAR(stack.spacing, 0));
        UIView *left = [[UIView alloc] init], *right = [[UIView alloc] init];
        [stack addArrangedSubview:left];
        [stack addArrangedSubview:right];
        CHECK(stack.arrangedSubviews.count == 2 && left.superview == stack);
        stack.distribution = UIStackViewDistributionFillEqually;
        stack.spacing = 10;
        [stack layoutIfNeeded];
        CHECK(CGRectEqualToRect(left.frame, CGRectMake(0, 0, 50, 20)));
        CHECK(CGRectEqualToRect(right.frame, CGRectMake(60, 0, 50, 20)));
        [stack removeArrangedSubview:left];
        CHECK(stack.arrangedSubviews.count == 1 && left.superview == stack);   // documented: stays a subview

        // UIGeometry strings.
        CHECK([NSStringFromCGRect(CGRectMake(1, 2.5, 3, 4)) isEqualToString:@"{{1, 2.5}, {3, 4}}"]);
        CHECK(CGRectEqualToRect(CGRectFromString(@"{{1, 2.5}, {3, 4}}"), CGRectMake(1, 2.5, 3, 4)));
        CHECK(CGPointEqualToPoint(CGPointFromString(NSStringFromCGPoint(CGPointMake(-1, 7))), CGPointMake(-1, 7)));

        puts("PASS UIKit controls, labels, images, stack views and geometry strings");
    }
    return 0;
}
