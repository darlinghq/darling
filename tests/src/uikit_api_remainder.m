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
/* The search display controller, view controller transitions, update links, the
 * popover segue, layout debugging, trait overrides of window scenes and
 * presentation controllers, and smaller members.  Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface Search : NSObject <UISearchDisplayDelegate, UITableViewDataSource>
@property (nonatomic, strong) NSMutableArray *events;
@end
@implementation Search
- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section { return 3; }
- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}
- (void)searchDisplayControllerDidBeginSearch:(UISearchDisplayController *)c { [self.events addObject:@"begin"]; }
- (void)searchDisplayControllerDidEndSearch:(UISearchDisplayController *)c { [self.events addObject:@"end"]; }
- (void)searchDisplayController:(UISearchDisplayController *)c didShowSearchResultsTableView:(UITableView *)t
{
	[self.events addObject:@"show"];
}
- (void)searchDisplayController:(UISearchDisplayController *)c didHideSearchResultsTableView:(UITableView *)t
{
	[self.events addObject:@"hide"];
}
@end

@interface Target : NSObject
@property (nonatomic) int calls;
@end
@implementation Target
- (void)update:(UIUpdateLink *)link info:(UIUpdateInfo *)info { self.calls++; }
@end

@interface AnimationWatcher : NSObject
@property (nonatomic) int started, stopped;
@end
@implementation AnimationWatcher
- (void)willStart:(NSString *)name context:(void *)context { self.started++; }
- (void)didStop:(NSString *)name finished:(NSNumber *)finished context:(void *)context { self.stopped++; }
@end

static void RunChecks(void)
{
	UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 500)];
	UIViewController *root = [[UIViewController alloc] init];
	window.rootViewController = root;
	[window makeKeyAndVisible];
	Spin(0.3);

	/* Search display controller. */
	UISearchBar *bar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 900, 44)];
	[root.view addSubview:bar];
	Search *search = [Search new];
	search.events = [NSMutableArray array];
	UISearchDisplayController *display = [[UISearchDisplayController alloc] initWithSearchBar:bar
	                                                                        contentsController:root];
	display.delegate = search;
	display.searchResultsDataSource = search;
	CHECK(root.searchDisplayController == display && display.searchBar == bar && !display.active);
	CHECK(display.searchContentsController == root && display.navigationItem == nil);
	display.active = YES;
	CHECK(display.active && bar.showsCancelButton && [search.events isEqual:@[ @"begin" ]]);
	CHECK(display.searchResultsTableView.superview == nil);
	/* Editing the field drives the results. */
	UITextField *field = bar.searchTextField;
	field.text = @"a";
	[field sendActionsForControlEvents:UIControlEventEditingChanged];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextFieldTextDidChangeNotification object:field];
	CHECK(display.searchResultsTableView.superview == root.view && [search.events containsObject:@"show"]);
	CHECK([display.searchResultsTableView numberOfRowsInSection:0] == 3);
	display.active = NO;
	CHECK(!display.active && !bar.showsCancelButton && bar.text.length == 0 && [search.events.lastObject isEqual:@"end"]);

	/* Transitions. */
	UIViewControllerTransition *zoom = [UIViewControllerTransition zoomWithOptions:nil
	    sourceViewProvider:^UIView *(UIZoomTransitionSourceViewProviderContext *context) {
		CHECK(context.sourceViewController != nil && context.zoomedViewController != nil);
		return bar;
	}];
	UIZoomTransitionOptions *options = [UIZoomTransitionOptions new];
	options.dimmingColor = UIColor.redColor;
	options.alignmentRectProvider = ^CGRect(UIZoomTransitionAlignmentRectContext *context) {
		return CGRectMake(0, 0, 100, 100);
	};
	CHECK([UIViewControllerTransition zoomWithOptions:options sourceViewProvider:^UIView *(id c) { return nil; }] != nil);
	CHECK([UIViewControllerTransition zoomWithOptions:nil sourceBarButtonItemProvider:^UIBarButtonItem *(id c) {
		return nil;
	}] != nil);
	CHECK([UIViewControllerTransition coverVerticalTransition] && [UIViewControllerTransition flipHorizontalTransition]
	      && [UIViewControllerTransition crossDissolveTransition] && [UIViewControllerTransition partialCurlTransition]);
	UIViewController *zoomed = [UIViewController new];
	zoomed.preferredTransition = zoom;
	CHECK(zoomed.preferredTransition == zoom);
	[root presentViewController:zoomed animated:YES completion:nil];
	Spin(1.0);
	CHECK(root.presentedViewController == zoomed && zoomed.view.alpha == 1);

	/* Trait overrides of a presentation controller reach the presented view. */
	zoomed.presentationController.traitOverrides.userInterfaceStyle = UIUserInterfaceStyleDark;
	CHECK(zoomed.view.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark);
	CHECK(root.view.traitCollection.userInterfaceStyle != UIUserInterfaceStyleDark);
	[root dismissViewControllerAnimated:YES completion:nil];
	Spin(1.0);
	CHECK(root.presentedViewController == nil);

	/* And those of a window scene reach its windows. */
	window.windowScene.traitOverrides.userInterfaceLevel = UIUserInterfaceLevelElevated;
	CHECK(root.view.traitCollection.userInterfaceLevel == UIUserInterfaceLevelElevated);
	CHECK(window.windowScene.traitCollection.userInterfaceLevel == UIUserInterfaceLevelElevated);

	/* Update links, where Mac Catalyst does not have them. */
	__block int calls = 0;
	__block NSString *order = @"";
	UIUpdateLink *link = [UIUpdateLink updateLinkForView:root.view];
	[link addActionToPhase:[UIUpdateActionPhase afterUpdateComplete] handler:^(UIUpdateLink *l, UIUpdateInfo *info) {
		if (calls == 1)
			order = [order stringByAppendingString:@"b"];
		CHECK(info.modelTime > 0 && info.completionDeadlineTime >= info.modelTime && l.currentUpdateInfo == info);
	}];
	[link addActionWithHandler:^(UIUpdateLink *l, UIUpdateInfo *info) {
		if (++calls == 1)
			order = [order stringByAppendingString:@"a"];
	}];
	Target *target = [Target new];
	[link addActionWithTarget:target selector:@selector(update:info:)];
	Spin(0.3);
	CHECK(calls > 2 && target.calls > 2 && [order isEqual:@"ab"] && link.currentUpdateInfo == nil);
	link.enabled = NO;
	int stopped = calls;
	Spin(0.2);
	CHECK(calls == stopped);

	/* The popover segue. */
	UIStoryboardPopoverSegue *segue = [[UIStoryboardPopoverSegue alloc] initWithIdentifier:@"p" source:root
	                                                                           destination:zoomed];
	CHECK(segue.popoverController.contentViewController == zoomed);

	/* Layout debugging. */
	UIView *box = [UIView new];
	box.translatesAutoresizingMaskIntoConstraints = NO;
	[root.view addSubview:box];
	NSLayoutConstraint *left = [box.leadingAnchor constraintEqualToAnchor:root.view.leadingAnchor];
	NSLayoutConstraint *height = [box.heightAnchor constraintEqualToConstant:10];
	[NSLayoutConstraint activateConstraints:@[ left, height ]];
	CHECK([[box constraintsAffectingLayoutForAxis:UILayoutConstraintAxisHorizontal] containsObject:left]);
	CHECK([[box constraintsAffectingLayoutForAxis:UILayoutConstraintAxisVertical] containsObject:height]);
	[box exerciseAmbiguityInLayout];

	/* The content guide of a tab bar controller ends at its tab bar. */
	UITabBarController *tabs = [UITabBarController new];
	tabs.view.frame = CGRectMake(0, 0, 400, 300);
	UILayoutGuide *content = tabs.contentLayoutGuide;
	CHECK(content.owningView == tabs.view);

	/* Appearance, bar item archives, text and the rest. */
	CHECK([UIBarButtonItemAppearance new].focused != nil && [UITabBarItemAppearance new].focused != nil);
	CHECK([UITabBarItemAppearance new].focused != [UITabBarItemAppearance new].normal);
	UIBarButtonItemGroup *group = [[UIBarButtonItemGroup alloc]
	    initWithBarButtonItems:@[ [[UIBarButtonItem alloc] initWithTitle:@"x" style:UIBarButtonItemStylePlain
	                                                               target:nil action:NULL] ]
	        representativeItem:nil];
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:group requiringSecureCoding:NO error:NULL];
	NSKeyedUnarchiver *reader = [[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL];
	reader.requiresSecureCoding = NO;
	UIBarButtonItemGroup *read = [reader decodeObjectForKey:NSKeyedArchiveRootObjectKey];
	CHECK(read.barButtonItems.count == 1 && [read.barButtonItems[0].title isEqual:@"x"]);

	CHECK([UITextView new].subclassForWritingToolsCoordinator == Nil);
	CHECK([UIWritingToolsCoordinatorTextAnimationDebugDescription(UIWritingToolsCoordinatorTextAnimationRemove)
	    isEqual:@"Text removal animation"]);
	CHECK(UIFloatRangeIsEqualToRange(UIFloatRangeMake(1, 2), UIFloatRangeMake(1, 2)));
	CHECK(!UIFloatRangeIsEqualToRange(UIFloatRangeMake(1, 2), UIFloatRangeZero));
	UIStackView *stack = [UIStackView new];
	CHECK(!stack.baselineRelativeArrangement);
	stack.baselineRelativeArrangement = YES;
	CHECK(stack.baselineRelativeArrangement);

	/* The older animation calls. */
	AnimationWatcher *watcher = [AnimationWatcher new];
	[UIView beginAnimations:@"a" context:NULL];
	[UIView setAnimationDelegate:watcher];
	[UIView setAnimationWillStartSelector:@selector(willStart:context:)];
	[UIView setAnimationDidStopSelector:@selector(didStop:finished:context:)];
	[UIView setAnimationDuration:0.1];
	[UIView setAnimationStartDate:[NSDate date]];
	[UIView setAnimationRepeatCount:1];
	[UIView setAnimationRepeatAutoreverses:NO];
	[UIView setAnimationBeginsFromCurrentState:YES];
	[UIView setAnimationTransition:UIViewAnimationTransitionFlipFromLeft forView:root.view cache:YES];
	root.view.alpha = 0.5;
	[UIView commitAnimations];
	CHECK(watcher.started == 1);
	Spin(0.6);
	CHECK(watcher.stopped == 1);
	UIPickerView *picker = [UIPickerView new];
	CHECK(!picker.showsSelectionIndicator);
	picker.showsSelectionIndicator = YES;
	CHECK(picker.showsSelectionIndicator);
	UIImage *image = [UIImage systemImageNamed:@"star"];
	CHECK([NSTextAttachment textAttachmentWithImage:image].image == (id)image);
}

@interface RemainderDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation RemainderDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	/* From the run loop rather than the main queue, which stays busy while the checks spin the run loop. */
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopDefaultMode, ^{
		RunChecks();
		puts("PASS");
		exit(0);
	});
	return YES;
}
@end

int main(int argc, char *argv[])
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"RemainderDelegate");
	}
}
