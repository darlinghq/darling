/* UIView block animations and UIViewPropertyAnimator, from their documented
 * contracts: model values change at once, completion handlers run later, an
 * animated change of a view in a shown window has a Core Animation animation on
 * its layer, others do not.  Needs a display. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

int main(void)
{
    @autoreleasepool {
        UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
        UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
        window.windowScene = scene;
        [window makeKeyAndVisible];
        Spin(0.2);

        UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 20, 20)];
        __block int done = 0;
        __block BOOL finishedValue = NO;

        // Outside a window nothing is animated, but the completion still runs, later.
        [UIView animateWithDuration:0.2 animations:^{ view.alpha = 0.5; }
                         completion:^(BOOL finished) { done++; finishedValue = finished; }];
        CHECK(view.alpha == 0.5 && done == 0 && view.layer.animationKeys.count == 0);
        Spin(0.1);
        CHECK(done == 1 && finishedValue);

        [window addSubview:view];
        view.center = CGPointMake(30, 30);
        CHECK(view.layer.animationKeys.count == 0);

        done = 0;
        [UIView animateWithDuration:0.3 animations:^{
            view.center = CGPointMake(100, 100);
            view.alpha = 1;
        } completion:^(BOOL finished) { done++; finishedValue = finished; }];
        CHECK(view.center.x == 100);
        CHECK([view.layer animationForKey:@"position"] != nil);
        CHECK([view.layer animationForKey:@"opacity"] != nil);
        CHECK([view.layer animationForKey:@"position"].duration == 0.3);
        CHECK(done == 0);
        Spin(1);
        CHECK(done == 1 && finishedValue);
        CHECK([view.layer animationForKey:@"position"] == nil);

        [UIView performWithoutAnimation:^{ view.center = CGPointMake(20, 20); }];
        CHECK(view.layer.animationKeys.count == 0);

        // A later block takes over a running animation: the first is unfinished.
        __block int firstState = -1;
        [UIView animateWithDuration:1 animations:^{ view.center = CGPointMake(150, 150); }
                         completion:^(BOOL finished) { firstState = finished; }];
        [UIView animateWithDuration:0.1 animations:^{ view.center = CGPointMake(40, 40); }];
        Spin(0.1);
        CHECK(firstState == 0);
        Spin(0.3);

        UIViewPropertyAnimator *animator =
            [[UIViewPropertyAnimator alloc] initWithDuration:0.2 curve:UIViewAnimationCurveLinear
                                                  animations:^{ view.alpha = 0.25; }];
        __block NSInteger position = -1;
        [animator addCompletion:^(UIViewAnimatingPosition p) { position = p; }];
        CHECK(animator.state == UIViewAnimatingStateInactive && !animator.running && view.alpha == 1);
        [animator startAnimation];
        CHECK(animator.state == UIViewAnimatingStateActive && animator.running && view.alpha == 0.25);
        Spin(1);
        CHECK(position == UIViewAnimatingPositionEnd && animator.state == UIViewAnimatingStateInactive);

        puts("PASS UIKit view animations");
    }
    return 0;
}
