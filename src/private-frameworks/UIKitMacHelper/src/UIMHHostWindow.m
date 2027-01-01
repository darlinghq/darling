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
#import <UIKitMacHelper/UIMHAccessibility.h>
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import "UIMHMenuPrivate.h"

@implementation UIMHPointerEvent
@end

@implementation UIMHKeyEvent
@end

@implementation UIMHScrollEvent
@end

/* Points per line for a device that reports line deltas (a choice: AppKit
 * documents only that such deltas are not in points). */
static const CGFloat pointsPerScrollLine = 10;

/* The native view that hosts the layer tree and turns AppKit input into the
 * bridge's event objects.  Flipped, so locations are top-left based. */
@interface UIMHHostView : NSView <NSTextInputClient>
@property (nonatomic, weak) UIMHHostWindow *owner;
@end

/* What AppKit asks to give the toolbar over scrolled content a background and a separator. */
@protocol NSScrollViewSeparatorTrackingAdapter
- (NSRect)scrollViewFrame;
- (BOOL)hasScrolledContentsUnderTitlebar;
@end

@interface NSWindow (DarlingSeparatorTracking)
- (BOOL)registerScrollViewSeparatorTrackingAdapter:(id<NSScrollViewSeparatorTrackingAdapter>)adapter;
- (void)unregisterScrollViewSeparatorTrackingAdapter:(id<NSScrollViewSeparatorTrackingAdapter>)adapter;
@end

@interface UIMHScrolledContent : NSObject <NSScrollViewSeparatorTrackingAdapter>
@property (nonatomic, weak) NSView *view;
@end

@implementation UIMHScrolledContent
- (NSRect)scrollViewFrame { return [_view convertRect:[_view bounds] toView:nil]; }
- (BOOL)hasScrolledContentsUnderTitlebar { return YES; }
@end

@interface UIMHHostWindow () <NSWindowDelegate>
- (void)hostViewDidResize:(NSSize)size;
- (void)setPress:(NSEvent *)event;
@end

/* The content of a Mac Catalyst window reaches under its title bar and toolbar. */
@interface UIMHContentWindow : NSWindow
@end

@interface NSWindow (DarlingWindowChrome)
+ (BOOL)hasMainMenuForStyleMask:(NSWindowStyleMask)styleMask;
@end

@implementation UIMHContentWindow

/* The menu strip in the window is a row of its own above the content, which leaves the room for it as in a window
 * without full-size content. */
+ (BOOL)hasMainMenuForStyleMask:(NSWindowStyleMask)styleMask
{
	return [super hasMainMenuForStyleMask:styleMask & ~(NSWindowStyleMask)NSWindowStyleMaskFullSizeContentView];
}

/* Darling's AppKit asks this: the content gets the mouse where the toolbar has no item. */
- (BOOL)_toolbarLeavesEmptyPartsToContent
{
	return YES;
}

@end

static void *layoutRectContext = &layoutRectContext;

static UIMHModifierFlags modifierFlagsOf(NSEventModifierFlags flags)
{
	/* The bridge's bits are the AppKit device-independent bits. */
	return (UIMHModifierFlags)(flags & (UIMHModifierAlphaShift | UIMHModifierShift | UIMHModifierControl
	                                    | UIMHModifierAlternate | UIMHModifierCommand | UIMHModifierNumericPad));
}

static NSString *plainString(id string)
{
	return [string isKindOfClass:[NSAttributedString class]] ? [string string] : string;
}

@implementation UIMHHostView {
	NSUInteger _markedLength;
}

- (BOOL)isFlipped
{
	return YES;
}

/* UIKit's elements are the host view's accessibility children. */
- (BOOL)isAccessibilityElement
{
	return NO;
}

- (NSArray *)accessibilityChildren
{
	return [UIMHAccessibility elementsForHostWindow:_owner view:self];
}

- (BOOL)acceptsFirstResponder
{
	return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
	return YES;
}

- (void)setFrameSize:(NSSize)size
{
	[super setFrameSize:size];
	[_owner hostViewDidResize:size];
}

- (void)sendPointer:(NSEvent *)event phase:(UIMHPointerPhase)phase
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	if (client == nil)
		return;
	if (phase == UIMHPointerPhaseDown)
		[owner setPress:event];
	UIMHPointerEvent *pointer = [[UIMHPointerEvent alloc] init];
	pointer.phase = phase;
	pointer.location = NSPointToCGPoint([self convertPoint:[event locationInWindow] fromView:nil]);
	pointer.timestamp = [event timestamp];
	if (phase != UIMHPointerPhaseMoved) {
		pointer.clickCount = [event clickCount];
		pointer.buttonNumber = [event buttonNumber];
	}
	pointer.modifierFlags = modifierFlagsOf([event modifierFlags]);
	[client hostWindow:owner pointerEvent:pointer];
}

