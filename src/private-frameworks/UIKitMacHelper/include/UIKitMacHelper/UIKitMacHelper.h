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

/*
 * UIKitMacHelper: the bridge between UIKitCore and AppKit in a Mac Catalyst
 * process.  UIKitCore never links AppKit; everything it needs from the native
 * window system (the application run loop and its lifecycle, native windows
 * that host a CALayer tree, input events, displays and the pasteboard) is
 * reached through the classes declared here.
 *
 * The interface carries only Foundation, CoreGraphics and QuartzCore types, so
 * UIKitCore can import it without seeing AppKit.  These names are Darling's
 * own; this is not Apple's UIKitMacHelper interface.
 */

#ifndef UIKITMACHELPER_UIKITMACHELPER_H
#define UIKITMACHELPER_UIKITMACHELPER_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class CALayer;

NS_ASSUME_NONNULL_BEGIN

/* Modifier flags, with the same bit values as UIKeyModifierFlags (and
 * NSEventModifierFlags, which uses the same bits). */
typedef NS_OPTIONS(NSUInteger, UIMHModifierFlags) {
	UIMHModifierAlphaShift = 1 << 16,
	UIMHModifierShift      = 1 << 17,
	UIMHModifierControl    = 1 << 18,
	UIMHModifierAlternate  = 1 << 19,
	UIMHModifierCommand    = 1 << 20,
	UIMHModifierNumericPad = 1 << 21,
};

typedef NS_ENUM(NSInteger, UIMHPointerPhase) {
	UIMHPointerPhaseDown,
	UIMHPointerPhaseDragged,
	UIMHPointerPhaseUp,
	UIMHPointerPhaseMoved,      /* no button held */
	UIMHPointerPhaseCancelled,  /* the native window lost the pointer grab */
};

/* One pointer event, in the hosting window's content coordinates: points,
 * origin at the top-left corner. */
@interface UIMHPointerEvent : NSObject
@property (nonatomic) UIMHPointerPhase phase;
@property (nonatomic) CGPoint location;
@property (nonatomic) NSTimeInterval timestamp;
@property (nonatomic) NSInteger clickCount;
/* 0 primary, 1 secondary, 2 and up other buttons. */
@property (nonatomic) NSInteger buttonNumber;
@property (nonatomic) UIMHModifierFlags modifierFlags;
@end

/* One key transition.  keyCode is the native (Mac virtual) key code; UIKitCore
 * maps it to a HID usage. */
@interface UIMHKeyEvent : NSObject
@property (nonatomic) BOOL down;
@property (nonatomic) BOOL isRepeat;
@property (nonatomic) unsigned short keyCode;
@property (nonatomic, copy, nullable) NSString *characters;
@property (nonatomic, copy, nullable) NSString *charactersIgnoringModifiers;
@property (nonatomic) UIMHModifierFlags modifierFlags;
@property (nonatomic) NSTimeInterval timestamp;
@end

/* One scroll wheel or trackpad event.  delta is in points, with AppKit's sign
 * (positive moves the content right or down, after the user's natural-scrolling
 * setting); a coarse wheel notch is converted to points.  phase and
 * momentumPhase carry NSEventPhase bits, 0 for a device that reports none. */
typedef NS_OPTIONS(NSUInteger, UIMHScrollPhase) {
	UIMHScrollPhaseNone      = 0,
	UIMHScrollPhaseBegan     = 1 << 0,
	UIMHScrollPhaseStationary = 1 << 1,
	UIMHScrollPhaseChanged   = 1 << 2,
	UIMHScrollPhaseEnded     = 1 << 3,
	UIMHScrollPhaseCancelled = 1 << 4,
	UIMHScrollPhaseMayBegin  = 1 << 5,
};

@interface UIMHScrollEvent : NSObject
@property (nonatomic) CGPoint location;
@property (nonatomic) CGPoint delta;
/* A continuous device (trackpad, Magic Mouse) with point deltas. */
@property (nonatomic) BOOL precise;
@property (nonatomic) UIMHScrollPhase phase;
@property (nonatomic) UIMHScrollPhase momentumPhase;
@property (nonatomic) UIMHModifierFlags modifierFlags;
@property (nonatomic) NSTimeInterval timestamp;
@end

@class UIMHHostWindow;

