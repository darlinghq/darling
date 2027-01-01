/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <LocalAuthenticationEmbeddedUI/LAAuthenticationView.h>

// The view shows the icon of the authentication mechanism that its context uses, and the state of the evaluation.
// LAContext has no such mechanism in Darling and every evaluation fails, so there is no icon and the view stays empty.
@implementation LAAuthenticationView

@synthesize context = _context;
@synthesize controlSize = _controlSize;

- (instancetype)initWithContext:(LAContext *)context
{
	return [self initWithContext:context controlSize:NSControlSizeRegular];
}

- (instancetype)initWithContext:(LAContext *)context controlSize:(NSControlSize)controlSize
{
	self = [super initWithFrame:NSZeroRect];
	if (self) {
		_context = [context retain];
		_controlSize = controlSize;

		// QUIRK: the view is a square whose side depends on the control size: mini 16, small 32, large 128, and 64 for
		// every other value. Two required constraints of its own set the size, so a frame lasts until the next layout.
		// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2); other versions were not checked.
		// Test: tests/src/localauthenticationembeddedui_view.m
		CGFloat side = 64;
		if (controlSize == NSControlSizeMini)
			side = 16;
		else if (controlSize == NSControlSizeSmall)
			side = 32;
		else if (controlSize == NSControlSizeLarge)
			side = 128;
		self.translatesAutoresizingMaskIntoConstraints = NO;
		[self.widthAnchor constraintEqualToConstant:side].active = YES;
		[self.heightAnchor constraintEqualToAnchor:self.widthAnchor].active = YES;
	}
	return self;
}

- (void)dealloc
{
	[_context release];
	[super dealloc];
}

@end
