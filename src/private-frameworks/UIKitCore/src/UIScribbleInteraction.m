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


#import <UIKit/UIKit.h>

/* Scribble is handwriting with Apple Pencil, which no Darling host provides:
 * the interactions attach to views and never begin. */

@implementation UIScribbleInteraction {
	__weak UIView *_view;
	__weak id<UIScribbleInteractionDelegate> _delegate;
}

- (instancetype)initWithDelegate:(id<UIScribbleInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

+ (BOOL)isPencilInputExpected { return NO; }
- (id<UIScribbleInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isHandlingWriting { return NO; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end

@implementation UIIndirectScribbleInteraction {
	__weak UIView *_view;
	__weak id<UIIndirectScribbleInteractionDelegate> _delegate;
}

- (instancetype)initWithDelegate:(id<UIIndirectScribbleInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UIIndirectScribbleInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isHandlingWriting { return NO; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end
