/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#import "UIKitLayoutPrivate.h"
#import "UIKitPrivate.h"

static const CGFloat alertWidth = 270;
static const CGFloat alertMargin = 16;
static const CGFloat alertRowHeight = 44;

@interface UIAlertController (UIKitCoreAlertView)
- (void)_choose:(UIButton *)button;
@end

/* An alert or action sheet: a panel over a dimmed window.  A click outside an
 * action sheet chooses its cancel action. */
@interface _UIAlertPresentationController : UIPresentationController
@end

@implementation _UIAlertPresentationController

- (BOOL)shouldRemovePresentersView { return NO; }
- (UIColor *)_dimmingColor { return [UIColor colorWithWhite:0 alpha:0.2]; }

- (CGRect)frameOfPresentedViewInContainerView
{
	CGRect bounds = _UIKitBoundsBelowToolbar([self containerView]);
	UIAlertController *alert = (UIAlertController *)[self presentedViewController];
	CGSize size = [alert preferredContentSize];
	size.height = MIN(size.height, bounds.size.height);
	CGFloat y = [alert preferredStyle] == UIAlertControllerStyleAlert
	            ? floor(CGRectGetMidY(bounds) - size.height / 2)
	            : MAX(CGRectGetMaxY(bounds) - size.height - alertMargin, bounds.origin.y);
	return CGRectMake(floor((bounds.size.width - size.width) / 2), y, size.width, size.height);
}

- (void)_userDismiss
{
	UIAlertController *alert = (UIAlertController *)[self presentedViewController];
	if ([alert preferredStyle] != UIAlertControllerStyleActionSheet)
		return;
	for (UIAlertAction *action in [alert actions]) {
		if ([action style] == UIAlertActionStyleCancel) {
			UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
			[button setTag:(NSInteger)[[alert actions] indexOfObjectIdenticalTo:action]];
			[alert _choose:button];
			return;
		}
	}
}

@end

@implementation UIAlertAction

// Returns a new action with the given title, style and handler. A nil title and a nil handler are
// accepted and the title is copied.
+ (instancetype)actionWithTitle:(NSString *)title style:(UIAlertActionStyle)style
                        handler:(void (^)(UIAlertAction *))handler
{
	UIAlertAction *action = [[self alloc] init];
	action->_uiTitle = [title copy];
	action->_uiStyle = style;
	action->_uiHandler = [handler copy];
	return action;
}

- (NSString *)title { return _uiTitle; }
- (UIAlertActionStyle)style { return _uiStyle; }
- (BOOL)isEnabled { return !_uiDisabled; }
- (void)setEnabled:(BOOL)enabled { _uiDisabled = !enabled; }

- (id)copyWithZone:(NSZone *)zone
{
	UIAlertAction *copy = [[[self class] allocWithZone:zone] init];
	copy->_uiTitle = _uiTitle;
	copy->_uiStyle = _uiStyle;
	copy->_uiHandler = _uiHandler;
	copy->_uiDisabled = _uiDisabled;
	return copy;
}

@end

@implementation UIAlertController

// Returns a controller with the given title, message and style. A nil title or message is accepted.
+ (instancetype)alertControllerWithTitle:(NSString *)title message:(NSString *)message
                          preferredStyle:(UIAlertControllerStyle)preferredStyle
{
	UIAlertController *controller = [[self alloc] init];
	[controller setTitle:title];
	controller->_uiMessage = [message copy];
	controller->_uiPreferredStyle = preferredStyle;
	return controller;
}

// A plain alloc/init is legal and has no title or message, so the action list must exist for it
// too.  The style of such a controller is Alert (observed on macOS 26.7.3 under Mac Catalyst).
- (instancetype)init
{
	self = [super init];
	if (self != nil) {
		_uiActions = [[NSMutableArray alloc] init];
		_uiPreferredStyle = UIAlertControllerStyleAlert;
	}
	return self;
}

