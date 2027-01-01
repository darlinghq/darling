/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A popover's content sits in a balloon with an arrow towards its source, and a navigation bar places a title view that is
 * too wide for the middle in the room between the buttons (measured with Mac Catalyst on macOS 27.3).
 */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 1.01)

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface Background : UIPopoverBackgroundView
@end
static Background *lastBackground;
@implementation Background {
	CGFloat _offset;
	UIPopoverArrowDirection _direction;
}
+ (CGFloat)arrowBase { return 30; }
+ (CGFloat)arrowHeight { return 20; }
+ (UIEdgeInsets)contentViewInsets { return UIEdgeInsetsMake(5, 6, 7, 8); }
- (instancetype)initWithFrame:(CGRect)frame { return lastBackground = [super initWithFrame:frame]; }
- (CGFloat)arrowOffset { return _offset; }
- (void)setArrowOffset:(CGFloat)offset { _offset = offset; }
- (UIPopoverArrowDirection)arrowDirection { return _direction; }
- (void)setArrowDirection:(UIPopoverArrowDirection)direction { _direction = direction; }
@end

static UIViewController *Show(UIViewController *root, UIView *source, UIPopoverArrowDirection permitted, Class background)
{
	UIViewController *content = [[UIViewController alloc] init];
	content.preferredContentSize = CGSizeMake(320, 240);
	content.modalPresentationStyle = UIModalPresentationPopover;
	UIPopoverPresentationController *popover = content.popoverPresentationController;
	popover.sourceView = source;
	popover.sourceRect = source.bounds;
	popover.permittedArrowDirections = permitted;
	if (background != Nil)
		popover.popoverBackgroundViewClass = background;
	[root presentViewController:content animated:NO completion:nil];
	Spin(0.3);
	return content;
}

static void Close(UIViewController *root, UIViewController *content)
{
	[root dismissViewControllerAnimated:NO completion:nil];
	Spin(0.3);
	CHECK(root.presentedViewController == nil && content.view.superview == nil && content.view.window == nil);
}

static UIBarButtonItem *Button(CGFloat width)
{
	return [[UIBarButtonItem alloc] initWithCustomView:[[UIView alloc] initWithFrame:CGRectMake(0, 0, width, 30)]];
}

static CGRect Title(UIView *root, CGFloat width, BOOL left, BOOL right, CGRect *leftFrame, CGRect *rightFrame)
{
	UINavigationBar *bar = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 200, 684, 44)];
	[root addSubview:bar];
	UINavigationItem *item = [[UINavigationItem alloc] initWithTitle:@""];
	UIView *title = [[UIView alloc] initWithFrame:CGRectMake(0, 0, width, 40)];
	item.titleView = title;
	if (left)
		item.leftBarButtonItem = Button(40);
	if (right)
		item.rightBarButtonItems = @[Button(28), Button(36)];
	bar.items = @[item];
	[bar setNeedsLayout];
	[bar layoutIfNeeded];
	CGRect frame = [title convertRect:title.bounds toView:bar];
	UIView *first = item.leftBarButtonItem.customView, *last = item.rightBarButtonItems.lastObject.customView;
	*leftFrame = [first convertRect:first.bounds toView:bar];
	*rightFrame = [last convertRect:last.bounds toView:bar];
	[bar removeFromSuperview];
	return frame;
}

