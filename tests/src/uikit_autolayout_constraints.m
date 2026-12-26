/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UIKit Auto Layout: anchors, constraints, layout guides, safe area and margins, intrinsic
 * sizes, fitting sizes, the update-constraints cycle and UIStackView.  Expectations follow
 * Apple's public documentation; the system spacing, the stack view defaults, the view that
 * takes up a stack's spare length and the readable width were observed on a Mac Catalyst
 * process on macOS 27.3, the order in which its views give way on macOS 26.7.3.  No display is needed.
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)
#define FRAME(v, px, py, pw, ph) CHECK(fabs((v).frame.origin.x - (px)) < 0.01 && fabs((v).frame.origin.y - (py)) < 0.01 \
    && fabs((v).frame.size.width - (pw)) < 0.01 && fabs((v).frame.size.height - (ph)) < 0.01)

static int failures;

@interface Sized : UIView
@property (nonatomic) CGSize size;
@end
@implementation Sized
- (CGSize)intrinsicContentSize { return self.size; }
@end

@interface Updating : UIView
@property (nonatomic) int updates;
@end
@implementation Updating
- (void)updateConstraints
{
    if (self.updates++ == 0) {
        UIView *child = self.subviews[0];
        [NSLayoutConstraint activateConstraints:@[
            [child.leadingAnchor constraintEqualToAnchor:self.leadingAnchor constant:3],
            [child.topAnchor constraintEqualToAnchor:self.topAnchor constant:4],
            [child.widthAnchor constraintEqualToConstant:10], [child.heightAnchor constraintEqualToConstant:11]]];
    }
    [super updateConstraints];
}
@end

static UIView *child(UIView *parent, Class cls)
{
    UIView *view = [[cls alloc] initWithFrame:CGRectZero];
    view.translatesAutoresizingMaskIntoConstraints = NO;
    [parent addSubview:view];
    return view;
}

static void testAnchors(void)
{
    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
    CHECK(host.translatesAutoresizingMaskIntoConstraints);
    UIView *view = child(host, [UIView class]);
    NSLayoutConstraint *width = [view.widthAnchor constraintEqualToAnchor:host.widthAnchor multiplier:0.5];
    CHECK(!width.active);
    [NSLayoutConstraint activateConstraints:@[width,
        [view.leadingAnchor constraintEqualToAnchor:host.leadingAnchor constant:10],
        [view.topAnchor constraintEqualToAnchor:host.topAnchor constant:20],
        [view.heightAnchor constraintEqualToConstant:30]]];
    CHECK(width.active && host.constraints.count == 3 && view.constraints.count == 1);
    [host layoutIfNeeded];
    FRAME(view, 10, 20, 100, 30);

    /* A changed constant and a changed superview size are laid out again. */
    width.constant = 5;
    [host layoutIfNeeded];
    FRAME(view, 10, 20, 105, 30);
    host.frame = CGRectMake(0, 0, 400, 100);
    [host layoutIfNeeded];
    FRAME(view, 10, 20, 205, 30);

    UIView *next = child(host, [UIView class]);
    [NSLayoutConstraint activateConstraints:@[
        [next.leadingAnchor constraintEqualToSystemSpacingAfterAnchor:view.trailingAnchor multiplier:1],
        [next.topAnchor constraintEqualToAnchor:view.bottomAnchor constant:2],
        [next.widthAnchor constraintEqualToConstant:4], [next.heightAnchor constraintEqualToConstant:5]]];
    [host layoutIfNeeded];
    FRAME(next, 223, 52, 4, 5);

    /* Removing a view removes the constraints that relate it to views outside it. */
    [view removeFromSuperview];
    CHECK(!width.active && host.constraints.count == 0);
}

static void testAutoresizing(void)
{
    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    UIView *sized = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 80, 80)];
    sized.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [host addSubview:sized];
    UIView *pinned = child(host, [UIView class]);
    [NSLayoutConstraint activateConstraints:@[[pinned.trailingAnchor constraintEqualToAnchor:sized.trailingAnchor],
        [pinned.topAnchor constraintEqualToAnchor:sized.topAnchor], [pinned.widthAnchor constraintEqualToConstant:10],
        [pinned.heightAnchor constraintEqualToConstant:10]]];
    host.frame = CGRectMake(0, 0, 200, 100);
    [host layoutIfNeeded];
    FRAME(sized, 10, 10, 180, 80);
    FRAME(pinned, 180, 10, 10, 10);
}

