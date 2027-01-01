/* Animated view properties, keyframes and property animator scrubbing: the
 * documented contracts, read through the layer's presentation layer.  Needs a display. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 0.05)

static void Spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static UIWindow *ShowWindow(void)
{
    UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
    UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 320)];
    window.windowScene = scene;
    [window makeKeyAndVisible];
    Spin(0.2);
    return window;
}

int main(void)
{
    @autoreleasepool {
        UIWindow *window = ShowWindow();
        UIView *view = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 100, 100)];
        view.backgroundColor = [UIColor redColor];
        [window addSubview:view];

        UIViewPropertyAnimator *animator =
            [[UIViewPropertyAnimator alloc] initWithDuration:1 curve:UIViewAnimationCurveLinear
                                                  animations:^{
            view.center = CGPointMake(160, 60);
            view.transform = CGAffineTransformMakeScale(3, 3);
            view.layer.cornerRadius = 20;
            view.backgroundColor = [UIColor blueColor];
        }];
        [animator pauseAnimation];
        CHECK(animator.state == UIViewAnimatingStateActive && !animator.running);
        CHECK(view.center.x == 160);
        animator.fractionComplete = 0.5;
        CALayer *shown = [view.layer presentationLayer];
        CHECK(shown.modelLayer == view.layer);
        CHECK(NEAR(shown.position.x, 110));
        CHECK(NEAR(shown.affineTransform.a, 2));
        CHECK(NEAR(shown.cornerRadius, 10));
        CHECK(shown.backgroundColor != NULL);

        // Running it back ends at the start values.
        __block NSInteger position = -1;
        [animator addCompletion:^(UIViewAnimatingPosition p) { position = p; }];
        animator.reversed = YES;
        [animator continueAnimationWithTimingParameters:nil durationFactor:0];
        CHECK(animator.running);
        Spin(1.2);
        CHECK(position == UIViewAnimatingPositionStart);
        CHECK(view.center.x == 60 && view.transform.a == 1 && view.layer.cornerRadius == 0);

        // A rotation turns: half way of 90 degrees is 45 degrees.
        UIViewPropertyAnimator *turn =
            [[UIViewPropertyAnimator alloc] initWithDuration:1 curve:UIViewAnimationCurveLinear
                                                  animations:^{ view.transform = CGAffineTransformMakeRotation(M_PI_2); }];
        [turn pauseAnimation];
        turn.fractionComplete = 0.5;
        CGAffineTransform t = [[view.layer presentationLayer] affineTransform];
        CHECK(NEAR(t.a, 0.7) && NEAR(t.b, 0.7));
        [turn stopAnimation:NO];
        [turn finishAnimationAtPosition:UIViewAnimatingPositionEnd];
        CHECK(NEAR(view.transform.b, 1) && view.layer.animationKeys.count == 0);

        view.transform = CGAffineTransformIdentity;
        __block BOOL done = NO;
        [UIView animateKeyframesWithDuration:0.4 delay:0 options:0 animations:^{
            [UIView addKeyframeWithRelativeStartTime:0 relativeDuration:0.5 animations:^{
                view.center = CGPointMake(200, 60);
            }];
            [UIView addKeyframeWithRelativeStartTime:0.5 relativeDuration:0.5 animations:^{
                view.center = CGPointMake(200, 200);
            }];
        } completion:^(BOOL finished) { done = finished; }];
        CAAnimation *keyframes = [view.layer animationForKey:@"position"];
        CHECK([keyframes isKindOfClass:[CAKeyframeAnimation class]]);
        CHECK([[(CAKeyframeAnimation *)keyframes values] count] == 3);
        Spin(1);
        CHECK(done && view.center.y == 200);

        done = NO;
        [UIView transitionWithView:view duration:0.2 options:UIViewAnimationOptionTransitionCrossDissolve
                        animations:^{ view.backgroundColor = [UIColor greenColor]; }
                        completion:^(BOOL finished) { done = YES; }];
        CHECK([view.layer animationForKey:@"opacity"] != nil);
        Spin(0.6);
        CHECK(done);
        puts("PASS UIKit animated properties and animator");
    }
    return 0;
}
