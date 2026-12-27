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
/*
 * The top and bottom layout guides of a view controller (UILayoutSupport),
 * which storyboards without safe area layout guides constrain to.  Each is a
 * hidden subview of the controller's view whose height is the safe area inset
 * at that edge.
 */
#import "UIKitPrivate.h"
#import "UIKitLayoutPrivate.h"
#import "UINibLoadingPrivate.h"

static NSString *const topIdentifier = @"_UIViewControllerTop";
static NSString *const bottomIdentifier = @"_UIViewControllerBottom";

@interface UINibLayoutSupport : UIView <UILayoutSupport> {
	NSString *_identifier;
	NSArray *_constraintsToRemove;
	NSLayoutConstraint *_height;
}
- (instancetype)_initWithIdentifier:(NSString *)identifier;
- (BOOL)_hasIdentifier:(NSString *)identifier;
@end

@implementation UINibLayoutSupport

- (instancetype)_initWithIdentifier:(NSString *)identifier
{
	if ((self = [super initWithFrame:CGRectZero])) {
		_identifier = [identifier copy];
		[self setHidden:YES];
		[self setUserInteractionEnabled:NO];
		[self setTranslatesAutoresizingMaskIntoConstraints:NO];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_identifier = [coder decodeObjectForKey:@"_UILayoutGuideIdentifier"];
		/* The design time position and size, replaced at run time. */
		_constraintsToRemove = [coder decodeObjectForKey:@"_UILayoutGuideConstraintsToRemove"];
	}
	return self;
}

- (void)awakeFromNib
{
	[super awakeFromNib];
	for (NSLayoutConstraint *constraint in _constraintsToRemove)
		[constraint setActive:NO];
	_constraintsToRemove = nil;
	[self _install];
}

/* Pins the guide to the leading and its own edge of the view, as high as the
 * inset there. */
- (void)_install
{
	UIView *view = [self superview];
	if (view == nil)
		return;
	NSLayoutAttribute edge = [self _hasIdentifier:topIdentifier] ? NSLayoutAttributeTop : NSLayoutAttributeBottom;
	[[[self leadingAnchor] constraintEqualToAnchor:[view leadingAnchor]] setActive:YES];
	[[NSLayoutConstraint constraintWithItem:self attribute:edge relatedBy:NSLayoutRelationEqual
	                                 toItem:view attribute:edge multiplier:1 constant:0] setActive:YES];
	[self _updateLayoutSupport];
}

- (BOOL)_hasIdentifier:(NSString *)identifier
{
	return [_identifier isEqualToString:identifier];
}

- (void)_updateLayoutSupport
{
	UIEdgeInsets insets = [[self superview] safeAreaInsets];
	CGFloat height = [self _hasIdentifier:topIdentifier] ? insets.top : insets.bottom;
	if (_height == nil) {
		_height = [[self heightAnchor] constraintEqualToConstant:height];
		[_height setActive:YES];
	} else if ([_height constant] != height) {
		[_height setConstant:height];
	}
}

- (CGFloat)length
{
	[self _updateLayoutSupport];
	return [_height constant];
}

@end

void _UIKitUpdateLayoutSupport(UIView *view)
{
	if ([view isKindOfClass:[UINibLayoutSupport class]])
		[(UINibLayoutSupport *)view _updateLayoutSupport];
}

@implementation UIViewController (UILayoutSupport)

- (id<UILayoutSupport>)_layoutSupport:(NSString *)identifier
{
	UIView *view = [self view];
	for (UIView *subview in [view subviews])
		if ([subview isKindOfClass:[UINibLayoutSupport class]]
		    && [(UINibLayoutSupport *)subview _hasIdentifier:identifier])
			return (UINibLayoutSupport *)subview;
	UINibLayoutSupport *support = [[UINibLayoutSupport alloc] _initWithIdentifier:identifier];
	[view addSubview:support];
	[support _install];
	return support;
}

- (id<UILayoutSupport>)topLayoutGuide
{
	return [self _layoutSupport:topIdentifier];
}

- (id<UILayoutSupport>)bottomLayoutGuide
{
	return [self _layoutSupport:bottomIdentifier];
}

@end