- (NSString *)message { return _uiMessage; }
- (void)setMessage:(NSString *)message { _uiMessage = [message copy]; }
- (UIAlertControllerStyle)preferredStyle { return _uiPreferredStyle; }

// Actions keep the order in which they were added.  A nil action raises
// NSInvalidArgumentException (as on macOS 26.7.3 under Mac Catalyst), and actions is a copy.
- (void)addAction:(UIAlertAction *)action
{
	if (action == nil)
		[NSException raise:NSInvalidArgumentException format:@"UIAlertController addAction: action must not be nil"];
	[_uiActions addObject:action];
}

- (NSArray *)actions { return [_uiActions copy]; }


- (UIAlertAction *)preferredAction { return _uiPreferredAction; }

- (void)setPreferredAction:(UIAlertAction *)action
{
	if (action != nil && [_uiActions indexOfObjectIdenticalTo:action] == NSNotFound)
		[NSException raise:NSInvalidArgumentException format:@"UIAlertController preferredAction must be one of its actions"];
	_uiPreferredAction = action;
}

#pragma mark - Text fields

/* Text fields are offered by alerts only. */
- (void)addTextFieldWithConfigurationHandler:(void (^)(UITextField *))handler
{
	if (_uiPreferredStyle != UIAlertControllerStyleAlert)
		[NSException raise:NSInternalInconsistencyException
		            format:@"Text fields can only be added to an alert controller of style UIAlertControllerStyleAlert"];
	UITextField *field = [[UITextField alloc] initWithFrame:CGRectZero];
	if (_uiTextFields == nil)
		_uiTextFields = [[NSMutableArray alloc] init];
	[_uiTextFields addObject:field];
	if (handler != nil)
		handler(field);
}

- (NSArray *)textFields { return [_uiTextFields copy]; }
- (void)_setTextFields:(NSArray *)fields { _uiTextFields = [fields mutableCopy]; }
- (UIAlertControllerSeverity)severity { return (UIAlertControllerSeverity)_uiSeverity; }
- (void)setSeverity:(UIAlertControllerSeverity)severity { _uiSeverity = severity; }

#pragma mark - Presentation

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIAlertPresentationController alloc] initWithPresentedViewController:self presentingViewController:nil];
}

- (UIModalTransitionStyle)modalTransitionStyle
{
	return UIModalTransitionStyleCrossDissolve;
}

/* An action sheet has a popover presentation controller to take its source;
 * the sheet is shown at the bottom of the window whatever it is set to. */
- (UIPopoverPresentationController *)popoverPresentationController
{
	if (_uiPreferredStyle != UIAlertControllerStyleActionSheet)
		return nil;
	if (_uiActionSheetPopover == nil)
		_uiActionSheetPopover = [[UIPopoverPresentationController alloc] initWithPresentedViewController:self
		                                                                       presentingViewController:nil];
	return _uiActionSheetPopover;
}

- (UILabel *)_labelWithText:(NSString *)text font:(UIFont *)font y:(CGFloat *)y
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	[label setText:text];
	[label setFont:font];
	[label setNumberOfLines:0];
	[label setTextAlignment:NSTextAlignmentCenter];
	CGFloat width = alertWidth - 2 * alertMargin;
	CGFloat height = ceil([label sizeThatFits:CGSizeMake(width, CGFLOAT_MAX)].height);
	[label setFrame:CGRectMake(alertMargin, *y, width, height)];
	*y += height + 4;
	return label;
}

- (void)_addSeparator:(CGRect)frame to:(UIView *)view
{
	UIView *line = [[UIView alloc] initWithFrame:frame];
	[line setBackgroundColor:[UIColor colorWithWhite:0.8 alpha:1]];
	[view addSubview:line];
}