/* Receives what happens to a host window.  Called on the main thread. */
@protocol UIMHHostWindowClient <NSObject>
- (void)hostWindow:(UIMHHostWindow *)window didResizeTo:(CGSize)size;
/* Another part of the content is under the toolbar. */
- (void)hostWindow:(UIMHHostWindow *)window didChangeTopInset:(CGFloat)inset;
- (void)hostWindowDidBecomeKey:(UIMHHostWindow *)window;
- (void)hostWindowDidResignKey:(UIMHHostWindow *)window;
- (void)hostWindow:(UIMHHostWindow *)window pointerEvent:(UIMHPointerEvent *)event;
- (void)hostWindow:(UIMHHostWindow *)window keyEvent:(UIMHKeyEvent *)event;
@optional
/* Runs the key command for these keys, if a responder has one. */
- (BOOL)hostWindow:(UIMHHostWindow *)window performKeyCommand:(UIMHKeyEvent *)event;
@required
/* Modifier keys changed without another key. */
- (void)hostWindow:(UIMHHostWindow *)window modifierFlagsChanged:(UIMHModifierFlags)flags;
- (void)hostWindow:(UIMHHostWindow *)window scrollEvent:(UIMHScrollEvent *)event;
/* The user asked to close the window; return NO to keep it. */
- (BOOL)hostWindowShouldClose:(UIMHHostWindow *)window;
- (void)hostWindowWillClose:(UIMHHostWindow *)window;
@optional
/* Text from the native input system (NSTextInputClient).  The host window
 * asks first whether anything would take it. */
- (BOOL)hostWindowAcceptsTextInput:(UIMHHostWindow *)window;
- (void)hostWindow:(UIMHHostWindow *)window insertText:(NSString *)text;
- (void)hostWindow:(UIMHHostWindow *)window setMarkedText:(NSString *)text selectedRange:(NSRange)selectedRange;
- (void)hostWindowUnmarkText:(UIMHHostWindow *)window;
/* Where the insertion point is, from the top left corner of the content, so
 * that an input method can show its candidates there. */
- (CGRect)hostWindowCaretRect:(UIMHHostWindow *)window;
/* A key binding or Edit menu command, named by its AppKit selector. */
- (void)hostWindow:(UIMHHostWindow *)window performTextCommand:(NSString *)command;
/* The pointer left the window with no button held. */
- (void)hostWindow:(UIMHHostWindow *)window pointerExitedAt:(CGPoint)location;
/* A trackpad magnification (delta is a fraction) or rotation (counterclockwise
 * degrees).  The phase is Down, Dragged, Up or Cancelled. */
- (void)hostWindow:(UIMHHostWindow *)window transformBy:(CGFloat)delta rotation:(BOOL)rotation
                at:(CGPoint)location phase:(UIMHPointerPhase)phase;
@end

/* One item of a native menu. */
@interface UIMHMenuItem : NSObject
@property (nonatomic, copy, nullable) NSString *title;
@property (nonatomic, nullable) CGImageRef image;
/* The character of the key equivalent, or empty. */
@property (nonatomic, copy, nullable) NSString *keyEquivalent;
@property (nonatomic) UIMHModifierFlags keyModifiers;
@property (nonatomic, getter=isSeparator) BOOL separator;
@property (nonatomic, getter=isDisabled) BOOL disabled;
@property (nonatomic, getter=isHidden) BOOL hidden;
/* 0 off, 1 on, 2 mixed. */
@property (nonatomic) NSInteger state;
@property (nonatomic, copy, nullable) NSArray<UIMHMenuItem *> *submenu;
/* A standard AppKit action sent up the native responder chain ("terminate:"),
 * used instead of the handler. */
@property (nonatomic, copy, nullable) NSString *nativeAction;
@property (nonatomic, copy, nullable) void (^handler)(void);
/* Called before the menu shows, to update the item. */
@property (nonatomic, copy, nullable) void (^validator)(UIMHMenuItem *item);
@end

@interface UIMHMenu : NSObject
/* The titled submenus of the menu bar, in order. */
+ (void)setMainMenuItems:(NSArray<UIMHMenuItem *> *)items;
/* An NSMenu showing the items, for AppKit objects that take one. */
+ (id)nativeMenuWithTitle:(nullable NSString *)title items:(NSArray<UIMHMenuItem *> *)items;
@end

/* A native window whose content is a layer tree supplied by UIKitCore.  The
 * root layer's geometry is flipped (origin at the top-left) and its bounds
 * follow the window's content size. */
@interface UIMHHostWindow : NSObject
- (instancetype)initWithContentSize:(CGSize)size client:(id<UIMHHostWindowClient>)client;
- (instancetype)init NS_UNAVAILABLE;

@property (nonatomic, readonly) CALayer *rootLayer;
@property (nonatomic, weak, nullable) id<UIMHHostWindowClient> client;
@property (nonatomic, copy) NSString *title;
@property (nonatomic) CGSize contentSize;
/* The height of what the window shows over the top of its content: the toolbar,
 * and the title bar where it is part of the content. */
@property (nonatomic, readonly) CGFloat topInset;
/* Whether the client shows content scrolled under the toolbar, which has a background then. */
@property (nonatomic) BOOL contentIsScrolledUnderToolbar;
@property (nonatomic) CGSize minimumContentSize;
@property (nonatomic) CGSize maximumContentSize;
@property (nonatomic, readonly, getter=isKeyWindow) BOOL keyWindow;
@property (nonatomic, readonly, getter=isVisible) BOOL visible;
/* Index into +[UIMHDisplay displays] of the display showing most of the window. */
@property (nonatomic, readonly) NSUInteger displayIndex;

/* Shows a contextual menu at a point of the content and tracks it until it
 * closes.  The chosen item's handler runs before this returns. */
