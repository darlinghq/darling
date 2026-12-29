/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* Alert text fields, the deprecated alert view, action sheet and popover
 * controller, sheet detents and split view columns.  Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface Context : NSObject <UISheetPresentationControllerDetentResolutionContext>
@end
@implementation Context
- (UITraitCollection *)containerTraitCollection { return nil; }
- (CGFloat)maximumDetentValue { return 600; }
@end

/* Runs inside UIApplicationMain, so that a window made without a scene joins the application's window scene
 * and the legacy alert finds it as the key window. */
static int RunChecks(void)
{
	@autoreleasepool {
		UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"t" message:nil
		                                                        preferredStyle:UIAlertControllerStyleAlert];
		CHECK(alert.textFields == nil);
		[alert addTextFieldWithConfigurationHandler:^(UITextField *field) { field.placeholder = @"name"; }];
		CHECK(alert.textFields.count == 1 && [alert.textFields[0].placeholder isEqual:@"name"]);

		/* Index 0 is the cancel button of an alert view. */
		UIAlertView *view = [[UIAlertView alloc] initWithTitle:@"t" message:@"m" delegate:nil
		                                     cancelButtonTitle:@"No" otherButtonTitles:@"Yes", @"Maybe", nil];
		CHECK(view.numberOfButtons == 3 && view.cancelButtonIndex == 0 && view.firstOtherButtonIndex == 1);
		CHECK([[view buttonTitleAtIndex:2] isEqual:@"Maybe"] && !view.visible);
		view.alertViewStyle = UIAlertViewStyleLoginAndPasswordInput;
		CHECK([view textFieldAtIndex:1].secureTextEntry && ![view textFieldAtIndex:0].secureTextEntry);

		/* Destructive first, cancel last in an action sheet. */
		UIActionSheet *sheet = [[UIActionSheet alloc] initWithTitle:@"t" delegate:nil cancelButtonTitle:@"Cancel"
		                                     destructiveButtonTitle:@"Delete" otherButtonTitles:@"Keep", nil];
		CHECK(sheet.destructiveButtonIndex == 0 && sheet.firstOtherButtonIndex == 1 && sheet.cancelButtonIndex == 2);

		Context *context = [[Context alloc] init];
		CHECK([[UISheetPresentationControllerDetent largeDetent] resolvedValueInContext:context] == 600);
		CHECK([[UISheetPresentationControllerDetent mediumDetent] resolvedValueInContext:context] == 300);

		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 500)];
		CHECK(window.windowScene != nil);
		UIViewController *root = [[UIViewController alloc] init];
		window.rootViewController = root;
		[window makeKeyAndVisible];
		Spin(0.3);

		[view show];
		Spin(0.6);
		CHECK(view.visible && [root.presentedViewController isKindOfClass:[UIAlertController class]]);
		[view dismissWithClickedButtonIndex:0 animated:NO];
		Spin(0.3);
		CHECK(!view.visible && root.presentedViewController == nil);

		UIPopoverController *popover = [[UIPopoverController alloc]
		    initWithContentViewController:[[UIViewController alloc] init]];
		popover.popoverContentSize = CGSizeMake(200, 100);
		[popover presentPopoverFromRect:CGRectMake(10, 10, 20, 20) inView:root.view
		       permittedArrowDirections:UIPopoverArrowDirectionAny animated:NO];
		Spin(0.3);
		CHECK(popover.popoverVisible && popover.popoverArrowDirection == UIPopoverArrowDirectionUp);
		[popover dismissPopoverAnimated:NO];
		Spin(0.3);
		CHECK(!popover.popoverVisible);

		UISplitViewController *split = [[UISplitViewController alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn];
		[split setViewController:[[UIViewController alloc] init] forColumn:UISplitViewControllerColumnSecondary];
		[split setViewController:[[UIViewController alloc] init] forColumn:UISplitViewControllerColumnInspector];
		window.rootViewController = split;
		Spin(0.3);
		CHECK(![split isShowingColumn:UISplitViewControllerColumnInspector]);
		[split showColumn:UISplitViewControllerColumnInspector];
		CHECK([split isShowingColumn:UISplitViewControllerColumnInspector]);

		printf("PASS uikit presentation additions\n");
	}
	return 0;
}

@interface PresentationTestDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation PresentationTestDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	/* From the run loop rather than the main queue, which stays busy while the checks spin the run loop. */
	[self performSelector:@selector(run) withObject:nil afterDelay:0];
	return YES;
}
- (void)run
{
	exit(RunChecks());
}
@end

int main(int argc, char *argv[])
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"PresentationTestDelegate");
	}
}
