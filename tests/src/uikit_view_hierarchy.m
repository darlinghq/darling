/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UIView on CALayer: hierarchy and layer order, geometry, coordinate conversion, hit testing,
 * autoresizing, layout and drawing through the layer, and the responder chain.  Expectations follow
 * Apple's public UIView, UIViewController and UIResponder documentation; the defaults checked below
 * (opaque, anchor point, layer delegate, re-adding a subview) were observed on a Mac Catalyst process
 * on macOS 27.3.  No display is needed.
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-6)

static int sLayouts, sDraws;

@interface CountingView : UIView
@end
@implementation CountingView
- (void)layoutSubviews { sLayouts++; }
- (void)drawRect:(CGRect)rect { sDraws++; }
@end

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }

        UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
        CHECK([root isKindOfClass:[UIResponder class]]);
        CHECK(root.layer != nil && root.layer.delegate == (id)root);
        CHECK(root.isOpaque && root.contentMode == UIViewContentModeScaleToFill);
        CHECK(root.userInteractionEnabled && root.autoresizesSubviews);
        CHECK(NEAR(root.layer.anchorPoint.x, 0.5) && NEAR(root.layer.anchorPoint.y, 0.5));

        // Hierarchy and the matching sublayer order.
        UIView *a = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 50, 50)];
        UIView *b = [[UIView alloc] initWithFrame:CGRectMake(100, 10, 50, 50)];
        [root addSubview:a];
        [root addSubview:b];
        CHECK(a.superview == root && root.subviews.count == 2 && root.subviews[1] == b);
        CHECK(a.layer.superlayer == root.layer);
        CHECK([root.layer.sublayers indexOfObject:a.layer] < [root.layer.sublayers indexOfObject:b.layer]);
        [root addSubview:a];   // re-adding brings to front, no duplicate
        CHECK(root.subviews.count == 2 && root.subviews[1] == a);
        CHECK([root.layer.sublayers indexOfObject:b.layer] < [root.layer.sublayers indexOfObject:a.layer]);
        [root sendSubviewToBack:a];
        CHECK(root.subviews[0] == a);
        [b removeFromSuperview];
        CHECK(b.superview == nil && b.layer.superlayer == nil && root.subviews.count == 1);
        [root insertSubview:b belowSubview:a];
        CHECK(root.subviews[0] == b && root.subviews[1] == a);
        CHECK([a isDescendantOfView:root] && ![root isDescendantOfView:a]);
        a.tag = 7;
        CHECK([root viewWithTag:7] == a);

        // Geometry: frame from center and bounds, transform changes the frame but not the bounds.
        UIView *g = [[UIView alloc] initWithFrame:CGRectMake(10, 20, 100, 50)];
        CHECK(NEAR(g.center.x, 60) && NEAR(g.center.y, 45));
        CHECK(CGRectEqualToRect(g.bounds, CGRectMake(0, 0, 100, 50)));
        g.transform = CGAffineTransformMakeScale(2, 2);
        CHECK(CGRectEqualToRect(g.frame, CGRectMake(-40, -5, 200, 100)));
        CHECK(CGRectEqualToRect(g.bounds, CGRectMake(0, 0, 100, 50)));
        g.transform = CGAffineTransformIdentity;
        g.bounds = CGRectMake(5, 5, 100, 50);    // origin shift moves the content, not the frame
        CHECK(CGRectEqualToRect(g.frame, CGRectMake(10, 20, 100, 50)));

        // Conversion and hit testing.
        UIView *outer = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
        UIView *inner = [[UIView alloc] initWithFrame:CGRectMake(50, 60, 100, 100)];
        UIView *leaf = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 20, 20)];
        [outer addSubview:inner];
        [inner addSubview:leaf];
        CGPoint p = [leaf convertPoint:CGPointMake(5, 5) toView:outer];
        CHECK(NEAR(p.x, 65) && NEAR(p.y, 75));
        p = [outer convertPoint:CGPointMake(65, 75) toView:leaf];
        CHECK(NEAR(p.x, 5) && NEAR(p.y, 5));
        CGRect r = [inner convertRect:CGRectMake(0, 0, 10, 10) toView:nil];
        CHECK(CGRectEqualToRect(r, CGRectMake(50, 60, 10, 10)));
        CHECK([outer hitTest:CGPointMake(65, 75) withEvent:nil] == leaf);
        CHECK([outer hitTest:CGPointMake(55, 65) withEvent:nil] == inner);
        CHECK([outer hitTest:CGPointMake(400, 400) withEvent:nil] == nil);
        leaf.userInteractionEnabled = NO;
        CHECK([outer hitTest:CGPointMake(65, 75) withEvent:nil] == inner);
        inner.hidden = YES;
        CHECK([outer hitTest:CGPointMake(65, 75) withEvent:nil] == outer);

        // Autoresizing: a flexible-width subview follows its superview's width change.
        UIView *container = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
        UIView *stretch = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 80, 20)];
        stretch.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleTopMargin;
        [container addSubview:stretch];
        container.frame = CGRectMake(0, 0, 150, 120);
        CHECK(CGRectEqualToRect(stretch.frame, CGRectMake(10, 30, 130, 20)));

        // layoutIfNeeded runs layoutSubviews after setNeedsLayout; drawRect: fills the layer.
        CountingView *counting = [[CountingView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
        [counting setNeedsLayout];
        [counting layoutIfNeeded];
        CHECK(sLayouts == 1);
        [counting layoutIfNeeded];
        CHECK(sLayouts == 1);
        [counting setNeedsDisplay];
        [counting.layer displayIfNeeded];
        CHECK(sDraws == 1);
        CHECK(counting.layer.contents != nil);

        // Responder chain: view -> its controller -> the controller view's superview.
        UIViewController *controller = [[UIViewController alloc] init];
        UIView *holder = [[UIView alloc] initWithFrame:CGRectZero];
        [holder addSubview:controller.view];
        UIView *child = [[UIView alloc] initWithFrame:CGRectZero];
        [controller.view addSubview:child];
        CHECK(child.nextResponder == controller.view);
        CHECK(controller.view.nextResponder == controller);
        CHECK(controller.nextResponder == holder);
        CHECK(controller.isViewLoaded);

        // Window levels as observed on macOS 27.3; the documented order is normal < status bar < alert.
        CHECK(UIWindowLevelNormal == 0 && UIWindowLevelStatusBar == 1000 && UIWindowLevelAlert == 2000);

        puts("PASS UIKit UIView hierarchy, geometry, layout and responder chain");
    }
    return 0;
}