- (void)popUpMenuItems:(NSArray<UIMHMenuItem *> *)items atLocation:(CGPoint)location;

/* The tooltip of the whole content, or nil. */
- (void)setToolTip:(nullable NSString *)toolTip;

- (void)orderFront;
- (void)makeKeyAndOrderFront;
- (void)orderOut;
- (void)close;
@end

/* Makes a Core Graphics context with a top-left origin the current AppKit
 * drawing context as well, so that AppKit and UIFoundation drawing (strings,
 * layout managers) reach it.  Calls must balance. */
@interface UIMHGraphicsContext : NSObject
+ (void)pushCGContext:(CGContextRef)context;
+ (void)popCGContext;
@end

/* Window chrome and state that only some UIKit APIs need.  The toolbar is an
 * NSToolbar; the style values are those of UITitlebar. */
@interface UIMHHostWindow (Titlebar)
- (void)setToolbar:(nullable id)toolbar;
- (void)setToolbarStyle:(NSInteger)style;
- (void)setSeparatorStyle:(NSInteger)style;
- (void)setTitleHidden:(BOOL)hidden;
- (void)setRepresentedURL:(nullable NSURL *)url;
- (void)setSubtitle:(nullable NSString *)subtitle;
/* Points, with the origin at the top-left of the main display. */
- (CGRect)frameOnScreen;
- (void)setFrameOnScreen:(CGRect)frame;
- (BOOL)isFullScreen;
@end

@interface UIMHHostWindow (Controls)
- (void)setClosable:(BOOL)closable miniaturizable:(BOOL)miniaturizable;
/* Moves the window with the pointer, from the press that was last sent to the client. */
- (void)performWindowDrag;
@end

/* System services. */
@interface UIMHSystem : NSObject
+ (BOOL)openURL:(NSURL *)url;
+ (BOOL)canOpenURL:(NSURL *)url;
+ (void)setDockBadgeLabel:(nullable NSString *)label;
@end

/* A display, as AppKit reports it. */
@interface UIMHDisplay : NSObject
/* The main display first. */
+ (NSArray<UIMHDisplay *> *)displays;
/* Called on the main thread after the display configuration changes. */
+ (void)setConfigurationChangeHandler:(void (^)(void))handler;
@property (nonatomic, readonly) uint32_t displayID;
/* Points, with the origin at the top-left of the main display. */
@property (nonatomic, readonly) CGRect frame;
@property (nonatomic, readonly) CGRect visibleFrame;
@property (nonatomic, readonly) CGFloat scale;
@property (nonatomic, readonly) NSInteger maximumFramesPerSecond;
@end

/* Receives the native application's lifecycle.  Called on the main thread. */
@protocol UIMHApplicationClient <NSObject>
- (void)applicationWillFinishLaunching;
- (void)applicationDidFinishLaunching;
- (void)applicationDidBecomeActive;
- (void)applicationWillResignActive;
- (void)applicationDidHide;
- (void)applicationWillUnhide;
- (void)applicationWillTerminate;
/* The user reopened the application (dock click) with no visible window. */
- (void)applicationShouldReopen;
/* URLs, including files, the system asks the application to open. */
- (void)applicationOpenURLs:(NSArray<NSURL *> *)urls;
@optional
/* The items of the Dock menu, asked for each time it opens. */
- (NSArray<UIMHMenuItem *> *)applicationDockMenuItems;
/* Handoff and other continued activities. */
- (void)applicationWillContinueUserActivityWithType:(NSString *)type;
- (BOOL)applicationContinueUserActivity:(NSUserActivity *)activity;
- (void)applicationDidFailToContinueUserActivityWithType:(NSString *)type error:(NSError *)error;
- (void)applicationDidUpdateUserActivity:(NSUserActivity *)activity;
@end

@interface UIMHApplication : NSObject
/* Creates the native application object with the client as its lifecycle
 * receiver and runs the main event loop.  Does not return. */
+ (void)runWithClient:(id<UIMHApplicationClient>)client NS_SWIFT_UNAVAILABLE("");
+ (BOOL)isActive;
+ (BOOL)isHidden;
+ (void)terminate;
/* Sets the application's main menu from the bundle name; standard items only. */
+ (void)installStandardMenus;
@end

/* A native pasteboard.  Items are dictionaries from a type identifier (UTI)
 * to NSData or NSString. */
@interface UIMHPasteboard : NSObject
+ (UIMHPasteboard *)generalPasteboard;
+ (UIMHPasteboard *)pasteboardWithName:(NSString *)name;
+ (UIMHPasteboard *)pasteboardWithUniqueName;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSInteger changeCount;
@property (nonatomic, readonly) NSArray<NSString *> *types;
@property (nonatomic, readonly) NSArray<NSDictionary<NSString *, id> *> *items;
- (nullable NSData *)dataForType:(NSString *)type;
- (void)clearContents;
- (void)addItems:(NSArray<NSDictionary<NSString *, id> *> *)items;
- (void)releaseGlobally;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKITMACHELPER_UIKITMACHELPER_H */