- (void)_addButtonForAction:(UIAlertAction *)action frame:(CGRect)frame to:(UIView *)view
{
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	[button setFrame:frame];
	[button setTitle:[action title] forState:UIControlStateNormal];
	[button setTitleColor:[action style] == UIAlertActionStyleDestructive ? [UIColor redColor] : [view tintColor]
	             forState:UIControlStateNormal];
	if (action == _uiPreferredAction || (_uiPreferredAction == nil && [action style] == UIAlertActionStyleCancel))
		[[button titleLabel] setFont:[UIFont boldSystemFontOfSize:17]];
	[button setEnabled:[action isEnabled]];
	[button setTag:(NSInteger)[_uiActions indexOfObjectIdenticalTo:action]];
	[button addTarget:self action:@selector(_choose:) forControlEvents:UIControlEventTouchUpInside];
	[view addSubview:button];
}

/* Title, message, then the actions in the order added, the cancel action last;
 * an alert with two actions puts them side by side, cancel first. */
- (void)loadView
{
	UIView *panel = [[UIView alloc] initWithFrame:CGRectMake(0, 0, alertWidth, 0)];
	[panel setBackgroundColor:[UIColor whiteColor]];
	[[panel layer] setCornerRadius:14];
	[panel setClipsToBounds:YES];

	CGFloat y = alertMargin;
	if ([[self title] length] > 0)
		[panel addSubview:[self _labelWithText:[self title] font:[UIFont boldSystemFontOfSize:17] y:&y]];
	if ([_uiMessage length] > 0)
		[panel addSubview:[self _labelWithText:_uiMessage font:[UIFont systemFontOfSize:13] y:&y]];
	y += alertMargin - 4;

	for (UITextField *field in _uiTextFields) {
		[field setBorderStyle:UITextBorderStyleRoundedRect];
		[field setFrame:CGRectMake(alertMargin, y, alertWidth - 2 * alertMargin, 30)];
		[panel addSubview:field];
		y += 34;
	}

	NSMutableArray<UIAlertAction *> *ordered = [NSMutableArray array];
	UIAlertAction *cancel = nil;
	for (UIAlertAction *action in _uiActions) {
		if (cancel == nil && [action style] == UIAlertActionStyleCancel)
			cancel = action;
		else
			[ordered addObject:action];
	}

	if (_uiPreferredStyle == UIAlertControllerStyleAlert && [_uiActions count] == 2) {
		[self _addSeparator:CGRectMake(0, y, alertWidth, 1) to:panel];
		NSArray *pair = cancel != nil ? @[cancel, ordered[0]] : ordered;
		[self _addButtonForAction:pair[0] frame:CGRectMake(0, y + 1, alertWidth / 2, alertRowHeight) to:panel];
		[self _addButtonForAction:pair[1]
		                    frame:CGRectMake(alertWidth / 2, y + 1, alertWidth / 2, alertRowHeight) to:panel];
		[self _addSeparator:CGRectMake(alertWidth / 2, y, 1, alertRowHeight + 1) to:panel];
		y += alertRowHeight + 1;
	} else {
		if (cancel != nil)
			[ordered addObject:cancel];
		for (UIAlertAction *action in ordered) {
			[self _addSeparator:CGRectMake(0, y, alertWidth, 1) to:panel];
			[self _addButtonForAction:action frame:CGRectMake(0, y + 1, alertWidth, alertRowHeight) to:panel];
			y += alertRowHeight + 1;
		}
	}

	[panel setFrame:CGRectMake(0, 0, alertWidth, y)];
	[self setPreferredContentSize:CGSizeMake(alertWidth, y)];
	[self setView:panel];
}

/* The handler runs once the alert has been dismissed. */
- (void)_choose:(UIButton *)button
{
	if ([self isBeingDismissed] || [button tag] < 0 || [button tag] >= (NSInteger)[_uiActions count])
		return;
	UIAlertAction *action = _uiActions[(NSUInteger)[button tag]];
	void (^handler)(UIAlertAction *) = action->_uiHandler;
	[[self presentingViewController] dismissViewControllerAnimated:YES completion:^{
		if (handler != nil)
			handler(action);
	}];
}

@end