static void testGuides(void)
{
    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 1200, 100)];
    UILayoutGuide *guide = [[UILayoutGuide alloc] init];
    [host addLayoutGuide:guide];
    CHECK(guide.owningView == host && host.layoutGuides.count == 1);
    [NSLayoutConstraint activateConstraints:@[[guide.leftAnchor constraintEqualToAnchor:host.leftAnchor constant:5],
        [guide.topAnchor constraintEqualToAnchor:host.topAnchor], [guide.widthAnchor constraintEqualToConstant:50],
        [guide.heightAnchor constraintEqualToAnchor:host.heightAnchor]]];
    CHECK(CGRectEqualToRect(guide.layoutFrame, CGRectMake(5, 0, 50, 100)));

    CHECK(UIEdgeInsetsEqualToEdgeInsets(host.safeAreaInsets, UIEdgeInsetsZero));
    host.layoutMargins = UIEdgeInsetsMake(1, 2, 3, 4);
    CHECK(CGRectEqualToRect(host.layoutMarginsGuide.layoutFrame, CGRectMake(2, 1, 1194, 96)));
    CHECK(CGRectEqualToRect(host.safeAreaLayoutGuide.layoutFrame, host.bounds));
    CHECK(fabs(host.readableContentGuide.layoutFrame.size.width - 920) < 0.01);
    CHECK(fabs(CGRectGetMidX(host.readableContentGuide.layoutFrame) - 599) < 0.01);

    /* A view controller adds to its view's safe area, and subviews get their part. */
    UIViewController *controller = [[UIViewController alloc] init];
    controller.view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    controller.additionalSafeAreaInsets = UIEdgeInsetsMake(10, 0, 0, 0);
    UIView *inner = [[UIView alloc] initWithFrame:CGRectMake(0, 4, 100, 50)];
    [controller.view addSubview:inner];
    CHECK(UIEdgeInsetsEqualToEdgeInsets(controller.view.safeAreaInsets, UIEdgeInsetsMake(10, 0, 0, 0)));
    CHECK(UIEdgeInsetsEqualToEdgeInsets(inner.safeAreaInsets, UIEdgeInsetsMake(6, 0, 0, 0)));
    CHECK(CGRectEqualToRect(controller.view.safeAreaLayoutGuide.layoutFrame, CGRectMake(0, 10, 100, 90)));
    UILayoutGuide *region = [controller.view layoutGuideForLayoutRegion:
        [UIViewLayoutRegion safeAreaLayoutRegionWithCornerAdaptation:UIViewLayoutRegionAdaptivityAxisNone]];
    CHECK(region == controller.view.safeAreaLayoutGuide);
}

static void testSizes(void)
{
    UIView *plain = [[UIView alloc] init];
    CHECK(plain.intrinsicContentSize.width == UIViewNoIntrinsicMetric);
    CHECK([plain contentHuggingPriorityForAxis:UILayoutConstraintAxisHorizontal] == UILayoutPriorityDefaultLow);
    CHECK([plain contentCompressionResistancePriorityForAxis:UILayoutConstraintAxisVertical] == UILayoutPriorityDefaultHigh);

    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    Sized *sized = (Sized *)child(host, [Sized class]);
    sized.size = CGSizeMake(30, 20);
    [sized invalidateIntrinsicContentSize];
    [NSLayoutConstraint activateConstraints:@[[sized.leadingAnchor constraintEqualToAnchor:host.leadingAnchor],
        [sized.topAnchor constraintEqualToAnchor:host.topAnchor]]];
    [host layoutIfNeeded];
    FRAME(sized, 0, 0, 30, 20);
    sized.size = CGSizeMake(40, 21);
    [sized invalidateIntrinsicContentSize];
    [host layoutIfNeeded];
    FRAME(sized, 0, 0, 40, 21);

    UIView *box = [[UIView alloc] init];
    box.translatesAutoresizingMaskIntoConstraints = NO;
    Sized *content = (Sized *)child(box, [Sized class]);
    content.size = CGSizeMake(30, 20);
    [NSLayoutConstraint activateConstraints:@[[content.leadingAnchor constraintEqualToAnchor:box.leadingAnchor constant:5],
        [content.trailingAnchor constraintEqualToAnchor:box.trailingAnchor constant:-5],
        [content.topAnchor constraintEqualToAnchor:box.topAnchor],
        [content.bottomAnchor constraintEqualToAnchor:box.bottomAnchor]]];
    CGSize size = [box systemLayoutSizeFittingSize:UILayoutFittingCompressedSize];
    CHECK(fabs(size.width - 40) < 0.01 && fabs(size.height - 20) < 0.01);
    size = [box systemLayoutSizeFittingSize:CGSizeMake(100, 0) withHorizontalFittingPriority:UILayoutPriorityRequired
                  verticalFittingPriority:UILayoutPriorityFittingSizeLevel];
    CHECK(fabs(size.width - 100) < 0.01 && fabs(size.height - 20) < 0.01);
}

