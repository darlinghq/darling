// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UINib with tests/uikit-nib-fixtures/Layout.nib (ibtool output for
 * src/Layout.xib): constraints to a scroll view's content and frame layout
 * guides, a size class variation (the constraint for compact width stays
 * inactive on a regular width display).
 * Needs a display.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface NibLayoutOwner : NSObject
@property (nonatomic, strong) UIView *view;
@property (nonatomic, strong) UIScrollView *scroll;
@property (nonatomic, strong) UIView *content;
@property (nonatomic, strong) UIView *box;
@property (nonatomic, strong) UIView *varying;
@property (nonatomic, strong) UILabel *rich;
@end
@implementation NibLayoutOwner
@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        CHECK(argc > 1);
        NSString *path = [[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Layout.nib"];
        NSData *data = [NSData dataWithContentsOfFile:path];
        CHECK(data != nil);
        NibLayoutOwner *owner = [NibLayoutOwner new];
        [[UINib nibWithData:data bundle:nil] instantiateWithOwner:owner options:nil];
        CHECK(owner.view != nil);
        owner.view.frame = CGRectMake(0, 0, 820, 600);
        [owner.view setNeedsLayout];
        [owner.view layoutIfNeeded];

        CHECK(fabs(owner.scroll.frame.size.width - 820) < 0.5);
        CHECK(fabs(owner.scroll.frame.size.height - 300) < 0.5);
        CHECK(fabs(owner.content.frame.size.width - 820) < 0.5);
        CHECK(fabs(owner.content.frame.size.height - 900) < 0.5);
        CHECK(fabs(owner.scroll.contentSize.height - 900) < 0.5);
        CHECK(fabs(owner.box.frame.origin.y - 330) < 0.5);
        CHECK(fabs(owner.varying.frame.size.width - 300) < 0.5);
        CHECK(fabs(owner.varying.frame.origin.y - 400) < 0.5);
        CHECK([owner.rich.text isEqualToString:@"Below"]);
        CHECK(fabs(owner.rich.frame.origin.y - 460) < 0.5);
        printf("PASS\n");
        return 0;
    }
}
