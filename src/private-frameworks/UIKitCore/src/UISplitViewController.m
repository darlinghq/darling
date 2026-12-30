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
/* A split view controller as columns side by side, separated by one point.
 * UIKit does not document the default widths; they are Darling's choice. */
#import "UIKitPrivate.h"
#include <float.h>

const CGFloat UISplitViewControllerAutomaticDimension = -FLT_MAX;

@implementation UISplitViewController {
	UISplitViewControllerStyle _style;
	/* By UISplitViewControllerColumn; the compact one is only remembered. */
	UIViewController *_columns[5];
	BOOL _hidden[5];
	__weak id<UISplitViewControllerDelegate> _delegate;
	UISplitViewControllerDisplayMode _preferred;
	UISplitViewControllerSplitBehavior _behavior;
	UISplitViewControllerPrimaryEdge _edge;
	CGFloat _fraction;
	CGFloat _primaryWidth;
	CGFloat _minimumWidth;
	CGFloat _maximumWidth;
	CGFloat _supplementaryWidth;
	BOOL _noGesture;
	BOOL _secondaryOnlyButton;
	BOOL _hidesSeparators;
}

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super _initControllerWithNibName:nibName bundle:bundle])) {
		_fraction = UISplitViewControllerAutomaticDimension;
		_primaryWidth = UISplitViewControllerAutomaticDimension;
		_minimumWidth = UISplitViewControllerAutomaticDimension;
		_maximumWidth = UISplitViewControllerAutomaticDimension;
		_supplementaryWidth = UISplitViewControllerAutomaticDimension;
		/* The inspector is shown on request. */
		_hidden[UISplitViewControllerColumnInspector] = YES;
	}
	return self;
}

- (instancetype)initWithStyle:(UISplitViewControllerStyle)style
{
	if ((self = [self _initControllerWithNibName:nil bundle:nil]))
		_style = style;
	return self;
}

- (UISplitViewControllerStyle)style { return _style; }

/* Without a style the list is primary then secondary. */
- (NSArray *)viewControllers
{
	NSMutableArray *controllers = [NSMutableArray array];
	for (int i = 0; i < 3; i++)
		if (_columns[i] != nil)
			[controllers addObject:_columns[i]];
	return controllers;
}

- (void)setViewControllers:(NSArray<UIViewController *> *)controllers
{
	int columns[3] = {0, 2, 1};
	if (_style == UISplitViewControllerStyleTripleColumn) {
		columns[1] = 1;
		columns[2] = 2;
	}
	for (int i = 0; i < 3; i++) {
		int column = columns[i];
		[self setViewController:i < (int)[controllers count] ? controllers[i] : nil
		              forColumn:(UISplitViewControllerColumn)column];
	}
}

- (void)setViewController:(UIViewController *)controller forColumn:(UISplitViewControllerColumn)column
{
	if (column < 0 || column > UISplitViewControllerColumnInspector || _columns[column] == controller)
		return;
	UIViewController *old = _columns[column];
	BOOL visible = [self isViewLoaded] && [[self view] window] != nil;
	_columns[column] = controller;
	if (old != nil) {
		[old willMoveToParentViewController:nil];
		if (visible)
			[old _beginAppearance:NO animated:NO];
		[[old viewIfLoaded] removeFromSuperview];
		if (visible)
			[old _endAppearance:NO animated:NO];
		[old removeFromParentViewController];
	}
	if (controller != nil) {
		[self addChildViewController:controller];
		if ([self isViewLoaded]) {
			if (visible)
				[controller _beginAppearance:YES animated:NO];
			if (column != UISplitViewControllerColumnCompact)
				[[self view] addSubview:[controller view]];
			[self _layoutColumns];
			if (visible)
				[controller _endAppearance:YES animated:NO];
		}
		[controller didMoveToParentViewController:self];
	}
}

- (UIViewController *)viewControllerForColumn:(UISplitViewControllerColumn)column
{
	return column >= 0 && column <= UISplitViewControllerColumnInspector ? _columns[column] : nil;
}

- (void)showColumn:(UISplitViewControllerColumn)column
{
	if (column >= 0 && column <= UISplitViewControllerColumnInspector) {
		_hidden[column] = NO;
		[self _layoutColumns];
	}
}

- (void)hideColumn:(UISplitViewControllerColumn)column
{
	if ((column >= 0 && column < UISplitViewControllerColumnSecondary) || column == UISplitViewControllerColumnInspector) {
		_hidden[column] = YES;
		[self _layoutColumns];
	}
}

- (CGFloat)primaryColumnWidth
{
	CGFloat total = [self isViewLoaded] ? [[self view] bounds].size.width : 0;
	CGFloat width = 320;
	if (_primaryWidth != UISplitViewControllerAutomaticDimension)
		width = _primaryWidth;
	else if (_fraction != UISplitViewControllerAutomaticDimension)
		width = floor(total * _fraction);
	else
		width = MIN(320, floor(total * 0.4));
	if (_minimumWidth != UISplitViewControllerAutomaticDimension)
		width = MAX(width, _minimumWidth);
	if (_maximumWidth != UISplitViewControllerAutomaticDimension)
		width = MIN(width, _maximumWidth);
	return MAX(MIN(width, total), 0);
}

