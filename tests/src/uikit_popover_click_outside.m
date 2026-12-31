/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A press outside of a popover closes it.  On a Mac the press also reaches what is under it (observed by hand with a Mac
 * Catalyst program on macOS); views in passthroughViews get their presses while the popover stays (documented).
 */
#import <UIKit/UIKit.h>
#import <objc/message.h>
#include <stdio.h>

static int failures;
#define CHECK(name, cond) do { BOOL ok_ = (cond); printf("%s %s\n", ok_ ? "ok  " : "FAIL", name); failures += !ok_; } while (0)

@interface Delegate : NSObject <UIApplicationDelegate, UIPopoverPresentationControllerDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

static int presses, attempts;
static BOOL refuses;

static void spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

/* Through the AppKit window, as the window system delivers it. */
static void click(UIView *view)
{
	id app = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSApplication"), @selector(sharedApplication));
	id host = [[app valueForKey:@"windows"] firstObject];
	CGPoint middle = [view convertPoint:CGPointMake(CGRectGetMidX(view.bounds), CGRectGetMidY(view.bounds)) toView:nil];
	middle.y = [[host valueForKey:@"contentView"] bounds].size.height - middle.y;
	NSInteger number = [[host valueForKey:@"windowNumber"] integerValue];
	for (NSUInteger type = 1; type <= 2; type++) {
		id event = ((id (*)(id, SEL, NSUInteger, CGPoint, NSUInteger, double, NSInteger, id, NSInteger, NSInteger, float))objc_msgSend)(
			NSClassFromString(@"NSEvent"),
			NSSelectorFromString(@"mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:clickCount:pressure:"),
			type, middle, 0, [NSProcessInfo processInfo].systemUptime, number, nil, 0, 1, 1);
		((void (*)(id, SEL, id))objc_msgSend)(app, @selector(sendEvent:), event);
		spin(0.12);
	}
	spin(0.5);
}

@implementation Delegate
- (void)pressed { presses++; }
- (BOOL)presentationControllerShouldDismiss:(UIPresentationController *)controller { return !refuses; }
- (void)presentationControllerDidAttemptToDismiss:(UIPresentationController *)controller { attempts++; }

- (UIViewController *)showFrom:(UIView *)source passing:(NSArray *)views
{
	UIViewController *content = [[UIViewController alloc] init];
	content.preferredContentSize = CGSizeMake(120, 80);
	content.modalPresentationStyle = UIModalPresentationPopover;
	content.popoverPresentationController.sourceView = source;
	content.popoverPresentationController.sourceRect = source.bounds;
	content.popoverPresentationController.delegate = self;
	content.popoverPresentationController.passthroughViews = views;
	[self.window.rootViewController presentViewController:content animated:YES completion:nil];
	spin(0.6);
	return content;
}

- (void)run
{
	UIViewController *root = self.window.rootViewController;
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	button.frame = CGRectMake(40, 300, 100, 40);
	[button setTitle:@"Press" forState:UIControlStateNormal];
	[button addTarget:self action:@selector(pressed) forControlEvents:UIControlEventTouchUpInside];
	[root.view addSubview:button];
	UIView *source = [[UIView alloc] initWithFrame:CGRectMake(400, 80, 20, 20)];
	[root.view addSubview:source];
	spin(0.3);

	click(button);
	CHECK("the button gets a click", presses == 1);
	[self showFrom:source passing:nil];
	CHECK("a popover is shown", root.presentedViewController != nil);
	click(button);
	CHECK("a click outside closes it", root.presentedViewController == nil);
	CHECK("and reaches the button", presses == 2);
	click(button);
	CHECK("the next click does as well", presses == 3);

	[self showFrom:source passing:@[button]];
	click(button);
	CHECK("a view let through gets its click", presses == 4);
	CHECK("and the popover stays", root.presentedViewController != nil);
	click(root.view);
	CHECK("a click elsewhere closes it", root.presentedViewController == nil && presses == 4);

	refuses = YES;
	UIViewController *content = [self showFrom:source passing:nil];
	click(button);
	CHECK("the delegate keeps it open", root.presentedViewController == content && presses == 4);
	CHECK("and is told once", attempts == 1);
	puts(failures ? "FAIL" : "PASS");
	fflush(stdout);
	_exit(failures != 0);
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
	self.window.rootViewController = [[UIViewController alloc] init];
	[self.window makeKeyAndVisible];
	[self performSelector:@selector(run) withObject:nil afterDelay:1];
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"Delegate");
	}
}
