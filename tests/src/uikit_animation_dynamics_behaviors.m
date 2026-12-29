/* UIKit Dynamics behaviours, from their documented contracts.  Needs a display. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 3.0)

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
        // The reference view has a size of its own: a tiling compositor resizes the window.
        UIView *stage = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 320, 320)];
        [window addSubview:stage];
        UIView *item = [[UIView alloc] initWithFrame:CGRectMake(100, 0, 40, 40)];
        [stage addSubview:item];
        UIDynamicAnimator *animator = [[UIDynamicAnimator alloc] initWithReferenceView:stage];

        // Gravity of magnitude 1 accelerates at 1000 points per second squared,
        // and the reference bounds stop the item.
        UIGravityBehavior *gravity = [[UIGravityBehavior alloc] initWithItems:@[item]];
        UICollisionBehavior *collision = [[UICollisionBehavior alloc] initWithItems:@[item]];
        collision.translatesReferenceBoundsIntoBoundary = YES;
        [animator addBehavior:gravity];
        [animator addBehavior:collision];
        CHECK(animator.behaviors.count == 2 && gravity.dynamicAnimator == animator);
        Spin(0.3);
        CHECK(animator.running && item.center.y > 40);
        Spin(2);
        CHECK(NEAR(item.center.y, 300));

        [animator removeAllBehaviors];
        item.center = CGPointMake(60, 60);
        [animator updateItemUsingCurrentState:item];
        UISnapBehavior *snap = [[UISnapBehavior alloc] initWithItem:item snapToPoint:CGPointMake(200, 120)];
        [animator addBehavior:snap];
        Spin(2.5);
        CHECK(NEAR(item.center.x, 200) && NEAR(item.center.y, 120));

        // A rigid attachment keeps its length under gravity.
        [animator removeAllBehaviors];
        item.center = CGPointMake(100, 100);
        UIAttachmentBehavior *rope = [[UIAttachmentBehavior alloc] initWithItem:item attachedToAnchor:CGPointMake(160, 100)];
        CHECK(rope.length == 60);
        __block NSUInteger steps = 0;
        rope.action = ^{ steps++; };
        [animator addBehavior:rope];
        [animator addBehavior:[[UIGravityBehavior alloc] initWithItems:@[item]]];
        Spin(0.5);
        CHECK(steps > 0);
        CHECK(NEAR(hypot(item.center.x - 160, item.center.y - 100), 60));

        // An instantaneous push acts once.
        [animator removeAllBehaviors];
        item.center = CGPointMake(40, 40);
        UIPushBehavior *push = [[UIPushBehavior alloc] initWithItems:@[item] mode:UIPushBehaviorModeInstantaneous];
        push.pushDirection = (CGVector){0.16, 0};
        [animator addBehavior:push];
        Spin(0.3);
        CHECK(!push.active && item.center.x > 40 && NEAR(item.center.y, 40));

        [animator removeAllBehaviors];
        CHECK(animator.behaviors.count == 0);
        puts("PASS UIKit Dynamics");
    }
    return 0;
}