static void testUpdateConstraints(void)
{
    Updating *host = [[Updating alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
    UIView *view = child(host, [UIView class]);
    CHECK(host.needsUpdateConstraints);
    [host layoutIfNeeded];
    CHECK(host.updates == 1 && !host.needsUpdateConstraints);
    FRAME(view, 3, 4, 10, 11);
    [host setNeedsUpdateConstraints];
    [host layoutIfNeeded];
    CHECK(host.updates == 2);
}

static void testStack(void)
{
    Sized *first = [[Sized alloc] init], *second = [[Sized alloc] init];
    first.size = second.size = CGSizeMake(30, 20);
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[first, second]];
    CHECK(!first.translatesAutoresizingMaskIntoConstraints && stack.translatesAutoresizingMaskIntoConstraints);
    CHECK(stack.intrinsicContentSize.width == UIViewNoIntrinsicMetric);
    CGSize size = [stack systemLayoutSizeFittingSize:UILayoutFittingCompressedSize];
    CHECK(fabs(size.width - 60) < 0.01 && fabs(size.height - 20) < 0.01);

    stack.frame = CGRectMake(0, 0, 300, 40);
    [stack layoutIfNeeded];
    FRAME(first, 0, 0, 270, 40);
    FRAME(second, 270, 0, 30, 40);

    stack.distribution = UIStackViewDistributionFillEqually;
    stack.spacing = 10;
    [stack layoutIfNeeded];
    FRAME(first, 0, 0, 145, 40);
    FRAME(second, 155, 0, 145, 40);

    stack.distribution = UIStackViewDistributionEqualSpacing;
    stack.alignment = UIStackViewAlignmentCenter;
    [stack layoutIfNeeded];
    FRAME(first, 0, 10, 30, 20);
    FRAME(second, 270, 10, 30, 20);

    second.hidden = YES;
    stack.distribution = UIStackViewDistributionFill;
    stack.alignment = UIStackViewAlignmentFill;
    [stack layoutIfNeeded];
    FRAME(first, 0, 0, 300, 40);

    second.hidden = NO;
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 0;
    stack.layoutMarginsRelativeArrangement = YES;
    stack.layoutMargins = UIEdgeInsetsMake(2, 3, 4, 5);
    [stack layoutIfNeeded];
    FRAME(first, 3, 2, 292, 14);
    FRAME(second, 3, 16, 292, 20);
}

/* Three views of 100 points each in 170: who gives way first. Covers a QUIRK of UIStackView:
 * the order is reversed in a stack view that is arranged in another one. */
static void testStackGiveWay(void)
{
    for (int axis = 0; axis < 2; axis++) {
        NSMutableArray<Sized *> *views = [NSMutableArray array];
        for (int i = 0; i < 3; i++) {
            Sized *view = [[Sized alloc] init];
            view.size = CGSizeMake(100, 100);
            [views addObject:view];
        }
        UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:views];
        stack.axis = axis;
        UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 500, 500)];
        UIStackView *outer = [[UIStackView alloc] init];
        outer.axis = UILayoutConstraintAxisVertical;
        outer.alignment = UIStackViewAlignmentLeading;
        outer.translatesAutoresizingMaskIntoConstraints = NO;
        stack.translatesAutoresizingMaskIntoConstraints = NO;
        [host addSubview:outer];
        for (int pass = 0; pass < 2; pass++) { // by itself, then arranged in another
            BOOL nested = pass == 1;
            if (nested)
                [outer addArrangedSubview:stack];
            else
                [host addSubview:stack];
            NSLayoutDimension *length = axis ? stack.heightAnchor : stack.widthAnchor;
            NSLayoutDimension *thickness = axis ? stack.widthAnchor : stack.heightAnchor;
            NSArray *constraints = @[[length constraintEqualToConstant:170], [thickness constraintEqualToConstant:100],
                [stack.leadingAnchor constraintEqualToAnchor:host.leadingAnchor],
                [stack.topAnchor constraintEqualToAnchor:host.topAnchor]];
            [NSLayoutConstraint activateConstraints:constraints];
            [host layoutIfNeeded];
            for (int i = 0; i < 3; i++) {
                CGSize size = views[i].frame.size;
                CGFloat expected = i == 1 ? 70 : (i == 0) == nested ? 100 : 0;
                CHECK(fabs((axis ? size.height : size.width) - expected) < 0.01);
            }
            [NSLayoutConstraint deactivateConstraints:constraints];
        }
    }
}

