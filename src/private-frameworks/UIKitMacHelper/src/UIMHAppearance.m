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
/* The appearance and the system symbol artwork are AppKit's; UIKitCore asks for
 * them here. */
#import <AppKit/AppKit.h>
#import <UIKitMacHelper/UIMHAppearance.h>

@implementation UIMHAppearance

+ (BOOL)isDark
{
	NSAppearance *appearance = NSApp != nil ? [NSApp effectiveAppearance] : [NSAppearance currentAppearance];
	NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
	return [match isEqualToString:NSAppearanceNameDarkAqua];
}

+ (void)observeChangesWithHandler:(void (^)(void))handler
{
	[[NSDistributedNotificationCenter defaultCenter] addObserverForName:@"AppleInterfaceThemeChangedNotification"
	                                                             object:nil
	                                                              queue:[NSOperationQueue mainQueue]
	                                                         usingBlock:^(NSNotification *note) { handler(); }];
}

+ (CGImageRef)newImageForSymbolNamed:(NSString *)name pointSize:(CGFloat)pointSize weight:(CGFloat)weight
                         symbolScale:(NSInteger)symbolScale pixelScale:(CGFloat)pixelScale
                     pointDimensions:(CGSize *)pointDimensions
{
	NSImage *image = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
	if (image == nil)
		return NULL;
	NSImageSymbolConfiguration *configuration =
		[NSImageSymbolConfiguration configurationWithPointSize:pointSize weight:weight scale:(NSImageSymbolScale)symbolScale];
	image = [image imageWithSymbolConfiguration:configuration] ?: image;
	NSSize size = [image size];
	size_t width = (size_t)ceil(size.width * pixelScale), height = (size_t)ceil(size.height * pixelScale);
	if (width == 0 || height == 0)
		return NULL;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (context == NULL)
		return NULL;
	CGContextScaleCTM(context, pixelScale, pixelScale);
	NSGraphicsContext *previous = [NSGraphicsContext currentContext];
	[NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:context flipped:NO]];
	[image drawInRect:NSMakeRect(0, 0, size.width, size.height)];
	[NSGraphicsContext setCurrentContext:previous];
	CGImageRef result = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	*pointDimensions = size;
	return result;
}

@end
