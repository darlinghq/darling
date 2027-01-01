/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The size and place of sheets, and the view they lie in.  The sizes are those of macOS 27.3 (Mac Catalyst); there a sheet
 * is a window of its own and may be larger than the window it belongs to, here it stays inside.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

static void Expect(BOOL ok, const char *what, CGRect rect)
{
	if (!ok) {
		printf("FAIL %s: %g,%g %gx%g\n", what, rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
		failures++;
	}
}

static void Spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

/* Fits its view to the superview, as applications do. */
@interface Fitting : UINavigationController
@end
@implementation Fitting
- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	if (self.view.superview != nil && !CGRectEqualToRect(self.view.frame, self.view.superview.bounds))
		self.view.frame = self.view.superview.bounds;
}
@end

static void Check(const char *what, UIWindow *window, UIViewController *sheet, CGSize expected)
{
	UIViewController *root = window.rootViewController;
	[root presentViewController:sheet animated:NO completion:nil];
	Spin(0.3);
	UIView *view = sheet.view, *container = sheet.presentationController.containerView;
	CGRect frame = [view convertRect:view.bounds toView:container];
	Expect(CGSizeEqualToSize(frame.size, expected), what, frame);
	Expect(fabs(CGRectGetMidX(frame) - CGRectGetMidX(container.bounds)) <= 1, what, frame);
	Expect(view.superview != container && CGRectEqualToRect(view.superview.bounds, view.frame), what, view.superview.frame);
	[root dismissViewControllerAnimated:NO completion:nil];
	Spin(0.1);
	Expect(view.superview == nil && root.presentedViewController == nil, what, view.frame);
}

static UIViewController *Sheet(Class cls, UIModalPresentationStyle style, CGSize own, CGSize top)
{
	UIViewController *content = [[UIViewController alloc] init];
	UIViewController *sheet = cls != Nil ? [[cls alloc] initWithRootViewController:content] : content;
	sheet.modalPresentationStyle = style;
	if (own.width > 0)
		sheet.preferredContentSize = own;
	if (top.width > 0)
		content.preferredContentSize = top;
	return sheet;
}

int main(void)
{
	@autoreleasepool {
		UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 1280, 825)];
		window.windowScene = scene;
		window.rootViewController = [[UIViewController alloc] init];
		[window makeKeyAndVisible];
		Spin(0.2);
		CGSize none = CGSizeZero, some = CGSizeMake(480, 600);
		Class navigation = [UINavigationController class];
		UINavigationController *probe = [[UINavigationController alloc] initWithRootViewController:[[UIViewController alloc] init]];
		CGFloat bar = [probe.navigationBar sizeThatFits:CGSizeMake(480, 100)].height;
		CGSize withBar = CGSizeMake(480, 600 + bar);

		Check("form sheet", window, Sheet(Nil, UIModalPresentationFormSheet, none, none), CGSizeMake(620, 680));
		Check("page sheet", window, Sheet(Nil, UIModalPresentationPageSheet, none, none), CGSizeMake(620, 680));
		Check("automatic", window, Sheet(Nil, UIModalPresentationAutomatic, none, none), CGSizeMake(620, 680));
		Check("preferred", window, Sheet(Nil, UIModalPresentationFormSheet, some, none), some);
		Check("preferred page", window, Sheet(Nil, UIModalPresentationPageSheet, some, none), some);
		Check("navigation", window, Sheet(navigation, UIModalPresentationFormSheet, none, none), CGSizeMake(620, 680));
		Check("own", window, Sheet(navigation, UIModalPresentationFormSheet, some, none), withBar);
		Check("top", window, Sheet(navigation, UIModalPresentationFormSheet, none, some), withBar);
		Check("both", window, Sheet(navigation, UIModalPresentationFormSheet, some, some), withBar);
		Check("fitting", window, Sheet([Fitting class], UIModalPresentationFormSheet, some, some), withBar);
		UIViewController *again = Sheet(Nil, UIModalPresentationFormSheet, some, none);
		Check("first time", window, again, some);
		Check("second time", window, again, some);
		window.frame = CGRectMake(0, 0, 500, 400);
		[window layoutIfNeeded];
		Check("small window", window, Sheet(Nil, UIModalPresentationFormSheet, none, none), CGSizeMake(460, 360));
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
