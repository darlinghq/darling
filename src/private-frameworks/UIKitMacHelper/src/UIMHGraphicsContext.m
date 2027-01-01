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
#import <AppKit/AppKit.h>
#import <UIKitMacHelper/UIKitMacHelper.h>

/* The contexts that were current before each push, per thread.
 * +saveGraphicsState is not used: it does nothing without a current context,
 * which is the usual case in a Catalyst process. */
static NSMutableArray *previousContexts(void)
{
	NSMutableDictionary *dictionary = [[NSThread currentThread] threadDictionary];
	NSMutableArray *stack = [dictionary objectForKey:@"org.darling.UIKitMacHelper.contexts"];
	if (stack == nil) {
		stack = [NSMutableArray array];
		[dictionary setObject:stack forKey:@"org.darling.UIKitMacHelper.contexts"];
	}
	return stack;
}

@implementation UIMHGraphicsContext

+ (void)pushCGContext:(CGContextRef)context
{
	[previousContexts() addObject:(id)[NSGraphicsContext currentContext] ?: [NSNull null]];
	[NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithGraphicsPort:context flipped:YES]];
}

+ (void)popCGContext
{
	id previous = [previousContexts() lastObject];
	[NSGraphicsContext setCurrentContext:previous == [NSNull null] ? nil : previous];
	[previousContexts() removeLastObject];
}

@end