- (void)mouseDown:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDown]; }
- (void)mouseDragged:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDragged]; }
- (void)mouseUp:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseUp]; }
- (void)mouseMoved:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseMoved]; }
- (void)rightMouseDown:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDown]; }
- (void)rightMouseDragged:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDragged]; }
- (void)rightMouseUp:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseUp]; }
- (void)otherMouseDown:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDown]; }
- (void)otherMouseDragged:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseDragged]; }
- (void)otherMouseUp:(NSEvent *)event { [self sendPointer:event phase:UIMHPointerPhaseUp]; }

static UIMHKeyEvent *keyEventFrom(NSEvent *event, BOOL down)
{
	UIMHKeyEvent *key = [[UIMHKeyEvent alloc] init];
	key.down = down;
	key.isRepeat = down && [event isARepeat];
	key.keyCode = [event keyCode];
	key.characters = [event characters];
	key.charactersIgnoringModifiers = [event charactersIgnoringModifiers];
	key.modifierFlags = modifierFlagsOf([event modifierFlags]);
	key.timestamp = [event timestamp];
	return key;
}

- (void)sendKey:(NSEvent *)event down:(BOOL)down
{
	UIMHHostWindow *owner = _owner;
	[[owner client] hostWindow:owner keyEvent:keyEventFrom(event, down)];
}

/* QUIRK: a key command of a responder wins over the menu item with the same
 * keys, so it is tried before the menu bar.  Not documented.  Evidence:
 * black-box observation of Mac Catalyst on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_input_pointer.m */
- (BOOL)performKeyEquivalent:(NSEvent *)event
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	if ([[self window] isKeyWindow]
	    && ([event modifierFlags] & (NSEventModifierFlagCommand | NSEventModifierFlagControl))
	    && [client respondsToSelector:@selector(hostWindow:performKeyCommand:)]
	    && [client hostWindow:owner performKeyCommand:keyEventFrom(event, YES)])
		return YES;
	return [super performKeyEquivalent:event];
}

/* A key press goes to UIKit as a press first; when a responder takes text,
 * the native input system then turns it into text, marked text or a command. */
- (void)keyDown:(NSEvent *)event
{
	[self sendKey:event down:YES];
	if ([self acceptsTextInput])
		[self interpretKeyEvents:[NSArray arrayWithObject:event]];
}
- (void)keyUp:(NSEvent *)event { [self sendKey:event down:NO]; }

#pragma mark - NSTextInputClient

/* The text itself lives in UIKit's responder; only what input methods need to
 * compose is tracked here. */
- (BOOL)acceptsTextInput
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	return [client respondsToSelector:@selector(hostWindowAcceptsTextInput:)]
	       && [client hostWindowAcceptsTextInput:owner];
}

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange
{
	UIMHHostWindow *owner = _owner;
	_markedLength = 0;
	if ([self acceptsTextInput])
		[[owner client] hostWindow:owner insertText:plainString(string)];
}

- (void)insertText:(id)string
{
	[self insertText:string replacementRange:NSMakeRange(NSNotFound, 0)];
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selectedRange replacementRange:(NSRange)replacementRange
{
	UIMHHostWindow *owner = _owner;
	_markedLength = [plainString(string) length];
	if ([self acceptsTextInput])
		[[owner client] hostWindow:owner setMarkedText:plainString(string) selectedRange:selectedRange];
}

- (void)unmarkText
{
	UIMHHostWindow *owner = _owner;
	_markedLength = 0;
	if ([self acceptsTextInput])
		[[owner client] hostWindowUnmarkText:owner];
}

- (void)doCommandBySelector:(SEL)selector
{
	UIMHHostWindow *owner = _owner;
	if ([self acceptsTextInput])
		[[owner client] hostWindow:owner performTextCommand:NSStringFromSelector(selector)];
}

- (BOOL)hasMarkedText { return _markedLength > 0; }
- (NSRange)markedRange { return _markedLength > 0 ? NSMakeRange(0, _markedLength) : NSMakeRange(NSNotFound, 0); }
- (NSRange)selectedRange { return NSMakeRange(_markedLength, 0); }
- (NSArray *)validAttributesForMarkedText { return [NSArray array]; }
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual { return nil; }
- (NSUInteger)characterIndexForPoint:(NSPoint)point { return NSNotFound; }

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	NSRect caret = NSZeroRect;
	if ([client respondsToSelector:@selector(hostWindowCaretRect:)])
		caret = NSRectFromCGRect([client hostWindowCaretRect:owner]);
	return [[self window] convertRectToScreen:[self convertRect:caret toView:nil]];
}

