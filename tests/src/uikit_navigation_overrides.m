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
/* QUIRK test: which overridable methods a navigation controller calls on itself, and when
 * it loads its view. Expected values observed on macOS 26.7.3 with
 * mac-probes/uikit-navigation-overrides.m. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int sets, animatedSets, pushes, pops, popTos;
static NSUInteger pagesAtLoad = 99;

@interface Navigation : UINavigationController
@end
@implementation Navigation
- (void)setViewControllers:(NSArray *)c { sets++; [super setViewControllers:c]; }
- (void)setViewControllers:(NSArray *)c animated:(BOOL)a { animatedSets++; [super setViewControllers:c animated:a]; }
- (void)pushViewController:(UIViewController *)c animated:(BOOL)a { pushes++; [super pushViewController:c animated:a]; }
- (UIViewController *)popViewControllerAnimated:(BOOL)a { pops++; return [super popViewControllerAnimated:a]; }
- (NSArray *)popToViewController:(UIViewController *)c animated:(BOOL)a { popTos++; return [super popToViewController:c animated:a]; }
- (void)viewDidLoad { pagesAtLoad = self.viewControllers.count; [super viewDidLoad]; }
@end

int main(void)
{
	@autoreleasepool {
		UIViewController *a = [[UIViewController alloc] init], *b = [[UIViewController alloc] init];
		Navigation *empty = [[Navigation alloc] init];
		CHECK(!empty.isViewLoaded && empty.viewControllers.count == 0);

		Navigation *navigation = [[Navigation alloc] initWithRootViewController:a];
		CHECK(pushes == 1 && sets == 0 && animatedSets == 0);
		CHECK(navigation.isViewLoaded && pagesAtLoad == 0 && navigation.viewControllers.count == 1);
		CHECK(!a.isViewLoaded);

		[navigation pushViewController:b animated:NO];
		CHECK(pushes == 2 && animatedSets == 0 && navigation.topViewController == b);
		CHECK(!b.isViewLoaded);
		[navigation.view setNeedsLayout];
		[navigation.view layoutIfNeeded];
		CHECK(b.isViewLoaded && b.view.superview != nil && !a.isViewLoaded);
		BOOL thrown = NO;
		@try {
			[navigation pushViewController:b animated:NO];
		} @catch (NSException *exception) {
			thrown = [exception.name isEqualToString:NSInvalidArgumentException];
		}
		CHECK(thrown && navigation.viewControllers.count == 2);

		CHECK([navigation popViewControllerAnimated:NO] == b && pops == 1 && animatedSets == 0);
		CHECK(!a.isViewLoaded);
		[navigation.view layoutIfNeeded];
		CHECK(a.isViewLoaded && a.view.superview != nil && b.view.superview == nil);
		[navigation pushViewController:b animated:NO];
		CHECK([navigation popToRootViewControllerAnimated:NO].count == 1 && popTos == 0 && animatedSets == 0);
		[navigation pushViewController:b animated:NO];
		CHECK([navigation popToViewController:a animated:NO].count == 1 && pops == 1 && animatedSets == 0);

		navigation.viewControllers = @[a, b];
		CHECK(sets == 1 && animatedSets == 1 && navigation.childViewControllers.count == 2);
		printf("navigation overrides OK\n");
	}
	return 0;
}
