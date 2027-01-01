// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Lubos Dolezel
//
// The first responder and windows: a view that isn't in a visible window answers NO to -becomeFirstResponder and gets the
// focus once it is in one, unless it was asked to resign before. A command of the menu is then looked up from a responder
// whose chain reaches the application's delegate.
// The values are those of macOS 27.3 (Mac Catalyst, black-box).

#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

static int failures, began;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface Focusable : UIView
@end
@implementation Focusable
- (BOOL)canBecomeFirstResponder { return YES; }
@end

@interface Stubborn : Focusable {
@public
	BOOL stays;
}
@end
@implementation Stubborn
- (BOOL)canResignFirstResponder { return !stays; }
@end

@interface FocusableController : UIViewController
@end
@implementation FocusableController
- (BOOL)canBecomeFirstResponder { return YES; }
@end

static Focusable *view(void)
{
	return [[Focusable alloc] initWithFrame:CGRectMake(0, 0, 100, 40)];
}

static void check(void)
{
	UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
	UIViewController *root = [[UIViewController alloc] init];
	[window setRootViewController:root];

	// a window that isn't shown yet
	Focusable *early = view();
	[[root view] addSubview:early];
	CHECK(![early becomeFirstResponder] && ![early isFirstResponder]);
	[window makeKeyAndVisible];
	CHECK([early isFirstResponder]);
	CHECK([early becomeFirstResponder]);

	// without a superview; the focus stays where it is until the view is added
	Focusable *alone = view();
	CHECK(![alone becomeFirstResponder] && ![alone isFirstResponder] && [early isFirstResponder]);
	[[root view] addSubview:alone];
	CHECK([alone isFirstResponder] && ![early isFirstResponder]);
	[alone removeFromSuperview];
	CHECK(![alone isFirstResponder]);
	[[root view] addSubview:alone];
	CHECK(![alone isFirstResponder]);

	// two views of a tree, the second one asked first
	UIView *box = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
	Focusable *first = view(), *second = view();
	[box addSubview:first];
	[box addSubview:second];
	CHECK(![second becomeFirstResponder] && ![first becomeFirstResponder]);
	[[root view] addSubview:box];
	CHECK([first isFirstResponder] && ![second isFirstResponder]);
	[box removeFromSuperview];
	[[root view] addSubview:box];
	CHECK(![first isFirstResponder] && ![second isFirstResponder]);

	// two trees: each gets the focus when it is added
	first = view();
	second = view();
	CHECK(![first becomeFirstResponder] && ![second becomeFirstResponder]);
	[[root view] addSubview:second];
	CHECK([second isFirstResponder]);
	[[root view] addSubview:first];
	CHECK([first isFirstResponder] && ![second isFirstResponder]);
	CHECK([first resignFirstResponder] && ![first isFirstResponder]);

	// asked to resign before it is added
	Focusable *changed = view();
	CHECK(![changed becomeFirstResponder]);
	[changed resignFirstResponder];
	[[root view] addSubview:changed];
	CHECK(![changed isFirstResponder]);

	// the first responder refuses to go
	Stubborn *stubborn = [[Stubborn alloc] initWithFrame:CGRectMake(0, 0, 100, 40)];
	stubborn->stays = YES;
	[[root view] addSubview:stubborn];
	CHECK([stubborn becomeFirstResponder]);
	Focusable *waiting = view();
	CHECK(![waiting becomeFirstResponder]);
	[[root view] addSubview:waiting];
	CHECK([stubborn isFirstResponder] && ![waiting isFirstResponder]);
	stubborn->stays = NO;
	CHECK([stubborn resignFirstResponder]);

	// one that can't be the first responder
	UIView *plain = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 40)];
	CHECK(![plain becomeFirstResponder]);

	// a controller doesn't get the focus later, and loses it with its view
	FocusableController *controller = [[FocusableController alloc] init];
	[controller loadViewIfNeeded];
	CHECK(![controller becomeFirstResponder] && ![controller isFirstResponder]);
	[root addChildViewController:controller];
	[[root view] addSubview:[controller view]];
	CHECK(![controller isFirstResponder]);
	CHECK([controller becomeFirstResponder] && [controller isFirstResponder]);
	[[controller view] removeFromSuperview];
	CHECK(![controller isFirstResponder]);

	// hiding the window takes nothing away
	CHECK([alone becomeFirstResponder]);
	[window setHidden:YES];
	CHECK([alone isFirstResponder]);
	[window setHidden:NO];
	CHECK([alone isFirstResponder]);

	// a text field starts editing when it gets the focus, not before
	[[NSNotificationCenter defaultCenter] addObserverForName:UITextFieldTextDidBeginEditingNotification object:nil queue:nil
	                                              usingBlock:^(NSNotification *note) {
		began++;
		CHECK([[note object] window] == window);
	}];
	UITextField *field = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 100, 30)];
	CHECK(![field becomeFirstResponder] && ![field isEditing] && began == 0);
	[[root view] addSubview:field];
	CHECK([field isFirstResponder] && [field isEditing] && began == 1);
	[field removeFromSuperview];
	CHECK(![field isFirstResponder] && ![field isEditing]);
}

@interface Delegate : UIResponder <UIApplicationDelegate>
@end
@implementation Delegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	dispatch_async(dispatch_get_main_queue(), ^{
		check();
		if (!failures)
			printf("PASS\n");
		fflush(stdout);
		exit(failures != 0);
	});
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"Delegate");
	}
}
