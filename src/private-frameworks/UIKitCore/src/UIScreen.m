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

NSNotificationName const UIScreenDidConnectNotification = @"UIScreenDidConnectNotification";
NSNotificationName const UIScreenDidDisconnectNotification = @"UIScreenDidDisconnectNotification";
NSNotificationName const UIScreenModeDidChangeNotification = @"UIScreenModeDidChangeNotification";
NSNotificationName const UIScreenBrightnessDidChangeNotification = @"UIScreenBrightnessDidChangeNotification";
NSNotificationName const UIScreenCapturedDidChangeNotification = @"UIScreenCapturedDidChangeNotification";

/* The size reported when the window system reports no display. */
static const CGSize fallbackScreenSize = { 1024, 768 };

@implementation UIScreen {
	uint32_t _displayID;
}

/* One UIScreen per display ID, so identity survives display list rebuilds. */
static NSMutableDictionary<NSNumber *, UIScreen *> *knownScreens(void)
{
	static NSMutableDictionary *screens;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ screens = [[NSMutableDictionary alloc] init]; });
	return screens;
}

static UIScreen *screenForDisplayID(uint32_t displayID)
{
	NSMutableDictionary *screens = knownScreens();
	@synchronized(screens) {
		UIScreen *screen = screens[@(displayID)];
		if (screen == nil) {
			screen = [[UIScreen alloc] init];
			screen->_displayID = displayID;
			screens[@(displayID)] = screen;
		}
		return screen;
	}
}

+ (UIScreen *)mainScreen
{
	static UIScreen *main;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		UIMHDisplay *display = [[UIMHDisplay displays] firstObject];
		main = screenForDisplayID(display != nil ? [display displayID] : 0);
	});
	return main;
}

+ (NSArray<UIScreen *> *)screens
{
	UIScreen *main = [self mainScreen];
	NSMutableArray *result = [NSMutableArray arrayWithObject:main];
	for (UIMHDisplay *display in [UIMHDisplay displays]) {
		UIScreen *screen = screenForDisplayID([display displayID]);
		if (screen != main)
			[result addObject:screen];
	}
	return result;
}

- (UIMHDisplay *)_display
{
	NSArray<UIMHDisplay *> *displays = [UIMHDisplay displays];
	for (UIMHDisplay *display in displays)
		if ([display displayID] == _displayID)
			return display;
	return self == [UIScreen mainScreen] ? [displays firstObject] : nil;
}

- (CGRect)bounds
{
	UIMHDisplay *display = [self _display];
	CGSize size = display != nil ? [display frame].size : fallbackScreenSize;
	return CGRectMake(0, 0, size.width, size.height);
}

- (CGFloat)scale
{
	UIMHDisplay *display = [self _display];
	return display != nil ? [display scale] : 1.0;
}

- (CGFloat)nativeScale
{
	return [self scale];
}

- (CGRect)nativeBounds
{
	CGRect points = [self bounds];
	CGFloat scale = [self scale];
	return CGRectMake(0, 0, points.size.width * scale, points.size.height * scale);
}

- (NSInteger)maximumFramesPerSecond
{
	NSInteger fps = [[self _display] maximumFramesPerSecond];
	return fps > 0 ? fps : 60;
}

@end
