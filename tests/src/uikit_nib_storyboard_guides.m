// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A storyboard without safe area layout guides (ibtool output for
 * src/Legacy.storyboard): constraints to the view controller's top and bottom
 * layout guides follow the safe area, and the guides are available from the
 * controller.  Needs a display.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface LegacyController : UIViewController
@property (nonatomic, weak) UIView *bar;
@property (nonatomic, weak) UIView *foot;
@end
@implementation LegacyController
@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        CHECK(argc > 1);
        NSString *path = [[[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Legacy.storyboardc"]
            stringByStandardizingPath];
        NSString *bundlePath = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
        NSString *lproj = [bundlePath stringByAppendingPathComponent:@"Base.lproj"];
        CHECK([[NSFileManager defaultManager] createDirectoryAtPath:lproj withIntermediateDirectories:YES attributes:nil error:NULL]);
        CHECK([[NSFileManager defaultManager] copyItemAtPath:path
            toPath:[lproj stringByAppendingPathComponent:@"Legacy.storyboardc"] error:NULL]);
        UIStoryboard *storyboard = [UIStoryboard storyboardWithName:@"Legacy" bundle:[NSBundle bundleWithPath:bundlePath]];
        LegacyController *controller = [storyboard instantiateInitialViewController];
        CHECK([controller isKindOfClass:[LegacyController class]]);
        UIView *view = controller.view;
        view.frame = CGRectMake(0, 0, 820, 600);
        [view setNeedsLayout];
        [view layoutIfNeeded];
        CHECK(fabs(controller.bar.frame.origin.y - 10) < 0.5);
        CHECK(fabs(controller.bar.frame.size.width - 820) < 0.5);
        CHECK(fabs(CGRectGetMaxY(controller.foot.frame) - 580) < 0.5);
        CHECK(controller.topLayoutGuide.length == 0);

        controller.additionalSafeAreaInsets = UIEdgeInsetsMake(44, 0, 20, 0);
        [view setNeedsLayout];
        [view layoutIfNeeded];
        CHECK(controller.topLayoutGuide.length == 44);
        CHECK(controller.bottomLayoutGuide.length == 20);
        CHECK(fabs(controller.bar.frame.origin.y - 54) < 0.5);
        CHECK(fabs(CGRectGetMaxY(controller.foot.frame) - 560) < 0.5);

        UIViewController *plain = [UIViewController new];
        plain.view.frame = CGRectMake(0, 0, 300, 300);
        UIView *child = [UIView new];
        child.translatesAutoresizingMaskIntoConstraints = NO;
        [plain.view addSubview:child];
        [child.topAnchor constraintEqualToAnchor:plain.topLayoutGuide.bottomAnchor constant:5].active = YES;
        [child.heightAnchor constraintEqualToConstant:10].active = YES;
        [plain.view layoutIfNeeded];
        CHECK(plain.topLayoutGuide == plain.topLayoutGuide);
        CHECK(fabs(child.frame.origin.y - 5) < 0.5);
        [[NSFileManager defaultManager] removeItemAtPath:bundlePath error:NULL];
        printf("PASS\n");
        return 0;
    }
}
