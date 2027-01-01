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

/* The scene's own space: its origin is the content origin of the native
 * window, so conversion to and from views goes through the view's window. */
@interface UIWindowSceneCoordinateSpace : NSObject <UICoordinateSpace>
- (instancetype)initWithScene:(UIWindowScene *)scene;
@end

@implementation UIWindowSceneCoordinateSpace {
	__weak UIWindowScene *_scene;
}

- (instancetype)initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init]))
		_scene = scene;
	return self;
}

- (CGRect)bounds
{
	UIMHHostWindow *host = [_scene _hostWindow];
	CGSize size = host != nil ? [host contentSize] : [[_scene screen] bounds].size;
	return CGRectMake(0, 0, size.width, size.height);
}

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

@interface UIWindowSceneGeometry ()
- (instancetype)_initWithScene:(UIWindowScene *)scene;
@end

@interface UITitlebar ()
- (instancetype)_initWithScene:(UIWindowScene *)scene;
- (void)_apply;
@end

@interface UISceneSizeRestrictions ()
- (instancetype)_initWithScene:(UIWindowScene *)scene;
- (void)_apply;
@end

@interface UIStatusBarManager ()
@property (nonatomic, copy) void (^debugMenuHandler)(void); /* private; kept, never called */
- (instancetype)_init;
@end

static const void *const titlebarKey = &titlebarKey;
static const void *const restrictionsKey = &restrictionsKey;
static const void *const statusBarManagerKey = &statusBarManagerKey;

@implementation UITitlebar {
	__weak UIWindowScene *_scene;
}

- (instancetype)_initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init]))
		_scene = scene;
	return self;
}

- (void)_apply
{
	UIMHHostWindow *host = [_scene _hostWindow];
	if (host == nil)
		return;
	/* The toolbar last, so that it comes with its final height. */
	[host setToolbarStyle:_toolbarStyle];
	[host setSeparatorStyle:_separatorStyle];
	[host setTitleHidden:_titleVisibility == UITitlebarTitleVisibilityHidden];
	[host setToolbar:_toolbar];
	[host setRepresentedURL:_representedURL];
}

- (void)setTitleVisibility:(UITitlebarTitleVisibility)value { _titleVisibility = value; [self _apply]; }
- (void)setToolbarStyle:(UITitlebarToolbarStyle)value { _toolbarStyle = value; [self _apply]; }
- (void)setSeparatorStyle:(UITitlebarSeparatorStyle)value { _separatorStyle = value; [self _apply]; }
- (void)setToolbar:(NSToolbar *)value { _toolbar = value; [self _apply]; }
- (void)setRepresentedURL:(NSURL *)value { _representedURL = [value copy]; [self _apply]; }

@end

@implementation UISceneSizeRestrictions {
	__weak UIWindowScene *_scene;
}

- (instancetype)_initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init])) {
		_scene = scene;
		_maximumSize = CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX);
		_allowsFullScreen = YES;
	}
	return self;
}

- (void)_apply
{
	UIMHHostWindow *host = [_scene _hostWindow];
	[host setMinimumContentSize:_minimumSize];
	if (_maximumSize.width < CGFLOAT_MAX || _maximumSize.height < CGFLOAT_MAX)
		[host setMaximumContentSize:_maximumSize];
	if (host == nil)
		return;
	/* A window outside the limits takes them at once (observed on macOS
	 * 26.7.3); AppKit alone would wait for the next resize by the user. */
	CGSize size = [host contentSize];
	CGSize fitted = CGSizeMake(MAX(MIN(size.width, _maximumSize.width), _minimumSize.width),
	                           MAX(MIN(size.height, _maximumSize.height), _minimumSize.height));
	if (!CGSizeEqualToSize(size, fitted))
		[host setContentSize:fitted];
}

- (void)setMinimumSize:(CGSize)size { _minimumSize = size; [self _apply]; }
- (void)setMaximumSize:(CGSize)size { _maximumSize = size; [self _apply]; }

@end

@implementation UIStatusBarManager
- (instancetype)_init { return [super init]; }
- (UIStatusBarStyle)statusBarStyle { return UIStatusBarStyleDefault; }
- (BOOL)isStatusBarHidden { return YES; }
- (CGRect)statusBarFrame { return CGRectZero; }
@end

@implementation UIWindowSceneGeometry {
	CGRect _systemFrame;
	CGSize _minimumSize;
	CGSize _maximumSize;
	UIInterfaceOrientation _orientation;
	id<UICoordinateSpace> _space;
}

- (instancetype)_initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init])) {
		UIMHHostWindow *host = [scene _hostWindow];
		_systemFrame = host != nil ? [host frameOnScreen] : CGRectZero;
		UISceneSizeRestrictions *restrictions = [scene sizeRestrictions];
		_minimumSize = [restrictions minimumSize];
		_maximumSize = [restrictions maximumSize];
		_orientation = [scene interfaceOrientation];
		_space = [scene coordinateSpace];
	}
	return self;
}

