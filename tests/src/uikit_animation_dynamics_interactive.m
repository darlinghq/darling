/* A percent driven transition scrubs the animator's animations.  Needs a display. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 2.0)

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

@interface Animator : NSObject <UIViewControllerAnimatedTransitioning, UIViewControllerTransitioningDelegate>
@property (nonatomic, strong) UIPercentDrivenInteractiveTransition *interaction;
@end

@implementation Animator
- (NSTimeInterval)transitionDuration:(id<UIViewControllerContextTransitioning>)context { return 0.4; }
- (void)animateTransition:(id<UIViewControllerContextTransitioning>)context
{
    UIView *view = [context viewForKey:UITransitionContextToViewKey];
    view.alpha = 0;
    [context.containerView addSubview:view];
    [UIView animateWithDuration:0.4 animations:^{ view.alpha = 1; }
                     completion:^(BOOL finished) {
        [context completeTransition:!context.transitionWasCancelled];
    }];
}
- (id<UIViewControllerAnimatedTransitioning>)animationControllerForPresentedController:(UIViewController *)presented presentingController:(UIViewController *)presenting sourceController:(UIViewController *)source { return self; }
- (id<UIViewControllerInteractiveTransitioning>)interactionControllerForPresentation:(id<UIViewControllerAnimatedTransitioning>)animator { return self.interaction; }
@end

int main(void)
{
    @autoreleasepool {
        UIWindow *window = ShowWindow();
        UIViewController *root = [[UIViewController alloc] init];
        window.rootViewController = root;
        Spin(0.2);

        for (int finish = 0; finish < 2; finish++) {
            Animator *animator = [[Animator alloc] init];
            animator.interaction = [[UIPercentDrivenInteractiveTransition alloc] init];
            UIViewController *modal = [[UIViewController alloc] init];
            modal.modalPresentationStyle = UIModalPresentationCustom;
            modal.transitioningDelegate = animator;
            [root presentViewController:modal animated:YES completion:nil];
            [animator.interaction updateInteractiveTransition:0.5];
            CHECK(animator.interaction.percentComplete == 0.5);
            CHECK(fabs([[modal.view.layer presentationLayer] opacity] - 0.5) < 0.05);
            if (finish)
                [animator.interaction finishInteractiveTransition];
            else
                [animator.interaction cancelInteractiveTransition];
            Spin(1);
            CHECK((root.presentedViewController == modal) == (finish == 1));
        }
        puts("PASS UIKit percent driven transition");
    }
    return 0;
}
