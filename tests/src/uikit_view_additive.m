#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-9)

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        Class viewClass = NSClassFromString(@"UIView");
        CHECK(viewClass != Nil);

        UIView *view = [[viewClass alloc] initWithFrame:CGRectMake(10, 20, 100, 50)];
        CHECK(NEAR(view.center.x, 60) && NEAR(view.center.y, 45));
        CHECK(CGAffineTransformIsIdentity(view.transform));
        CHECK(view.alpha == 1.0);
        CHECK(view.tag == 0);
        CHECK(!view.clipsToBounds);

        // center is the frame centre; setting it moves the origin and keeps the size.
        view.center = CGPointMake(0, 0);
        CHECK(CGRectEqualToRect(view.frame, CGRectMake(-50, -25, 100, 50)));
        view.frame = CGRectMake(5, 6, 20, 30);
        CHECK(NEAR(view.center.x, 15) && NEAR(view.center.y, 21));

        // alpha is the opacity of the view's layer.
        view.alpha = 0.25;
        CHECK(view.alpha == 0.25 && view.layer.opacity == 0.25f);
        view.layer.opacity = 0.5f;
        CHECK(view.alpha == 0.5);

        // transform is stored; center and bounds stay, and the frame is the transformed bounds' box.
        CGAffineTransform scale = CGAffineTransformMakeScale(2, 0.5);
        view.transform = scale;
        CHECK(CGAffineTransformEqualToTransform(view.transform, scale));
        CHECK(NEAR(view.center.x, 15) && NEAR(view.center.y, 21));
        CHECK(CGRectEqualToRect(view.bounds, CGRectMake(0, 0, 20, 30)));
        CHECK(CGRectEqualToRect(view.frame, CGRectMake(-5, 13.5, 40, 15)));

        view.clipsToBounds = YES;
        CHECK(view.clipsToBounds);

        // A settable tag feeds NSView's viewWithTag:.
        UIView *child = [[viewClass alloc] initWithFrame:CGRectMake(0, 0, 5, 5)];
        child.tag = 42;
        CHECK(child.tag == 42);
        [view addSubview:child];
        CHECK([view viewWithTag:42] == child);

        CHECK([[[viewClass alloc] init] tag] == 0);
        // The default tag is 0, so no view answers to -1.
        CHECK([view viewWithTag:-1] == nil);
        CHECK(CGAffineTransformIsIdentity([(UIView *)[[viewClass alloc] init] transform]));
        puts("PASS UIKit UIView additive members");
    }
    return 0;
}