- (CGRect)systemFrame { return _systemFrame; }
- (CGSize)minimumSize { return _minimumSize; }
- (CGSize)maximumSize { return _maximumSize; }
- (UIInterfaceOrientation)interfaceOrientation { return _orientation; }
- (id<UICoordinateSpace>)coordinateSpace { return _space; }
- (BOOL)isInterfaceOrientationLocked { return NO; }
- (UIWindowSceneResizingRestrictions)resizingRestrictions { return UIWindowSceneResizingRestrictionsFreeform; }
- (BOOL)isInteractivelyResizing { return NO; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@interface UIWindowSceneGeometryPreferences ()
- (instancetype)_initPreferences;
@end

@implementation UIWindowSceneGeometryPreferences
- (instancetype)_initPreferences { return [super init]; }
@end

@implementation UIWindowSceneGeometryPreferencesIOS
- (instancetype)init
{
	if ((self = [super _initPreferences]))
		_interfaceOrientations = UIInterfaceOrientationMaskAll;
	return self;
}
- (instancetype)initWithInterfaceOrientations:(UIInterfaceOrientationMask)orientations
{
	if ((self = [self init]))
		_interfaceOrientations = orientations;
	return self;
}
@end

@implementation UIWindowSceneGeometryPreferencesMac
- (instancetype)init
{
	if ((self = [super _initPreferences]))
		_systemFrame = CGRectNull;
	return self;
}
- (instancetype)initWithSystemFrame:(CGRect)frame
{
	if ((self = [self init]))
		_systemFrame = frame;
	return self;
}
@end

@implementation UIWindowScene (UISceneRequests)

- (UITitlebar *)titlebar
{
	UITitlebar *titlebar = objc_getAssociatedObject(self, titlebarKey);
	if (titlebar == nil) {
		titlebar = [[UITitlebar alloc] _initWithScene:self];
		objc_setAssociatedObject(self, titlebarKey, titlebar, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return titlebar;
}

- (UISceneSizeRestrictions *)sizeRestrictions
{
	UISceneSizeRestrictions *restrictions = objc_getAssociatedObject(self, restrictionsKey);
	if (restrictions == nil) {
		restrictions = [[UISceneSizeRestrictions alloc] _initWithScene:self];
		objc_setAssociatedObject(self, restrictionsKey, restrictions, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return restrictions;
}

/* Applies the title bar and size restrictions set before the native window
 * existed. */
- (void)_hostWasCreated
{
	[objc_getAssociatedObject(self, titlebarKey) _apply];
	[objc_getAssociatedObject(self, restrictionsKey) _apply];
}

- (UIStatusBarManager *)statusBarManager
{
	UIStatusBarManager *manager = objc_getAssociatedObject(self, statusBarManagerKey);
	if (manager == nil) {
		manager = [[UIStatusBarManager alloc] _init];
		objc_setAssociatedObject(self, statusBarManagerKey, manager, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return manager;
}

/* A Mac window is wider than tall or not; there is no rotation. */
- (UIInterfaceOrientation)interfaceOrientation
{
	CGSize size = [[self coordinateSpace] bounds].size;
	return size.width >= size.height ? UIInterfaceOrientationLandscapeLeft : UIInterfaceOrientationPortrait;
}

- (id<UICoordinateSpace>)coordinateSpace
{
	return [[UIWindowSceneCoordinateSpace alloc] initWithScene:self];
}

- (UIWindowSceneGeometry *)effectiveGeometry
{
	return [[UIWindowSceneGeometry alloc] _initWithScene:self];
}

- (BOOL)isFullScreen
{
	return [[self _hostWindow] isFullScreen];
}

- (void)requestGeometryUpdateWithPreferences:(UIWindowSceneGeometryPreferences *)preferences
    errorHandler:(void (^)(NSError *))errorHandler
{
	UIMHHostWindow *host = [self _hostWindow];
	UISceneErrorCode code = UISceneErrorCodeGeometryRequestUnsupported;
	if ([preferences isKindOfClass:[UIWindowSceneGeometryPreferencesMac class]]) {
		CGRect frame = [(UIWindowSceneGeometryPreferencesMac *)preferences systemFrame];
		if (host != nil && !CGRectIsNull(frame)) {
			[host setFrameOnScreen:frame];
			return;
		}
		code = UISceneErrorCodeGeometryRequestDenied;
	}
	if (errorHandler != nil)
		dispatch_async(dispatch_get_main_queue(), ^{
			errorHandler([NSError errorWithDomain:UISceneErrorDomain code:code userInfo:nil]);
		});
}

- (CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)selector
{
	return [CADisplayLink displayLinkWithTarget:target selector:selector];
}

@end
