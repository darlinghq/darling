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
#import "UIKitPrivate.h"

UIPageViewControllerOptionsKey const UIPageViewControllerOptionSpineLocationKey = @"UIPageViewControllerOptionSpineLocationKey";
UIPageViewControllerOptionsKey const UIPageViewControllerOptionInterPageSpacingKey = @"UIPageViewControllerOptionInterPageSpacingKey";

@implementation UIPageViewController {
	UIPageViewControllerTransitionStyle _transitionStyle;
	UIPageViewControllerNavigationOrientation _orientation;
	UIPageViewControllerSpineLocation _spine;
	BOOL _doubleSided;
	NSArray<UIViewController *> *_pages;
	__weak id<UIPageViewControllerDelegate> _delegate;
	__weak id<UIPageViewControllerDataSource> _dataSource;
}

- (instancetype)initWithTransitionStyle:(UIPageViewControllerTransitionStyle)style
                  navigationOrientation:(UIPageViewControllerNavigationOrientation)orientation
                                options:(NSDictionary *)options
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		_transitionStyle = style;
		_orientation = orientation;
		NSNumber *spine = options[UIPageViewControllerOptionSpineLocationKey];
		if (style == UIPageViewControllerTransitionStylePageCurl)
			_spine = spine != nil ? [spine integerValue] : UIPageViewControllerSpineLocationMin;
	}
	return self;
}

- (UIPageViewControllerTransitionStyle)transitionStyle { return _transitionStyle; }
- (UIPageViewControllerNavigationOrientation)navigationOrientation { return _orientation; }
- (UIPageViewControllerSpineLocation)spineLocation { return _spine; }
- (BOOL)isDoubleSided { return _doubleSided; }
- (void)setDoubleSided:(BOOL)doubleSided { _doubleSided = doubleSided; }
- (id<UIPageViewControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIPageViewControllerDelegate>)delegate { _delegate = delegate; }
- (id<UIPageViewControllerDataSource>)dataSource { return _dataSource; }
- (void)setDataSource:(id<UIPageViewControllerDataSource>)dataSource { _dataSource = dataSource; }
- (NSArray *)viewControllers { return _pages; }

/* Two pages only with the spine in the middle. */
- (CGRect)_frameForPage:(NSUInteger)index of:(NSUInteger)count
{
	CGRect bounds = [[self view] bounds];
	bounds.size.width = floor(bounds.size.width / MAX(count, 1));
	bounds.origin.x += index * bounds.size.width;
	return bounds;
}

/* A scroll page turn slides; a page curl is not drawn. */
- (void)setViewControllers:(NSArray<UIViewController *> *)pages
                 direction:(UIPageViewControllerNavigationDirection)direction animated:(BOOL)animated
                completion:(void (^)(BOOL))completion
{
	NSUInteger wanted = _spine == UIPageViewControllerSpineLocationMid ? 2 : 1;
	if (pages != nil && [pages count] != wanted)
		[NSException raise:NSInvalidArgumentException
		            format:@"The number of view controllers provided (%lu) doesn't match the number required (%lu)",
		            (unsigned long)[pages count], (unsigned long)wanted];
	NSArray<UIViewController *> *old = _pages;
	_pages = [pages copy];
	[self loadViewIfNeeded];
	BOOL visible = [[self view] window] != nil;
	for (UIViewController *page in old)
		if (![_pages containsObject:page]) {
			[page willMoveToParentViewController:nil];
			if (visible)
				[page _beginAppearance:NO animated:animated];
		}
	CGRect bounds = [[self view] bounds];
	CGFloat sign = direction == UIPageViewControllerNavigationDirectionForward ? 1 : -1;
	CGFloat dx = _orientation == UIPageViewControllerNavigationOrientationHorizontal ? sign * bounds.size.width : 0;
	CGFloat dy = _orientation == UIPageViewControllerNavigationOrientationVertical ? sign * bounds.size.height : 0;
	BOOL slide = animated && visible && _transitionStyle == UIPageViewControllerTransitionStyleScroll;
	NSMutableArray<UIViewController *> *added = [NSMutableArray array];
	for (NSUInteger i = 0; i < [_pages count]; i++) {
		UIViewController *page = _pages[i];
		if ([old containsObject:page])
			continue;
		[added addObject:page];
		[self addChildViewController:page];
		if (visible)
			[page _beginAppearance:YES animated:animated];
		CGRect frame = [self _frameForPage:i of:[_pages count]];
		[[page view] setFrame:slide ? CGRectOffset(frame, dx, dy) : frame];
		[[self view] addSubview:[page view]];
	}
	void (^move)(void) = ^{
		for (NSUInteger i = 0; i < [self->_pages count]; i++)
			[[self->_pages[i] view] setFrame:[self _frameForPage:i of:[self->_pages count]]];
		if (slide)
			for (UIViewController *page in old)
				if (![self->_pages containsObject:page])
					[[page view] setFrame:CGRectOffset([[page view] frame], -dx, -dy)];
	};
	void (^finish)(BOOL) = ^(BOOL finished) {
		for (UIViewController *page in old)
			if (![self->_pages containsObject:page] && [page parentViewController] == self) {
				[[page view] removeFromSuperview];
				if (visible)
					[page _endAppearance:NO animated:animated];
				[page removeFromParentViewController];
			}
		for (UIViewController *page in added) {
			if (visible)
				[page _endAppearance:YES animated:animated];
			[page didMoveToParentViewController:self];
		}
		if (completion != nil)
			completion(finished);
	};
	if (slide) {
		[UIView animateWithDuration:0.3 animations:move completion:finish];
	} else {
		[UIView performWithoutAnimation:move];
		finish(YES);
	}
}

- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	for (NSUInteger i = 0; i < [_pages count]; i++)
		[[_pages[i] view] setFrame:[self _frameForPage:i of:[_pages count]]];
}

@end