/* The Edit menu. */
- (void)copy:(id)sender { [self doCommandBySelector:@selector(copy:)]; }
- (void)cut:(id)sender { [self doCommandBySelector:@selector(cut:)]; }
- (void)paste:(id)sender { [self doCommandBySelector:@selector(paste:)]; }
- (void)selectAll:(id)sender { [self doCommandBySelector:@selector(selectAll:)]; }

- (void)flagsChanged:(NSEvent *)event
{
	UIMHHostWindow *owner = _owner;
	[[owner client] hostWindow:owner modifierFlagsChanged:modifierFlagsOf([event modifierFlags])];
}

- (void)updateTrackingAreas
{
	[super updateTrackingAreas];
	for (NSTrackingArea *area in [self trackingAreas])
		[self removeTrackingArea:area];
	[self addTrackingArea:[[NSTrackingArea alloc]
		initWithRect:NSZeroRect
		     options:NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect
		       owner:self
		    userInfo:nil]];
}

- (void)mouseEntered:(NSEvent *)event {}

- (void)mouseExited:(NSEvent *)event
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	if ([client respondsToSelector:@selector(hostWindow:pointerExitedAt:)])
		[client hostWindow:owner
		    pointerExitedAt:NSPointToCGPoint([self convertPoint:[event locationInWindow] fromView:nil])];
}

- (void)sendTransform:(NSEvent *)event delta:(CGFloat)delta rotation:(BOOL)rotation
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	if (![client respondsToSelector:@selector(hostWindow:transformBy:rotation:at:phase:)])
		return;
	NSEventPhase native = [event phase];
	UIMHPointerPhase phase = (native & NSEventPhaseBegan) ? UIMHPointerPhaseDown
		: (native & NSEventPhaseEnded) ? UIMHPointerPhaseUp
		: (native & NSEventPhaseCancelled) ? UIMHPointerPhaseCancelled : UIMHPointerPhaseDragged;
	[client hostWindow:owner transformBy:delta rotation:rotation
	                at:NSPointToCGPoint([self convertPoint:[event locationInWindow] fromView:nil])
	             phase:phase];
}

- (void)magnifyWithEvent:(NSEvent *)event
{
	[self sendTransform:event delta:[event magnification] rotation:NO];
}

- (void)rotateWithEvent:(NSEvent *)event
{
	[self sendTransform:event delta:[event rotation] rotation:YES];
}

- (void)scrollWheel:(NSEvent *)event
{
	UIMHHostWindow *owner = _owner;
	id<UIMHHostWindowClient> client = [owner client];
	if (client == nil)
		return;
	UIMHScrollEvent *scroll = [[UIMHScrollEvent alloc] init];
	scroll.location = NSPointToCGPoint([self convertPoint:[event locationInWindow] fromView:nil]);
	scroll.precise = [event hasPreciseScrollingDeltas];
	CGFloat scale = scroll.precise ? 1 : pointsPerScrollLine;
	scroll.delta = CGPointMake([event scrollingDeltaX] * scale, [event scrollingDeltaY] * scale);
	scroll.phase = (UIMHScrollPhase)[event phase];
	scroll.momentumPhase = (UIMHScrollPhase)[event momentumPhase];
	scroll.modifierFlags = modifierFlagsOf([event modifierFlags]);
	scroll.timestamp = [event timestamp];
	[client hostWindow:owner scrollEvent:scroll];
}

@end

@implementation UIMHHostWindow {
	NSWindow *_window;
	UIMHHostView *_view;
	CALayer *_rootLayer;
	CGFloat _topInset;
	UIMHScrolledContent *_scrolledContent;
	NSEvent *_press;
}

- (instancetype)initWithContentSize:(CGSize)size client:(id<UIMHHostWindowClient>)client
{
	self = [super init];
	if (self == nil)
		return nil;
	_client = client;

	NSRect contentRect = NSMakeRect(0, 0, size.width, size.height);
	_window = [[UIMHContentWindow alloc] initWithContentRect:contentRect
	                                               styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
	                                                         | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
	                                                         | NSWindowStyleMaskFullSizeContentView
	                                                 backing:NSBackingStoreBuffered
	                                                   defer:NO];
	[_window setReleasedWhenClosed:NO];
	[_window setDelegate:self];
	[_window setAcceptsMouseMovedEvents:YES];
	[_window setTitle:[[NSProcessInfo processInfo] processName]];

	_rootLayer = [CALayer layer];
	[_rootLayer setGeometryFlipped:YES];
	[_rootLayer setAnchorPoint:CGPointZero];
	[_rootLayer setFrame:CGRectMake(0, 0, size.width, size.height)];

	_view = [[UIMHHostView alloc] initWithFrame:contentRect];
	_view.owner = self;
	/* A layer-hosting view: the layer is supplied before layers are enabled. */
	[_view setLayer:_rootLayer];
	[_view setWantsLayer:YES];
	[_window setContentView:_view];
	[_window makeFirstResponder:_view];
	_topInset = [self _currentTopInset];
	[_window addObserver:self forKeyPath:@"contentLayoutRect" options:0 context:layoutRectContext];
	return self;
}