- (void)_layoutColumns
{
	if (![self isViewLoaded])
		return;
	CGRect bounds = [[self view] bounds];
	CGFloat widths[3] = {0, 0, 0};
	BOOL secondaryOnly = [self displayMode] == UISplitViewControllerDisplayModeSecondaryOnly;
	if (_columns[0] != nil && !_hidden[0] && !secondaryOnly)
		widths[0] = [self primaryColumnWidth];
	if (_columns[1] != nil && !_hidden[1] && !secondaryOnly)
		widths[1] = _supplementaryWidth != UISplitViewControllerAutomaticDimension ? _supplementaryWidth : widths[0] ?: 320;
	CGFloat inspector = 0;
	if (_columns[UISplitViewControllerColumnInspector] != nil && !_hidden[UISplitViewControllerColumnInspector]) {
		CGFloat preferred = [self preferredInspectorColumnWidth];
		inspector = MIN(preferred != UISplitViewControllerAutomaticDimension ? preferred : 270, bounds.size.width);
	}
	UIView *inspectorView = [_columns[UISplitViewControllerColumnInspector] viewIfLoaded];
	[inspectorView setHidden:inspector <= 0];
	[inspectorView setFrame:CGRectMake(bounds.size.width - inspector, 0, inspector, bounds.size.height)];
	CGFloat x = 0;
	for (int i = 0; i < 3; i++) {
		UIView *view = [_columns[i] viewIfLoaded] ?: [_columns[i] view];
		CGFloat width = i == 2 ? MAX(bounds.size.width - x - inspector, 0) : widths[i];
		[view setHidden:width <= 0];
		[view setFrame:CGRectMake(_edge == UISplitViewControllerPrimaryEdgeTrailing ? bounds.size.width - x - width : x,
		                          0, width, bounds.size.height)];
		if (width > 0)
			x += width + (_hidesSeparators ? 0 : 1);
	}
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	[[self view] setBackgroundColor:[UIColor lightGrayColor]];
	for (int i = 0; i <= UISplitViewControllerColumnInspector; i++)
		if (_columns[i] != nil && i != UISplitViewControllerColumnCompact)
			[[self view] addSubview:[_columns[i] view]];
	[self _layoutColumns];
}

- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	[self _layoutColumns];
}

- (UISplitViewControllerDisplayMode)displayMode
{
	if (_preferred != UISplitViewControllerDisplayModeAutomatic)
		return _preferred;
	return _columns[1] != nil ? UISplitViewControllerDisplayModeTwoBesideSecondary
	                          : UISplitViewControllerDisplayModeOneBesideSecondary;
}

- (UISplitViewControllerDisplayMode)preferredDisplayMode { return _preferred; }

- (void)setPreferredDisplayMode:(UISplitViewControllerDisplayMode)mode
{
	UISplitViewControllerDisplayMode old = [self displayMode];
	_preferred = mode;
	UISplitViewControllerDisplayMode new = [self displayMode];
	id<UISplitViewControllerDelegate> delegate = _delegate;
	if (old != new && [delegate respondsToSelector:@selector(splitViewController:willChangeToDisplayMode:)])
		[delegate splitViewController:self willChangeToDisplayMode:new];
	[self _layoutColumns];
}

- (id<UISplitViewControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UISplitViewControllerDelegate>)delegate { _delegate = delegate; }
- (UISplitViewControllerSplitBehavior)preferredSplitBehavior { return _behavior; }
- (void)setPreferredSplitBehavior:(UISplitViewControllerSplitBehavior)behavior { _behavior = behavior; }
- (UISplitViewControllerPrimaryEdge)primaryEdge { return _edge; }
- (void)setPrimaryEdge:(UISplitViewControllerPrimaryEdge)edge { _edge = edge; [self _layoutColumns]; }
- (CGFloat)preferredPrimaryColumnWidthFraction { return _fraction; }
- (void)setPreferredPrimaryColumnWidthFraction:(CGFloat)value { _fraction = value; [self _layoutColumns]; }
- (CGFloat)preferredPrimaryColumnWidth { return _primaryWidth; }
- (void)setPreferredPrimaryColumnWidth:(CGFloat)value { _primaryWidth = value; [self _layoutColumns]; }
- (CGFloat)minimumPrimaryColumnWidth { return _minimumWidth; }
- (void)setMinimumPrimaryColumnWidth:(CGFloat)value { _minimumWidth = value; [self _layoutColumns]; }
- (CGFloat)maximumPrimaryColumnWidth { return _maximumWidth; }
- (void)setMaximumPrimaryColumnWidth:(CGFloat)value { _maximumWidth = value; [self _layoutColumns]; }
- (CGFloat)preferredSupplementaryColumnWidth { return _supplementaryWidth; }
- (void)setPreferredSupplementaryColumnWidth:(CGFloat)value { _supplementaryWidth = value; [self _layoutColumns]; }
- (BOOL)isCollapsed { return NO; }
- (BOOL)presentsWithGesture { return !_noGesture; }
- (void)setPresentsWithGesture:(BOOL)presents { _noGesture = !presents; }
- (BOOL)showsSecondaryOnlyButton { return _secondaryOnlyButton; }
- (void)setShowsSecondaryOnlyButton:(BOOL)shows { _secondaryOnlyButton = shows; }
- (BOOL)_showsSeparators { return !_hidesSeparators; }
- (void)_setShowsSeparators:(BOOL)shows { _hidesSeparators = !shows; [self _layoutColumns]; }

@end
