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

#import <UIKitMacHelper/UIKitMacHelper.h>
#import <AppKit/AppKit.h>

@interface UIMHDisplay ()
@property (nonatomic, readwrite) uint32_t displayID;
@property (nonatomic, readwrite) CGRect frame;
@property (nonatomic, readwrite) CGFloat scale;
@end

/* AppKit screen rectangles grow upwards from the main screen's bottom-left
 * corner; UIKit's grow downwards from its top-left corner. */
static CGRect topLeftRect(NSRect rect, CGFloat mainHeight)
{
	return CGRectMake(rect.origin.x, mainHeight - NSMaxY(rect), rect.size.width, rect.size.height);
}

@implementation UIMHDisplay {
	NSScreen *_screen;
	CGFloat _mainHeight;
}

+ (void)setConfigurationChangeHandler:(void (^)(void))handler
{
	[[NSNotificationCenter defaultCenter] addObserverForName:NSApplicationDidChangeScreenParametersNotification
		object:nil queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification *note) { handler(); }];
}

+ (NSArray<UIMHDisplay *> *)displays
{
	NSArray<NSScreen *> *screens = [NSScreen screens];
	NSMutableArray<UIMHDisplay *> *result = [NSMutableArray arrayWithCapacity:[screens count]];
	CGFloat mainHeight = [screens count] ? [[screens objectAtIndex:0] frame].size.height : 0;
	for (NSScreen *screen in screens) {
		UIMHDisplay *display = [[UIMHDisplay alloc] init];
		display.displayID = [screen cgDirectDisplayID];
		display.frame = topLeftRect([screen frame], mainHeight);
		display->_screen = screen;
		display->_mainHeight = mainHeight;
		CGFloat scale = [screen backingScaleFactor];
		display.scale = scale > 0 ? scale : 1.0;
		[result addObject:display];
	}
	return result;
}

/* These two ask the window system, and most users of a display want only its
 * size or scale. */
- (CGRect)visibleFrame { return topLeftRect([_screen visibleFrame], _mainHeight); }
- (NSInteger)maximumFramesPerSecond { return [_screen maximumFramesPerSecond]; }

@end
