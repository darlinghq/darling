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
#import <UIKit/UIGraphicsContext.h>
#import <Foundation/Foundation.h>
#import <UIKitMacHelper/UIKitMacHelper.h>

/* Each thread has its own stack of drawing contexts (UIKit documents the
 * functions as callable from any thread).  The stack holds CGContextRefs
 * directly: UIKit drawing targets CoreGraphics, never an AppKit context. */
static NSString *const contextStackKey = @"org.darling.UIKit.contextStack";

static NSMutableArray *contextStack(BOOL create)
{
	NSMutableDictionary *dictionary = [[NSThread currentThread] threadDictionary];
	NSMutableArray *stack = [dictionary objectForKey:contextStackKey];
	if (stack == nil && create) {
		stack = [NSMutableArray array];
		[dictionary setObject:stack forKey:contextStackKey];
	}
	return stack;
}

void UIGraphicsPushContext(CGContextRef context)
{
	if (context == NULL)
		[NSException raise:NSInvalidArgumentException format:@"UIGraphicsPushContext requires a context"];
	[contextStack(YES) addObject:(__bridge id)context];
	[UIMHGraphicsContext pushCGContext:context];
}

void UIGraphicsPopContext(void)
{
	NSMutableArray *stack = contextStack(NO);
	if ([stack count] == 0)
		[NSException raise:NSInvalidArgumentException format:@"UIGraphicsPopContext requires a matching push"];
	[stack removeLastObject];
	[UIMHGraphicsContext popCGContext];
	if ([stack count] == 0)
		[[[NSThread currentThread] threadDictionary] removeObjectForKey:contextStackKey];
}

CGContextRef UIGraphicsGetCurrentContext(void)
{
	return (__bridge CGContextRef)[contextStack(NO) lastObject];
}

/* Documented: fills with the current context's fill colour, in copy mode for UIRectFill. */
void UIRectFillUsingBlendMode(CGRect rect, CGBlendMode blendMode)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGContextSaveGState(context);
	CGContextSetBlendMode(context, blendMode);
	CGContextFillRect(context, rect);
	CGContextRestoreGState(context);
}

void UIRectFill(CGRect rect)
{
	UIRectFillUsingBlendMode(rect, kCGBlendModeCopy);
}