static UIScrollView *scrollIn(UIView *host, UIScrollView *scroll)
{
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    [host addSubview:scroll];
    [NSLayoutConstraint activateConstraints:@[
        [scroll.leadingAnchor constraintEqualToAnchor:host.leadingAnchor],
        [scroll.topAnchor constraintEqualToAnchor:host.topAnchor],
        [scroll.widthAnchor constraintEqualToConstant:200], [scroll.heightAnchor constraintEqualToConstant:100]]];
    return scroll;
}

static NSArray *edges(UIView *view, id to)
{
    return @[[view.leadingAnchor constraintEqualToAnchor:[to leadingAnchor]], [view.topAnchor constraintEqualToAnchor:[to topAnchor]],
        [view.trailingAnchor constraintEqualToAnchor:[to trailingAnchor]], [view.bottomAnchor constraintEqualToAnchor:[to bottomAnchor]]];
}

static UIView *box(UIView *parent, CGFloat width, CGFloat height)
{
    UIView *view = child(parent, [UIView class]);
    [NSLayoutConstraint activateConstraints:@[[view.widthAnchor constraintEqualToConstant:width],
        [view.heightAnchor constraintEqualToConstant:height]]];
    return view;
}

#define CONTENT(s, w, h) CHECK((s).contentSize.width == (w) && (s).contentSize.height == (h))

/* Constraints between a scroll view's edges and what it scrolls describe the content, not the
 * frame (Auto Layout Guide, "Working with Scroll Views"); its centre and size stay the frame's.
 * The expected values were observed on macOS 26.7.3. */