int main(void)
{
	@autoreleasepool {
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 700)];
		UIViewController *root = [[UIViewController alloc] init];
		window.rootViewController = root;
		[window makeKeyAndVisible];
		Spin(0.3);
		UIView *source = [[UIView alloc] initWithFrame:CGRectMake(400, 500, 30, 30)];
		[root.view addSubview:source];

		/* The content keeps its size, and the arrow fills the space to the source. */
		UIViewController *content = Show(root, source, UIPopoverArrowDirectionDown, Nil);
		CGRect frame = [content.view convertRect:content.view.bounds toView:root.view];
		CHECK(NEAR(frame.size.width, 320) && NEAR(frame.size.height, 240) && NEAR(CGRectGetMidX(frame), 415));
		CGFloat gap = 500 - CGRectGetMaxY(frame);
		CHECK(gap >= 9 && gap <= 12);
		UIView *balloon = content.popoverPresentationController.presentedView;
		CHECK(balloon != content.view && [content.view isDescendantOfView:balloon]);
		CAShapeLayer *shape = (CAShapeLayer *)balloon.layer;
		CHECK([shape isKindOfClass:[CAShapeLayer class]] && shape.fillColor != NULL && CGColorGetAlpha(shape.fillColor) > 0.5);
		CHECK(shape.shadowOpacity > 0);
		CGPathRef path = shape.path;
		CGPoint tip = [balloon convertPoint:CGPointMake(415, 498) fromView:root.view];
		CHECK(CGPathContainsPoint(path, NULL, tip, false));
		CHECK(!CGPathContainsPoint(path, NULL, CGPointMake(tip.x - 40, tip.y), false));
		CHECK(!CGPathContainsPoint(path, NULL, CGPointMake(1, 1), false));
		CHECK(CGPathContainsPoint(path, NULL, CGPointMake(160, 1), false));
		CHECK(CGPathContainsPoint(path, NULL, CGPointMake(160, 120), false));
		content.popoverPresentationController.backgroundColor = [UIColor redColor];
		const CGFloat *red = CGColorGetComponents(shape.fillColor);
		CHECK(CGColorGetNumberOfComponents(shape.fillColor) == 4 && red[0] > 0.9 && red[1] < 0.3);
		Close(root, content);
		/* The same controller can be shown again. */
		[root presentViewController:content animated:NO completion:nil];
		Spin(0.3);
		CHECK(content.view.window != nil);
		Close(root, content);

		/* The other sides. */
		content = Show(root, source, UIPopoverArrowDirectionLeft, Nil);
		frame = [content.view convertRect:content.view.bounds toView:root.view];
		CHECK(frame.origin.x - 430 >= 9 && frame.origin.x - 430 <= 12 && NEAR(frame.size.width, 320));
		Close(root, content);
		content = Show(root, source, UIPopoverArrowDirectionRight, Nil);
		frame = [content.view convertRect:content.view.bounds toView:root.view];
		CHECK(400 - CGRectGetMaxX(frame) >= 9 && 400 - CGRectGetMaxX(frame) <= 12);
		Close(root, content);

		/* At the edge of the window the balloon moves, its arrow stays with the source. */
		source.frame = CGRectMake(40, 100, 30, 30);
		content = Show(root, source, UIPopoverArrowDirectionUp, Nil);
		balloon = content.popoverPresentationController.presentedView;
		CHECK(CGRectGetMinX([balloon convertRect:balloon.bounds toView:root.view]) >= 0);
		tip = [balloon convertPoint:CGPointMake(55, 132) fromView:root.view];
		CHECK(CGPathContainsPoint(((CAShapeLayer *)balloon.layer).path, NULL, tip, false));
		Close(root, content);

		/* An application's background gets the arrow; its insets surround the content. */
		source.frame = CGRectMake(400, 100, 30, 30);
		content = Show(root, source, UIPopoverArrowDirectionUp, [Background class]);
		frame = [content.view convertRect:content.view.bounds toView:root.view];
		CHECK(NEAR(frame.origin.y, 130 + 20 + 5) && NEAR(frame.size.width, 320) && NEAR(frame.size.height, 240));
		CHECK(lastBackground.window != nil && lastBackground.arrowDirection == UIPopoverArrowDirectionUp);
		CHECK(NEAR(lastBackground.arrowOffset, 0));
		Close(root, content);

		CGRect left, right;
		frame = Title(root.view, 200, NO, YES, &left, &right);
		CHECK(NEAR(frame.origin.x, 242) && NEAR(frame.size.width, 200));
		frame = Title(root.view, 2000, NO, YES, &left, &right);
		CHECK(NEAR(frame.origin.x, 20) && NEAR(CGRectGetMaxX(frame), right.origin.x - 16));
		frame = Title(root.view, 2000, YES, YES, &left, &right);
		CHECK(NEAR(frame.origin.x, CGRectGetMaxX(left) + 16) && NEAR(CGRectGetMaxX(frame), right.origin.x - 16));
		frame = Title(root.view, 560, YES, NO, &left, &right);
		CHECK(NEAR(frame.size.width, 560) && NEAR(frame.origin.x, MAX(62, CGRectGetMaxX(left) + 16)));
	}
	printf(failures == 0 ? "PASS\n" : "%d failed\n", failures);
	return failures != 0;
}
