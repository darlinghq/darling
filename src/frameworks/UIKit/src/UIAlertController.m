/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#import <UIKit/UIAlertController.h>
#import <Foundation/NSException.h>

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

@end
