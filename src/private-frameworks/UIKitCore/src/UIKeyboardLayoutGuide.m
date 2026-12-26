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
#import <objc/runtime.h>

/* The keyboard stays offscreen, which counts as being near the bottom edge
 * only, so the constraints are set active once and never change. */
@implementation UITrackingLayoutGuide {
	NSMutableDictionary<NSNumber *, NSArray<NSLayoutConstraint *> *> *_near;
	NSMutableDictionary<NSNumber *, NSArray<NSLayoutConstraint *> *> *_away;
}

static void track(NSMutableDictionary * __strong *table, NSArray *constraints, UITrackingLayoutGuideEdge edge, BOOL active)
{
	if (*table == nil)
		*table = [NSMutableDictionary dictionary];
	(*table)[@(edge)] = [constraints copy];
	if (active)
		[NSLayoutConstraint activateConstraints:constraints];
	else
		[NSLayoutConstraint deactivateConstraints:constraints];
}

- (void)setConstraints:(NSArray<NSLayoutConstraint *> *)constraints activeWhenNearEdge:(UITrackingLayoutGuideEdge)edge
{
	track(&_near, constraints, edge, (edge & UITrackingLayoutGuideEdgeBottom) != 0);
}

- (void)setConstraints:(NSArray<NSLayoutConstraint *> *)constraints activeWhenAwayFromEdge:(UITrackingLayoutGuideEdge)edge
{
	track(&_away, constraints, edge, (edge & UITrackingLayoutGuideEdgeBottom) == 0);
}

- (NSArray<NSLayoutConstraint *> *)constraintsActiveWhenNearEdge:(UITrackingLayoutGuideEdge)edge
{
	return _near[@(edge)] ?: @[];
}

- (NSArray<NSLayoutConstraint *> *)constraintsActiveWhenAwayFromEdge:(UITrackingLayoutGuideEdge)edge
{
	return _away[@(edge)] ?: @[];
}

- (void)removeAllTrackedConstraints
{
	for (NSArray *constraints in _near.allValues)
		[NSLayoutConstraint deactivateConstraints:constraints];
	for (NSArray *constraints in _away.allValues)
		[NSLayoutConstraint deactivateConstraints:constraints];
	[_near removeAllObjects];
	[_away removeAllObjects];
}

@end

@interface UIKeyboardLayoutGuide ()
- (void)_attachTo:(UIView *)view;
@end

@implementation UIKeyboardLayoutGuide {
	NSLayoutConstraint *_safeTop;
	NSLayoutConstraint *_viewTop;
}

- (instancetype)init
{
	if ((self = [super init]))
		_usesBottomSafeArea = YES;
	return self;
}

- (void)_attachTo:(UIView *)view
{
	[view addLayoutGuide:self];
	_safeTop = [self.topAnchor constraintEqualToAnchor:view.safeAreaLayoutGuide.bottomAnchor];
	_viewTop = [self.topAnchor constraintEqualToAnchor:view.bottomAnchor];
	[NSLayoutConstraint activateConstraints:@[
		_safeTop,
		[self.bottomAnchor constraintEqualToAnchor:view.bottomAnchor],
		[self.leadingAnchor constraintEqualToAnchor:view.leadingAnchor],
		[self.trailingAnchor constraintEqualToAnchor:view.trailingAnchor],
	]];
}

- (void)setUsesBottomSafeArea:(BOOL)uses
{
	_usesBottomSafeArea = uses;
	[NSLayoutConstraint deactivateConstraints:@[uses ? _viewTop : _safeTop]];
	[NSLayoutConstraint activateConstraints:@[uses ? _safeTop : _viewTop]];
}

@end

@implementation UIView (UIKeyboardLayoutGuide)

- (UIKeyboardLayoutGuide *)keyboardLayoutGuide
{
	static const void *const key = &key;
	UIKeyboardLayoutGuide *guide = objc_getAssociatedObject(self, key);
	if (guide == nil) {
		guide = [[UIKeyboardLayoutGuide alloc] init];
		objc_setAssociatedObject(self, key, guide, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[guide _attachTo:self];
	}
	return guide;
}

@end

@implementation UIFocusGuide {
	NSArray *_environments;
}

- (instancetype)init
{
	if ((self = [super init]))
		_enabled = YES;
	return self;
}

- (NSArray<id<UIFocusEnvironment>> *)preferredFocusEnvironments { return _environments ?: @[]; }
- (void)setPreferredFocusEnvironments:(NSArray<id<UIFocusEnvironment>> *)environments
{
	_environments = [environments copy];
}

@end
