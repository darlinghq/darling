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
/* QUIRK test: a tab bar controller loads its view while it is created, and its bar can
 * be replaced through key-value coding. One read from an archive has the archived bar and
 * loads its view with its first controllers. Expected values observed on macOS 26.7.3 with
 * mac-probes/uikit-tabbar-controller-load.m, -decode.m and -load-trigger.m. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static BOOL creating, loadedWhileCreating;

@interface OwnBar : UITabBar
@end
@implementation OwnBar
@end

@interface OwnController : UITabBarController
@end
@implementation OwnController
- (instancetype)init
{
	creating = YES;
	self = [super init];
	creating = NO;
	return self;
}
- (void)viewDidLoad
{
	[super viewDidLoad];
	loadedWhileCreating = creating;
	[self setValue:[[OwnBar alloc] init] forKey:@"tabBar"];
}
@end

/* Stand-ins that archive nothing of their own. */
@interface ArchivedBar : NSObject <NSCoding>
@end
@implementation ArchivedBar
- (instancetype)initWithCoder:(NSCoder *)coder { return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder { }
@end
@interface ArchivedChild : ArchivedBar
@end
@implementation ArchivedChild
@end

/* Writes the keys Interface Builder uses for a tab bar controller. */
@interface ArchivedController : NSObject <NSCoding>
@property(nonatomic) NSArray *controllers;
@end
@implementation ArchivedController
- (instancetype)initWithCoder:(NSCoder *)coder { return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[[ArchivedBar alloc] init] forKey:@"UITabBar"];
	[coder encodeObject:_controllers forKey:@"UIViewControllers"];
}
@end

static UITabBarController *decoded(NSArray *controllers)
{
	ArchivedController *source = [[ArchivedController alloc] init];
	source.controllers = controllers;
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:NO];
	[archiver setClassName:@"UITabBarController" forClass:[ArchivedController class]];
	[archiver setClassName:@"OwnBar" forClass:[ArchivedBar class]];
	[archiver setClassName:@"UIViewController" forClass:[ArchivedChild class]];
	[archiver encodeObject:source forKey:@"root"];
	[archiver finishEncoding];
	NSKeyedUnarchiver *reader = [[NSKeyedUnarchiver alloc] initForReadingFromData:archiver.encodedData error:NULL];
	reader.requiresSecureCoding = NO;
	return [reader decodeObjectForKey:@"root"];
}

int main(void)
{
	@autoreleasepool {
		OwnController *own = [[OwnController alloc] init];
		CHECK(own.isViewLoaded && loadedWhileCreating);
		CHECK([own.tabBar isKindOfClass:[OwnBar class]] && own.tabBar.delegate == (id)own);

		UIViewController *a = [[UIViewController alloc] init], *b = [[UIViewController alloc] init];
		UITabBarController *tabs = [[UITabBarController alloc] init];
		UITabBar *old = tabs.tabBar, *bar = [[OwnBar alloc] init];
		[tabs setValue:bar forKey:@"tabBar"];
		CHECK(tabs.tabBar == bar && bar.delegate == (id)tabs && old.delegate == nil);
		CHECK(bar.superview != nil && old.superview == nil);
		tabs.viewControllers = @[a, b];
		CHECK(bar.items.count == 2 && bar.selectedItem == a.tabBarItem);

		/* A bar that comes later takes over the items. */
		UITabBar *later = [[OwnBar alloc] init];
		[tabs setValue:later forKey:@"tabBar"];
		CHECK(tabs.tabBar == later && later.items.count == 2);
		CHECK(later.superview != nil && bar.superview == nil && bar.delegate == nil);

		UITabBarController *read = decoded(@[]);
		CHECK(!read.isViewLoaded && [read.tabBar isKindOfClass:[OwnBar class]] && read.tabBar.delegate == (id)read);
		read.viewControllers = @[];
		CHECK(!read.isViewLoaded);
		read.viewControllers = @[[[UIViewController alloc] init]];
		CHECK(read.isViewLoaded && read.tabBar.superview != nil && read.tabBar.items.count == 1);
		read = decoded(@[[[ArchivedChild alloc] init], [[ArchivedChild alloc] init]]);
		CHECK(!read.isViewLoaded && read.viewControllers.count == 2 && read.tabBar.items.count == 2);

		/* Container controllers do not look for an interface file; other controllers do. */
		for (Class container in @[[UITabBarController class], [UINavigationController class], [UISplitViewController class]])
			CHECK([(UIViewController *)[container alloc] initWithNibName:@"NoSuchFile" bundle:nil].view != nil);
		BOOL thrown = NO;
		@try {
			(void)[[UIViewController alloc] initWithNibName:@"NoSuchFile" bundle:nil].view;
		} @catch (NSException *exception) {
			thrown = [exception.name isEqualToString:NSInternalInconsistencyException];
		}
		CHECK(thrown);
		printf("tab bar controller OK\n");
	}
	return 0;
}