- (void)dealloc
{
	[_window removeObserver:self forKeyPath:@"contentLayoutRect" context:layoutRectContext];
	[_window setDelegate:nil];
	[_window close];
}

- (CGFloat)_currentTopInset
{
	NSRect content = [_view convertRect:[_view bounds] toView:nil];
	return MAX(NSMaxY(content) - NSMaxY([_window contentLayoutRect]), 0);
}

- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	if (context != layoutRectContext) {
		[super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
		return;
	}
	CGFloat inset = [self _currentTopInset];
	if (inset == _topInset)
		return;
	_topInset = inset;
	[_client hostWindow:self didChangeTopInset:inset];
}

- (CGFloat)topInset
{
	return _topInset;
}

- (BOOL)contentIsScrolledUnderToolbar
{
	return _scrolledContent != nil;
}

- (void)setContentIsScrolledUnderToolbar:(BOOL)scrolled
{
	if (scrolled == (_scrolledContent != nil))
		return;
	if (scrolled) {
		_scrolledContent = [[UIMHScrolledContent alloc] init];
		[_scrolledContent setView:_view];
		[_window registerScrollViewSeparatorTrackingAdapter:_scrolledContent];
	} else {
		[_window unregisterScrollViewSeparatorTrackingAdapter:_scrolledContent];
		_scrolledContent = nil;
	}
}

- (void)setPress:(NSEvent *)event
{
	_press = event;
}

/* The window system follows the press that started the drag. */
- (void)performWindowDrag
{
	NSEvent *event = _press ?: [NSApp currentEvent];
	if (event != nil)
		[_window performWindowDragWithEvent:event];
}

- (NSWindow *)nativeWindow
{
	return _window;
}

- (CALayer *)rootLayer
{
	return _rootLayer;
}

- (NSString *)title
{
	return [_window title];
}

- (void)setTitle:(NSString *)title
{
	[_window setTitle:title ?: @""];
}

- (CGSize)contentSize
{
	return NSSizeToCGSize([_view bounds].size);
}

- (void)setContentSize:(CGSize)size
{
	[_window setContentSize:NSSizeFromCGSize(size)];
}

- (CGSize)minimumContentSize
{
	return NSSizeToCGSize([_window contentMinSize]);
}

- (void)setMinimumContentSize:(CGSize)size
{
	[_window setContentMinSize:NSSizeFromCGSize(size)];
}

- (CGSize)maximumContentSize
{
	return NSSizeToCGSize([_window contentMaxSize]);
}

- (void)setMaximumContentSize:(CGSize)size
{
	[_window setContentMaxSize:NSSizeFromCGSize(size)];
}

- (BOOL)isKeyWindow
{
	return [_window isKeyWindow];
}

- (BOOL)isVisible
{
	return [_window isVisible];
}

- (NSUInteger)displayIndex
{
	NSScreen *screen = [_window screen];
	NSUInteger index = screen != nil ? [[NSScreen screens] indexOfObjectIdenticalTo:screen] : NSNotFound;
	return index == NSNotFound ? 0 : index;
}

- (void)popUpMenuItems:(NSArray<UIMHMenuItem *> *)items atLocation:(CGPoint)location
{
	NSMenu *menu = UIMHCreateMenu(@"", items);
	[menu popUpMenuPositioningItem:nil atLocation:NSPointFromCGPoint(location) inView:_view];
}

- (void)setToolTip:(NSString *)toolTip
{
	[_view setToolTip:toolTip];
}

- (void)orderFront
{
	[_window orderFront:nil];
}

- (void)makeKeyAndOrderFront
{
	[_window makeKeyAndOrderFront:nil];
}

- (void)orderOut
{
	[_window orderOut:nil];
}

- (void)close
{
	[_window close];
}

- (void)hostViewDidResize:(NSSize)size
{
	[CATransaction begin];
	[CATransaction setDisableActions:YES];
	[_rootLayer setFrame:CGRectMake(0, 0, size.width, size.height)];
	[CATransaction commit];
	[_client hostWindow:self didResizeTo:NSSizeToCGSize(size)];
}

#pragma mark - NSWindowDelegate

- (void)windowDidBecomeKey:(NSNotification *)notification
{
	[_client hostWindowDidBecomeKey:self];
}

- (void)windowDidResignKey:(NSNotification *)notification
{
	[_client hostWindowDidResignKey:self];
}

- (BOOL)windowShouldClose:(NSWindow *)sender
{
	id<UIMHHostWindowClient> client = _client;
	return client == nil || [client hostWindowShouldClose:self];
}

- (void)windowWillClose:(NSNotification *)notification
{
	[_client hostWindowWillClose:self];
}

@end
