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
#import <CoreGraphics/CoreGraphics.h>

void UIRectFrameUsingBlendMode(CGRect rect, CGBlendMode blendMode)
{
	/* A one point frame inside the rectangle, in the current fill colour. */
	CGRect r = CGRectStandardize(rect);
	CGFloat w = MIN(1, r.size.width), h = MIN(1, r.size.height);
	UIRectFillUsingBlendMode(CGRectMake(r.origin.x, r.origin.y, r.size.width, h), blendMode);
	UIRectFillUsingBlendMode(CGRectMake(r.origin.x, CGRectGetMaxY(r) - h, r.size.width, h), blendMode);
	UIRectFillUsingBlendMode(CGRectMake(r.origin.x, r.origin.y + h, w, MAX(0, r.size.height - 2 * h)), blendMode);
	UIRectFillUsingBlendMode(CGRectMake(CGRectGetMaxX(r) - w, r.origin.y + h, w, MAX(0, r.size.height - 2 * h)), blendMode);
}

void UIRectFrame(CGRect rect)
{
	UIRectFrameUsingBlendMode(rect, kCGBlendModeCopy);
}

void UIRectClip(CGRect rect)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context != NULL)
		CGContextClipToRect(context, rect);
}

void UIGraphicsSetPDFContextURLForRect(NSURL *url, CGRect rect)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context != NULL)
		CGPDFContextSetURLForRect(context, (__bridge CFURLRef)url, rect);
}

void UIGraphicsAddPDFContextDestinationAtPoint(NSString *name, CGPoint point)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context != NULL)
		CGPDFContextAddDestinationAtPoint(context, (__bridge CFStringRef)name, point);
}

void UIGraphicsSetPDFContextDestinationForRect(NSString *name, CGRect rect)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context != NULL)
		CGPDFContextSetDestinationForRect(context, (__bridge CFStringRef)name, rect);
}
