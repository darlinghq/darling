#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Recorder : NSObject <UIScrollViewDelegate> {
@public
    int scrolled, zoomed;
}
@property (nonatomic, strong) UIView *zoomView;
@end

@implementation Recorder
- (void)scrollViewDidScroll:(UIScrollView *)scrollView { scrolled++; }
- (void)scrollViewDidZoom:(UIScrollView *)scrollView { zoomed++; }
- (UIView *)viewForZoomingInScrollView:(UIScrollView *)scrollView { return self.zoomView; }
@end

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        UIScrollView *scroll = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 200)];
        Recorder *recorder = [[Recorder alloc] init];
        scroll.delegate = recorder;
        CHECK(scroll.scrollEnabled && scroll.bounces && scroll.clipsToBounds);
        CHECK(scroll.zoomScale == 1 && scroll.minimumZoomScale == 1 && scroll.maximumZoomScale == 1);
        CHECK(scroll.decelerationRate == UIScrollViewDecelerationRateNormal);

        // The content offset is the bounds origin; the delegate hears each change once.
        scroll.contentSize = CGSizeMake(100, 1000);
        scroll.contentOffset = CGPointMake(0, 50);
        CHECK(scroll.bounds.origin.y == 50 && recorder->scrolled == 1);
        scroll.contentOffset = CGPointMake(0, 50);
        CHECK(recorder->scrolled == 1);

        // Subviews move with the content.
        UIView *child = [[UIView alloc] initWithFrame:CGRectMake(0, 60, 10, 10)];
        [scroll addSubview:child];
        CHECK([child convertPoint:CGPointZero toView:scroll].y == 60);
        CHECK([scroll hitTest:CGPointMake(5, 65) withEvent:nil] == child);

        // A content inset keeps content at the top edge there, and scrollRectToVisible moves only as far as needed.
        scroll.contentOffset = CGPointZero;
        scroll.contentInset = UIEdgeInsetsMake(20, 0, 0, 0);
        CHECK(scroll.contentOffset.y == -20 && scroll.adjustedContentInset.top == 20);
        scroll.contentInset = UIEdgeInsetsZero;
        scroll.contentOffset = CGPointZero;
        [scroll scrollRectToVisible:CGRectMake(0, 500, 10, 10) animated:NO];
        CHECK(scroll.contentOffset.y == 310);
        [scroll scrollRectToVisible:CGRectMake(0, 400, 10, 10) animated:NO];
        CHECK(scroll.contentOffset.y == 310);

        // Zooming scales the delegate's view and the content size, within the limits.
        recorder.zoomView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 200)];
        [scroll addSubview:recorder.zoomView];
        scroll.maximumZoomScale = 3;
        scroll.zoomScale = 5;
        CHECK(scroll.zoomScale == 3 && recorder->zoomed == 1);
        CHECK(scroll.contentSize.width == 300 && scroll.contentSize.height == 600);
        // Constraints to the content layout guide give the content size; the frame guide is the visible size.
        UIScrollView *constrained = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 200)];
        UIView *content = [[UIView alloc] initWithFrame:CGRectZero];
        content.translatesAutoresizingMaskIntoConstraints = NO;
        [constrained addSubview:content];
        UILayoutGuide *guide = constrained.contentLayoutGuide;
        [NSLayoutConstraint activateConstraints:@[
            [content.leftAnchor constraintEqualToAnchor:guide.leftAnchor],
            [content.topAnchor constraintEqualToAnchor:guide.topAnchor],
            [content.rightAnchor constraintEqualToAnchor:guide.rightAnchor],
            [content.bottomAnchor constraintEqualToAnchor:guide.bottomAnchor],
            [content.widthAnchor constraintEqualToAnchor:constrained.frameLayoutGuide.widthAnchor],
            [content.heightAnchor constraintEqualToConstant:700],
        ]];
        [constrained layoutIfNeeded];
        CHECK(constrained.contentSize.width == 100 && constrained.contentSize.height == 700);
        constrained.contentOffset = CGPointMake(0, 30);
        [constrained layoutIfNeeded];
        CHECK(content.frame.origin.y == 0 && constrained.frameLayoutGuide.layoutFrame.origin.y == 30);
        puts("PASS UIScrollView");
    }
    return 0;
}
