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

/* One first responder per process: Darling's UIKit tracks the key window's
 * first responder only, which is the one events and actions are sent to. */
static __weak UIResponder *sFirstResponder;

UIResponder *_UIKitCurrentFirstResponder(void)
{
	return sFirstResponder;
}

// The values were read from a Mac Catalyst process on macOS 27.3: UIKeyInputDelete is the backspace
// character, the others are their own names.
NSString *const UIKeyInputUpArrow = @"UIKeyInputUpArrow";
NSString *const UIKeyInputDownArrow = @"UIKeyInputDownArrow";
NSString *const UIKeyInputLeftArrow = @"UIKeyInputLeftArrow";
NSString *const UIKeyInputRightArrow = @"UIKeyInputRightArrow";
NSString *const UIKeyInputEscape = @"UIKeyInputEscape";
NSString *const UIKeyInputPageUp = @"UIKeyInputPageUp";
NSString *const UIKeyInputHome = @"UIKeyInputHome";
NSString *const UIKeyInputEnd = @"UIKeyInputEnd";
NSString *const UIKeyInputDelete = @"\b";

@implementation UIResponder

- (UIResponder *)nextResponder
{
	return nil;
}

- (BOOL)canBecomeFirstResponder
{
	return NO;
}

- (BOOL)canResignFirstResponder
{
	return YES;
}

/* The current first responder is asked to resign first; if it refuses, or
 * this responder cannot become first responder, nothing changes. */
- (BOOL)becomeFirstResponder
{
	UIResponder *current = sFirstResponder;
	if (current == self)
		return YES;
	if (![self canBecomeFirstResponder])
		return NO;
	if (current != nil && ![current resignFirstResponder])
		return NO;
	sFirstResponder = self;
	return YES;
}

- (BOOL)resignFirstResponder
{
	if (sFirstResponder == self) {
		if (![self canResignFirstResponder])
			return NO;
		sFirstResponder = nil;
	}
	return YES;
}

- (BOOL)isFirstResponder
{
	return sFirstResponder == self;
}

/* The default event handlers pass the event up the responder chain. */
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[[self nextResponder] touchesBegan:touches withEvent:event];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[[self nextResponder] touchesMoved:touches withEvent:event];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[[self nextResponder] touchesEnded:touches withEvent:event];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[[self nextResponder] touchesCancelled:touches withEvent:event];
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
	[[self nextResponder] pressesBegan:presses withEvent:event];
}

- (void)pressesChanged:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
	[[self nextResponder] pressesChanged:presses withEvent:event];
}

- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
	[[self nextResponder] pressesEnded:presses withEvent:event];
}

- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
	[[self nextResponder] pressesCancelled:presses withEvent:event];
}

/* YES when the class implements the action, otherwise the next responder is
 * asked with the sender unchanged. */
- (BOOL)canPerformAction:(SEL)action withSender:(id)sender
{
	if ([[self class] instancesRespondToSelector:action])
		return YES;
	return [[self nextResponder] canPerformAction:action withSender:sender];
}

/* The first responder along the chain, starting here, that can perform the
 * action. */
- (id)targetForAction:(SEL)action withSender:(id)sender
{
	for (UIResponder *responder = self; responder != nil; responder = [responder nextResponder]) {
		if ([responder canPerformAction:action withSender:sender] && [responder respondsToSelector:action])
			return responder;
	}
	return nil;
}

@end
