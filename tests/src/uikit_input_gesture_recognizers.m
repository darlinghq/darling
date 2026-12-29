/*
 * UIGestureRecognizer public behaviour that needs no input: defaults (read from
 * a Mac Catalyst process on macOS 27.3), target/action bookkeeping and the
 * view's recognizer list.  Passes on macOS under Mac Catalyst too.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); failures++; } } while (0)

@interface Delegate : NSObject <UIGestureRecognizerDelegate>
@end
@implementation Delegate
@end

int main(void)
{
    int failures = 0;
    @autoreleasepool {
        UITapGestureRecognizer *tap = [UITapGestureRecognizer new];
        CHECK(tap.numberOfTapsRequired == 1 && tap.numberOfTouchesRequired == 1);
        CHECK(tap.buttonMaskRequired == UIEventButtonMaskPrimary);
        CHECK(tap.state == UIGestureRecognizerStatePossible && tap.enabled && tap.view == nil);
        CHECK(tap.cancelsTouchesInView && !tap.delaysTouchesBegan && tap.delaysTouchesEnded);
        CHECK(tap.requiresExclusiveTouchType);
        CHECK([tap.allowedTouchTypes isEqualToArray:(@[ @0, @1, @2, @3 ])]);

        UILongPressGestureRecognizer *press = [UILongPressGestureRecognizer new];
        CHECK(press.numberOfTapsRequired == 0 && press.numberOfTouchesRequired == 1);
        CHECK(press.minimumPressDuration == 0.5 && press.allowableMovement == 10);

        UIPanGestureRecognizer *pan = [UIPanGestureRecognizer new];
        CHECK(pan.minimumNumberOfTouches == 1 && pan.maximumNumberOfTouches == UINT_MAX);
        CHECK(pan.allowedScrollTypesMask == 0);

        UISwipeGestureRecognizer *swipe = [UISwipeGestureRecognizer new];
        CHECK(swipe.numberOfTouchesRequired == 1 && swipe.direction == UISwipeGestureRecognizerDirectionRight);
        CHECK([UIPinchGestureRecognizer new].scale == 1);
        CHECK([UIRotationGestureRecognizer new].rotation == 0);

        Delegate *delegate = [Delegate new];
        tap.delegate = delegate;
        CHECK(tap.delegate == delegate);

        UIView *first = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
        UIView *second = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
        [first addGestureRecognizer:tap];
        CHECK(tap.view == first && [first.gestureRecognizers containsObject:tap]);
        /* A recognizer is attached to one view at a time. */
        [second addGestureRecognizer:tap];
        CHECK(tap.view == second && ![first.gestureRecognizers containsObject:tap]);
        [second removeGestureRecognizer:tap];
        CHECK(tap.view == nil && second.gestureRecognizers.count == 0);
        CHECK([first gestureRecognizerShouldBegin:tap]);
        CHECK(tap.numberOfTouches == 0);
    }
    printf("%s\n", failures ? "FAILED" : "PASS");
    return failures != 0;
}
