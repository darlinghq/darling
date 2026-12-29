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
#import <CoreServices/CoreServices.h>

@interface UIMHHostWindow ()
- (NSWindow *)nativeWindow;
@end

@implementation UIMHHostWindow (Titlebar)

- (void)setToolbar:(id)toolbar
{
	[[self nativeWindow] setToolbar:toolbar];
}

- (void)setToolbarStyle:(NSInteger)style
{
	NSWindow *window = [self nativeWindow];
	if ([window respondsToSelector:@selector(setToolbarStyle:)])
		[window setToolbarStyle:(NSWindowToolbarStyle)style];
}

- (void)setSeparatorStyle:(NSInteger)style
{
	NSWindow *window = [self nativeWindow];
	if ([window respondsToSelector:@selector(setTitlebarSeparatorStyle:)])
		[window setTitlebarSeparatorStyle:(NSTitlebarSeparatorStyle)style];
}

- (void)setTitleHidden:(BOOL)hidden
{
	NSWindow *window = [self nativeWindow];
	if ([window respondsToSelector:@selector(setTitleVisibility:)])
		[window setTitleVisibility:hidden ? NSWindowTitleHidden : NSWindowTitleVisible];
}

- (void)setRepresentedURL:(NSURL *)url
{
	[[self nativeWindow] setRepresentedURL:url];
}

- (void)setSubtitle:(NSString *)subtitle
{
	NSWindow *window = [self nativeWindow];
	if ([window respondsToSelector:@selector(setSubtitle:)])
		[window setSubtitle:subtitle ?: @""];
}

static CGFloat mainScreenHeight(void)
{
	NSArray<NSScreen *> *screens = [NSScreen screens];
	return [screens count] ? [[screens objectAtIndex:0] frame].size.height : 0;
}

- (CGRect)frameOnScreen
{
	NSRect frame = [[self nativeWindow] frame];
	return CGRectMake(frame.origin.x, mainScreenHeight() - NSMaxY(frame), frame.size.width, frame.size.height);
}

- (void)setFrameOnScreen:(CGRect)frame
{
	[[self nativeWindow] setFrame:NSMakeRect(frame.origin.x, mainScreenHeight() - CGRectGetMaxY(frame),
		frame.size.width, frame.size.height) display:YES];
}

- (BOOL)isFullScreen
{
	return ([[self nativeWindow] styleMask] & NSWindowStyleMaskFullScreen) != 0;
}

@end

@implementation UIMHHostWindow (Controls)

- (void)setClosable:(BOOL)closable miniaturizable:(BOOL)miniaturizable
{
	NSWindow *window = [self nativeWindow];
	NSUInteger mask = [window styleMask] & ~(NSUInteger)(NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable);
	if (closable)
		mask |= NSWindowStyleMaskClosable;
	if (miniaturizable)
		mask |= NSWindowStyleMaskMiniaturizable;
	[window setStyleMask:mask];
}

- (void)performWindowDrag
{
	NSWindow *window = [self nativeWindow];
	NSEvent *event = [NSApp currentEvent];
	if (event != nil && [window respondsToSelector:@selector(performWindowDragWithEvent:)])
		[window performWindowDragWithEvent:event];
}

@end

@implementation UIMHSystem

+ (BOOL)openURL:(NSURL *)url
{
	return [[NSWorkspace sharedWorkspace] openURL:url];
}

+ (BOOL)canOpenURL:(NSURL *)url
{
	if ([url isFileURL])
		return [[NSFileManager defaultManager] fileExistsAtPath:[url path]];
	CFURLRef application = LSCopyDefaultApplicationURLForURL((__bridge CFURLRef)url, kLSRolesAll, NULL);
	if (application == NULL)
		return NO;
	CFRelease(application);
	return YES;
}

+ (void)setDockBadgeLabel:(NSString *)label
{
	[[NSApp dockTile] setBadgeLabel:label];
}

@end