static void testScrollViewEdges(void)
{
    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 500, 500)];

    /* Larger and smaller than the frame. */
    for (int small = 0; small < 2; small++) {
        UIScrollView *scroll = scrollIn(host, [[UIScrollView alloc] init]);
        UIView *content = box(scroll, small ? 50 : 300, small ? 30 : 400);
        [NSLayoutConstraint activateConstraints:edges(content, scroll)];
        [host layoutIfNeeded];
        FRAME(content, 0, 0, small ? 50 : 300, small ? 30 : 400);
        CONTENT(scroll, small ? 50 : 300, small ? 30 : 400);
        FRAME(scroll, 0, 0, 200, 100);
        [scroll removeFromSuperview];
    }

    /* The width of the frame; a changed constant; a scrolled view. */
    UIScrollView *scroll = scrollIn(host, [[UIScrollView alloc] init]);
    UIView *content = child(scroll, [UIView class]);
    NSLayoutConstraint *bottom = [scroll.bottomAnchor constraintEqualToAnchor:content.bottomAnchor];
    [NSLayoutConstraint activateConstraints:@[
        [content.leadingAnchor constraintEqualToAnchor:scroll.leadingAnchor],
        [content.topAnchor constraintEqualToAnchor:scroll.topAnchor],
        [content.trailingAnchor constraintEqualToAnchor:scroll.trailingAnchor],
        bottom, [content.widthAnchor constraintEqualToAnchor:scroll.widthAnchor],
        [content.heightAnchor constraintEqualToConstant:400]]];
    [host layoutIfNeeded];
    FRAME(content, 0, 0, 200, 400);
    CONTENT(scroll, 200, 400);
    scroll.contentOffset = CGPointMake(0, 70);
    bottom.constant = 10;
    [host layoutIfNeeded];
    FRAME(content, 0, 0, 200, 400);
    CONTENT(scroll, 200, 410);
    CHECK(scroll.contentOffset.y == 70);
    [scroll removeFromSuperview];

    /* A grandchild. */
    scroll = scrollIn(host, [[UIScrollView alloc] init]);
    UIView *middle = box(scroll, 10, 10);
    UIView *inner = box(middle, 250, 350);
    [NSLayoutConstraint activateConstraints:@[[middle.leadingAnchor constraintEqualToAnchor:scroll.leadingAnchor],
        [middle.topAnchor constraintEqualToAnchor:scroll.topAnchor]]];
    [NSLayoutConstraint activateConstraints:edges(inner, scroll)];
    [host layoutIfNeeded];
    FRAME(inner, 0, 0, 250, 350);
    CONTENT(scroll, 250, 350);
    [scroll removeFromSuperview];

    /* A view outside sees the frame. */
    scroll = scrollIn(host, [[UIScrollView alloc] init]);
    content = box(scroll, 300, 400);
    [NSLayoutConstraint activateConstraints:edges(content, scroll)];
    UIView *outside = box(host, 20, 20);
    [NSLayoutConstraint activateConstraints:@[[outside.topAnchor constraintEqualToAnchor:scroll.bottomAnchor],
        [outside.leadingAnchor constraintEqualToAnchor:scroll.trailingAnchor]]];
    [host layoutIfNeeded];
    FRAME(outside, 200, 100, 20, 20);
    CONTENT(scroll, 300, 400);
    [outside removeFromSuperview];
    [scroll removeFromSuperview];

    /* The content and frame layout guides used directly. */
    scroll = scrollIn(host, [[UIScrollView alloc] init]);
    content = child(scroll, [UIView class]);
    [NSLayoutConstraint activateConstraints:edges(content, scroll.contentLayoutGuide)];
    [NSLayoutConstraint activateConstraints:@[
        [content.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
        [content.heightAnchor constraintEqualToConstant:400]]];
    UIView *stays = box(scroll, 20, 20);
    [NSLayoutConstraint activateConstraints:@[
        [stays.bottomAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.bottomAnchor],
        [stays.trailingAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.trailingAnchor]]];
    [host layoutIfNeeded];
    FRAME(content, 0, 0, 200, 400);
    FRAME(stays, 180, 80, 20, 20);
    CONTENT(scroll, 200, 400);
    scroll.contentOffset = CGPointMake(0, 70);
    [host layoutIfNeeded];
    FRAME(content, 0, 0, 200, 400);
    FRAME(stays, 180, 150, 20, 20);
    [scroll removeFromSuperview];

    /* The centre is the frame's, and says nothing about the content's width. */
    scroll = scrollIn(host, [[UIScrollView alloc] init]);
    content = box(scroll, 100, 300);
    [NSLayoutConstraint activateConstraints:@[[content.centerXAnchor constraintEqualToAnchor:scroll.centerXAnchor],
        [content.topAnchor constraintEqualToAnchor:scroll.topAnchor],
        [content.bottomAnchor constraintEqualToAnchor:scroll.bottomAnchor]]];
    [host layoutIfNeeded];
    FRAME(content, 50, 0, 100, 300);
    CONTENT(scroll, 0, 300);
    [scroll removeFromSuperview];

    /* Table and collection views keep their own content size. */
    UIScrollView *lists[] = {[[UITableView alloc] init], [[UICollectionView alloc] initWithFrame:CGRectZero
            collectionViewLayout:[[UICollectionViewFlowLayout alloc] init]]};
    for (int i = 0; i < 2; i++) {
        scroll = scrollIn(host, lists[i]);
        [host layoutIfNeeded];
        CGSize own = scroll.contentSize;
        content = box(scroll, 50, 20);
        [NSLayoutConstraint activateConstraints:@[[content.centerXAnchor constraintEqualToAnchor:scroll.centerXAnchor],
            [content.centerYAnchor constraintEqualToAnchor:scroll.centerYAnchor]]];
        UIView *corner = box(scroll, 40, 30);
        [NSLayoutConstraint activateConstraints:@[[corner.trailingAnchor constraintEqualToAnchor:scroll.trailingAnchor],
            [corner.bottomAnchor constraintEqualToAnchor:scroll.bottomAnchor]]];
        [host layoutIfNeeded];
        FRAME(content, 75, 40, 50, 20);
        FRAME(corner, -40, -30, 40, 30);
        CHECK(CGSizeEqualToSize(scroll.contentSize, own));
        [scroll removeFromSuperview];
    }

    /* A content size the program sets stays when constraints do not give one. */
    scroll = scrollIn(host, [[UIScrollView alloc] init]);
    scroll.contentSize = CGSizeMake(500, 600);
    content = box(scroll, 50, 20);
    [host layoutIfNeeded];
    CONTENT(scroll, 500, 600);
    [NSLayoutConstraint activateConstraints:@[[content.leadingAnchor constraintEqualToAnchor:scroll.leadingAnchor constant:5],
        [content.topAnchor constraintEqualToAnchor:scroll.topAnchor constant:6]]];
    [host layoutIfNeeded];
    FRAME(content, 5, 6, 50, 20);
    CONTENT(scroll, 500, 600);
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
            fprintf(stderr, "dlopen: %s\n", dlerror());
            return 2;
        }
        testAnchors();
        testAutoresizing();
        testGuides();
        testSizes();
        testUpdateConstraints();
        testStack();
        testStackGiveWay();
        testScrollViewEdges();
        if (failures == 0)
            puts("PASS UIKit Auto Layout");
    }
    return failures != 0;
}
