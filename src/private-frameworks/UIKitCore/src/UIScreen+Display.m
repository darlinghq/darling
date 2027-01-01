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
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>

@interface UIScreenMode ()
- (instancetype)_initWithSize:(CGSize)size;
@end

@implementation UIScreenMode {
	CGSize _size;
}

- (instancetype)_initWithSize:(CGSize)size
{
	if ((self = [super init]))
		_size = size;
	return self;
}

- (CGSize)size { return _size; }
- (CGFloat)pixelAspectRatio { return 1.0; }

@end

/* A screen's coordinate space: its bounds, with a window's scene filling the
 * screen from the origin, so conversion between it and a view goes through the
 * view's window. */
@interface UIScreenCoordinateSpace : NSObject <UICoordinateSpace>
@end

@implementation UIScreenCoordinateSpace {
	__weak UIScreen *_screen;
}

- (instancetype)initWithScreen:(UIScreen *)screen
{
	if ((self = [super init]))
		_screen = screen;
	return self;
}

- (CGRect)bounds { return [_screen bounds]; }

- (CGPoint)convertPoint:(CGPoint)point toCoordinateSpace:(id<UICoordinateSpace>)space
{
	return [(id)space isKindOfClass:[UIView class]] ? [(UIView *)space convertPoint:point fromView:nil] : point;
}

- (CGPoint)convertPoint:(CGPoint)point fromCoordinateSpace:(id<UICoordinateSpace>)space
{
	return [(id)space isKindOfClass:[UIView class]] ? [(UIView *)space convertPoint:point toView:nil] : point;
}

- (CGRect)convertRect:(CGRect)rect toCoordinateSpace:(id<UICoordinateSpace>)space
{
	return [(id)space isKindOfClass:[UIView class]] ? [(UIView *)space convertRect:rect fromView:nil] : rect;
}

- (CGRect)convertRect:(CGRect)rect fromCoordinateSpace:(id<UICoordinateSpace>)space
{
	return [(id)space isKindOfClass:[UIView class]] ? [(UIView *)space convertRect:rect toView:nil] : rect;
}

@end

@implementation UIScreen (Display)

static const void *const coordinateSpaceKey = &coordinateSpaceKey;

/* Connections and disconnections of displays are reported by comparing the
 * screen list at each change of the native screen configuration. */
+ (void)load
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		dispatch_async(dispatch_get_main_queue(), ^{
			__block NSArray<UIScreen *> *known = [UIScreen screens];
			[UIMHDisplay setConfigurationChangeHandler:^{
				NSArray<UIScreen *> *now = [UIScreen screens];
				NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
				for (UIScreen *screen in now) {
					if ([known indexOfObjectIdenticalTo:screen] == NSNotFound)
						[center postNotificationName:UIScreenDidConnectNotification object:screen];
					else
						[center postNotificationName:UIScreenModeDidChangeNotification object:screen];
				}
				for (UIScreen *screen in known)
					if ([now indexOfObjectIdenticalTo:screen] == NSNotFound)
						[center postNotificationName:UIScreenDidDisconnectNotification object:screen];
				known = now;
			}];
		});
	});
}

- (UIScreenMode *)currentMode
{
	return [[UIScreenMode alloc] _initWithSize:[self nativeBounds].size];
}

- (void)setCurrentMode:(UIScreenMode *)mode
{
	/* A Mac display's mode is chosen by the system. */
}

- (UIScreenMode *)preferredMode { return [self currentMode]; }

- (NSArray<UIScreenMode *> *)availableModes { return @[[self currentMode]]; }

/* Darling controls no backlight.  A Mac Catalyst process on macOS 27.3 also
 * reads -1 for a display without brightness control, and setting it changes
 * nothing, so no change notification is posted.
 * GUESS: on iOS the same for now, though the documentation has values from 0 to 1 there. */
- (CGFloat)brightness { return -1; }
- (void)setBrightness:(CGFloat)brightness { }
- (BOOL)wantsSoftwareDimming { return NO; }
- (void)setWantsSoftwareDimming:(BOOL)value { }

- (UIScreen *)mirroredScreen { return nil; }
- (BOOL)isCaptured { return NO; }
- (CFTimeInterval)calibratedLatency { return 0; }
- (CGFloat)currentEDRHeadroom { return 1; }
- (CGFloat)potentialEDRHeadroom { return 1; }

- (id<UICoordinateSpace>)coordinateSpace
{
	id space = objc_getAssociatedObject(self, coordinateSpaceKey);
	if (space == nil) {
		space = [[UIScreenCoordinateSpace alloc] initWithScreen:self];
		objc_setAssociatedObject(self, coordinateSpaceKey, space, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return space;
}

- (id<UICoordinateSpace>)fixedCoordinateSpace { return [self coordinateSpace]; }

- (CGRect)applicationFrame
{
	UIMHDisplay *main = [[UIMHDisplay displays] firstObject];
	for (UIMHDisplay *display in [UIMHDisplay displays]) {
		if (CGSizeEqualToSize([display frame].size, [self bounds].size)) {
			main = display;
			break;
		}
	}
	if (main == nil)
		return [self bounds];
	CGRect frame = [main frame], visible = [main visibleFrame];
	return CGRectMake(visible.origin.x - frame.origin.x, visible.origin.y - frame.origin.y,
	                  visible.size.width, visible.size.height);
}

/* The link fires at the display's refresh rate once added to a run loop. */
- (CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)selector
{
	return [CADisplayLink displayLinkWithTarget:target selector:selector];
}

@end
