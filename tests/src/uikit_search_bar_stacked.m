/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The places of a search bar below the title of a navigation bar, and of the field in it, as measured on macOS 27.3 (Mac
 * Catalyst) with both idioms.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

static void Check(const char *what, double got, double want)
{
	if (got != want) {
		printf("FAIL %s: %g, not %g\n", what, got, want);
		++failures;
	}
}

@interface Delegate : UIResponder <UIApplicationDelegate>
@property UIWindow *window;
@end

@implementation Delegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	UITableViewController *table = [[UITableViewController alloc] initWithStyle:UITableViewStyleInsetGrouped];
	table.title = @"Title";
	table.navigationItem.searchController = [[UISearchController alloc] initWithSearchResultsController:nil];
	table.navigationItem.preferredSearchBarPlacement = UINavigationItemSearchBarPlacementStacked;
	table.navigationItem.hidesSearchBarWhenScrolling = NO;
	UINavigationController *sheet = [[UINavigationController alloc] initWithRootViewController:table];
	sheet.preferredContentSize = CGSizeMake(480, 400);
	sheet.modalPresentationStyle = UIModalPresentationFormSheet;
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 700)];
	self.window.rootViewController = [UIViewController new];
	[self.window makeKeyAndVisible];
	[self.window.rootViewController presentViewController:sheet animated:NO completion:nil];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		UISearchBar *bar = table.navigationItem.searchController.searchBar;
		UITextField *field = bar.searchTextField;
		CGRect inside = [field convertRect:field.bounds toView:bar];
		CGFloat margin = UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomMac ? 12 : 20;
		Check("height of the bar", bar.bounds.size.height, 54);
		Check("left of the field", inside.origin.x, margin);
		Check("top of the field", inside.origin.y, 10);
		Check("height of the field", inside.size.height, 36);
		Check("right of the field", bar.bounds.size.width - CGRectGetMaxX(inside), margin);
		puts(failures ? "FAILED" : "PASS");
		fflush(stdout);
		_exit(failures != 0);
	});
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, NSStringFromClass(Delegate.class));
	}
}
