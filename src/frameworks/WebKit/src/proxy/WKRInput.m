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

#import "WKRInput.h"
#import "WKRClient.h"
#import "WKRRemoteView.h"
#import "WKRInputWire.h"
#import <WebKit/WebView.h>
#import <objc/runtime.h>
#include <stdlib.h>

#define WKR_TEXT_TIMEOUT_MS 2000u
#define WKR_MENU_DEPTH_MAX 8

static char WKRInputStateKey;

// Implemented in WebView.m: the view in the runner if there is one, without creating it.
@interface WebView (WKRInputHook)
- (WKRRemoteView *)_inputRemoteView;
@end

@interface WKRRemoteView (Input)
- (uint32_t)_inputViewID;
- (NSView *)_inputHostView;
@end

@implementation WKRRemoteView (Input)
- (uint32_t)_inputViewID { return _viewID; }
- (NSView *)_inputHostView { return _hostView; }
@end

// What a proxy WebView keeps for input; an associated object, as WebView can add no instance
// variables on the fragile ABI.
@interface WKRInputState : NSObject {
@public
    WebView *view;             // not retained: it owns us
    uint32_t syncedViewID;     // the runner view that knows the focus and window state
    NSTrackingArea *tracking;
    NSCursor *cursor;
    NSString *marked;
    NSRange markedSelection;
    NSEvent *menuEvent;        // the last click that may open a context menu
    NSMenu *menu;
    uint32_t menuID;
}
- (void)sendWindowState;
- (void)sendFocus:(BOOL)focused;
- (void)menuItemChosen:(id)sender;
@end

// The channel and view ID to send to, or NO if the view has no view in a runner.
static BOOL inputTarget(WebView *view, WKRChannel **channel, uint32_t *viewID)
{
    *viewID = [[view _inputRemoteView] _inputViewID];
    *channel = *viewID ? WKRClientCurrentChannel() : NULL;
    return *channel != NULL;
}

static WKRInputState *inputState(WebView *view)
{
    WKRInputState *state = objc_getAssociatedObject(view, &WKRInputStateKey);
    if (state == nil) {
        state = [[WKRInputState alloc] init];
        state->view = view;
        [[NSNotificationCenter defaultCenter] addObserver:state selector:@selector(windowKeyChanged:)
                                                     name:NSWindowDidBecomeKeyNotification object:nil];
        [[NSNotificationCenter defaultCenter] addObserver:state selector:@selector(windowKeyChanged:)
                                                     name:NSWindowDidResignKeyNotification object:nil];
        objc_setAssociatedObject(view, &WKRInputStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [state release];
    }
    return state;
}

static void sendEmpty(WebView *view, uint32_t msgID)
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    if (inputTarget(view, &channel, &viewID)) {
        WKRChannelBeginMessage(channel, &w, viewID, 0);
        WKRChannelSend(channel, msgID, &w, MACH_PORT_NULL, 0);
    }
}

// Before anything else is sent to a new runner view it learns the focus and window state.
static BOOL beginInput(WebView *view, WKRChannel **channel, uint32_t *viewID)
{
    WKRInputState *state;
    if (!inputTarget(view, channel, viewID)) {
        return NO;
    }
    state = inputState(view);
    if (state->syncedViewID != *viewID) {
        state->syncedViewID = *viewID;
        [state sendWindowState];
        [state sendFocus:([[view window] firstResponder] == view)];
    }
    return YES;
}

static void writeString(WKRWriter *w, NSString *string)
{
    WKRWriteCString(w, string ? [string UTF8String] : NULL);
}

static void writeRange(WKRWriter *w, NSRange range)
{
    WKRWriteU32(w, range.location == NSNotFound ? WKR_NOT_FOUND : (uint32_t)range.location);
    WKRWriteU32(w, (uint32_t)range.length);
}

static NSString *stringFromReader(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = nil;
    if (utf8 != NULL) {
        string = [NSString stringWithUTF8String:utf8];
        free(utf8);
    }
    return string;
}

static NSPoint viewPoint(WebView *view, NSPoint windowPoint)
{
    // the proxy WebView is flipped: its coordinates are the protocol's
    return [view convertPoint:windowPoint fromView:nil];
}

static void sendMouse(WebView *view, NSEvent *event)
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    WKRMouseInput input;
    NSEventType type = [event type];
    NSPoint point;

    if (!beginInput(view, &channel, &viewID)) {
        return;
    }
    point = viewPoint(view, [event locationInWindow]);
    input.type = (uint32_t)type;
    input.x = point.x;
    input.y = point.y;
    input.modifiers = (uint32_t)[event modifierFlags];
    input.timestamp = [event timestamp];
    input.clickCount = 0;
    input.button = 0;
    input.pressure = 0;
    input.deltaX = 0;
    input.deltaY = 0;
    // entered and exited events have no click count, button or deltas
    if (type != NSMouseEntered && type != NSMouseExited) {
        if (type != NSMouseMoved) {
            input.clickCount = (uint32_t)[event clickCount];
            input.pressure = [event pressure];
        }
        input.button = (uint32_t)[event buttonNumber];
        input.deltaX = [event deltaX];
        input.deltaY = [event deltaY];
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteMouseInput(&w, &input);
    WKRChannelSend(channel, WKR_MSG_INPUT_MOUSE, &w, MACH_PORT_NULL, 0);
}

static void sendKey(WebView *view, NSEvent *event)
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    WKRKeyInput input;
    BOOL flags = [event type] == NSFlagsChanged;

    if (!beginInput(view, &channel, &viewID)) {
        return;
    }
    input.type = (uint32_t)[event type];
    input.modifiers = (uint32_t)[event modifierFlags];
    input.timestamp = [event timestamp];
    input.keyCode = [event keyCode];
    input.isARepeat = (!flags && [event isARepeat]) ? 1 : 0;
    input.characters = flags ? NULL : (char *)[[event characters] UTF8String];
    input.charactersIgnoringModifiers = flags ? NULL : (char *)[[event charactersIgnoringModifiers] UTF8String];
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteKeyInput(&w, &input);
    WKRChannelSend(channel, WKR_MSG_INPUT_KEY, &w, MACH_PORT_NULL, 0);
}

static void sendCommand(WebView *view, SEL command)
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    if (beginInput(view, &channel, &viewID)) {
        WKRChannelBeginMessage(channel, &w, viewID, 0);
        writeString(&w, NSStringFromSelector(command));
        WKRChannelSend(channel, WKR_MSG_INPUT_COMMAND, &w, MACH_PORT_NULL, 0);
    }
}

#pragma mark - State

@implementation WKRInputState

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [tracking release];
    [cursor release];
    [marked release];
    [menuEvent release];
    [menu release];
    [super dealloc];
}

- (void)windowKeyChanged:(NSNotification *)notification
{
    if ([notification object] == [view window]) {
        [self sendWindowState];
    }
}

- (void)sendWindowState
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    NSWindow *window = [view window];
    if (!inputTarget(view, &channel, &viewID)) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, (window != nil && ![view isHiddenOrHasHiddenAncestor]) ? 1 : 0);
    WKRWriteU32(&w, [window isKeyWindow] ? 1 : 0);
    WKRWriteU32(&w, [NSApp isActive] ? 1 : 0);
    WKRChannelSend(channel, WKR_MSG_VIEW_STATE, &w, MACH_PORT_NULL, 0);
}

- (void)sendFocus:(BOOL)focused
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    if (!inputTarget(view, &channel, &viewID)) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, focused ? 1 : 0);
    WKRChannelSend(channel, WKR_MSG_INPUT_FOCUS, &w, MACH_PORT_NULL, 0);
}

- (void)menuItemChosen:(id)sender
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    if (!inputTarget(view, &channel, &viewID)) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, menuID);
    WKRWriteU32(&w, (uint32_t)[sender tag]);
    WKRChannelSend(channel, WKR_MSG_INPUT_MENU_CHOICE, &w, MACH_PORT_NULL, 0);
}

@end

#pragma mark - WebView

@interface WebView (WKRInput) <NSTextInputClient>
- (void)_wkrShowContextMenu;
@end

#define WKR_HOSTED(view) ([(view) _inputRemoteView] != nil)

@implementation WebView (WKRInput)

// Menu tracking runs its own event loop, so it is not started from the message handler. Performed
// on the view, so that the delayed perform keeps it alive.
- (void)_wkrShowContextMenu
{
    WKRInputState *state = inputState(self);
    NSMenu *menu = [state->menu retain];
    if (menu != nil && state->menuEvent != nil && [self window] != nil) {
        [NSMenu popUpContextMenu:menu withEvent:state->menuEvent forView:self];
    }
    [menu release];
}

- (BOOL)acceptsFirstResponder
{
    return WKR_HOSTED(self) ? YES : [super acceptsFirstResponder];
}

- (BOOL)becomeFirstResponder
{
    BOOL result = [super becomeFirstResponder];
    if (result && WKR_HOSTED(self)) {
        [inputState(self) sendFocus:YES];
    }
    return result;
}

- (BOOL)resignFirstResponder
{
    BOOL result = [super resignFirstResponder];
    if (result && WKR_HOSTED(self)) {
        [inputState(self) sendFocus:NO];
    }
    return result;
}

#define WKR_MOUSE(name) \
- (void)name:(NSEvent *)event \
{ \
    if (WKR_HOSTED(self)) { \
        sendMouse(self, event); \
    } else { \
        [super name:event]; \
    } \
}

WKR_MOUSE(mouseUp)
WKR_MOUSE(mouseDragged)
WKR_MOUSE(mouseMoved)
WKR_MOUSE(mouseEntered)
WKR_MOUSE(mouseExited)
WKR_MOUSE(rightMouseUp)
WKR_MOUSE(rightMouseDragged)
WKR_MOUSE(otherMouseDown)
WKR_MOUSE(otherMouseUp)
WKR_MOUSE(otherMouseDragged)

// A click also makes the view first responder, and may bring up a context menu.
- (void)mouseDown:(NSEvent *)event
{
    if (!WKR_HOSTED(self)) {
        [super mouseDown:event];
        return;
    }
    [[self window] makeFirstResponder:self];
    if ([event modifierFlags] & NSControlKeyMask) {
        [inputState(self)->menuEvent autorelease];
        inputState(self)->menuEvent = [event retain];
    }
    sendMouse(self, event);
}

- (void)rightMouseDown:(NSEvent *)event
{
    if (!WKR_HOSTED(self)) {
        [super rightMouseDown:event];
        return;
    }
    [inputState(self)->menuEvent autorelease];
    inputState(self)->menuEvent = [event retain];
    sendMouse(self, event);
}

- (void)scrollWheel:(NSEvent *)event
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    WKRScrollInput input;
    NSPoint point;

    if (!beginInput(self, &channel, &viewID)) {
        [super scrollWheel:event];
        return;
    }
    point = viewPoint(self, [event locationInWindow]);
    input.x = point.x;
    input.y = point.y;
    input.modifiers = (uint32_t)[event modifierFlags];
    input.timestamp = [event timestamp];
    input.deltaX = [event deltaX];
    input.deltaY = [event deltaY];
    input.scrollingDeltaX = [event scrollingDeltaX];
    input.scrollingDeltaY = [event scrollingDeltaY];
    input.precise = [event hasPreciseScrollingDeltas] ? 1 : 0;
    input.phase = (uint32_t)[event phase];
    input.momentumPhase = (uint32_t)[event momentumPhase];
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteScrollInput(&w, &input);
    WKRChannelSend(channel, WKR_MSG_INPUT_SCROLL, &w, MACH_PORT_NULL, 0);
}

// The runner's view interprets the keys (key bindings, text insertion); composition by an input
// method arrives through NSTextInputClient below.
- (void)keyDown:(NSEvent *)event
{
    if (WKR_HOSTED(self)) {
        sendKey(self, event);
    } else {
        [super keyDown:event];
    }
}

- (void)keyUp:(NSEvent *)event
{
    if (WKR_HOSTED(self)) {
        sendKey(self, event);
    } else {
        [super keyUp:event];
    }
}

- (void)flagsChanged:(NSEvent *)event
{
    if (WKR_HOSTED(self)) {
        sendKey(self, event);
    } else {
        [super flagsChanged:event];
    }
}

// The editing actions of the menus, performed by the page.
- (void)copy:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)cut:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)paste:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)pasteAsPlainText:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)delete:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)selectAll:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)undo:(id)sender { (void)sender; sendCommand(self, _cmd); }
- (void)redo:(id)sender { (void)sender; sendCommand(self, _cmd); }

#pragma mark Tracking and cursor

- (void)updateTrackingAreas
{
    WKRInputState *state;
    [super updateTrackingAreas];
    if (![WKRRemoteView isAvailable]) {
        return;
    }
    state = inputState(self);
    if (state->tracking == nil) {
        state->tracking = [[NSTrackingArea alloc] initWithRect:NSZeroRect
            options:(NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
            owner:self userInfo:nil];
        [self addTrackingArea:state->tracking];
    }
}

- (void)resetCursorRects
{
    NSCursor *cursor = WKR_HOSTED(self) ? inputState(self)->cursor : nil;
    if (cursor != nil) {
        [self addCursorRect:[self visibleRect] cursor:cursor];
    } else {
        [super resetCursorRects];
    }
}

#pragma mark Text input

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    if (!beginInput(self, &channel, &viewID)) {
        return;
    }
    if ([string isKindOfClass:[NSAttributedString class]]) {
        string = [string string];
    }
    [inputState(self)->marked release];
    inputState(self)->marked = nil;
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    writeString(&w, string);
    writeRange(&w, replacementRange);
    WKRChannelSend(channel, WKR_MSG_INPUT_INSERT_TEXT, &w, MACH_PORT_NULL, 0);
}

- (void)doCommandBySelector:(SEL)selector
{
    // key bindings are interpreted by the runner from the key events
    (void)selector;
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selectedRange replacementRange:(NSRange)replacementRange
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    WKRInputState *state;
    if (!beginInput(self, &channel, &viewID)) {
        return;
    }
    if ([string isKindOfClass:[NSAttributedString class]]) {
        string = [string string];
    }
    state = inputState(self);
    [state->marked release];
    state->marked = [string length] > 0 ? [string copy] : nil;
    state->markedSelection = selectedRange;
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    writeString(&w, string);
    writeRange(&w, selectedRange);
    writeRange(&w, replacementRange);
    WKRChannelSend(channel, WKR_MSG_INPUT_MARKED_TEXT, &w, MACH_PORT_NULL, 0);
}

- (void)unmarkText
{
    if (WKR_HOSTED(self)) {
        [inputState(self)->marked release];
        inputState(self)->marked = nil;
        sendEmpty(self, WKR_MSG_INPUT_UNMARK_TEXT);
    }
}

- (BOOL)hasMarkedText
{
    return WKR_HOSTED(self) && inputState(self)->marked != nil;
}

// Positions are relative to the composition: the client does not have the page's text.
- (NSRange)markedRange
{
    return [self hasMarkedText] ? NSMakeRange(0, [inputState(self)->marked length]) : NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange
{
    return [self hasMarkedText] ? inputState(self)->markedSelection : NSMakeRange(0, 0);
}

- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
    (void)range;
    (void)actualRange;
    return nil;
}

- (NSArray *)validAttributesForMarkedText
{
    return [NSArray array];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point
{
    (void)point;
    return NSNotFound;
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
    WKRChannel *channel;
    uint32_t viewID, serial, location, length;
    WKRWriter w;
    WKRMessage reply;
    double x, y, width, height;
    NSRect rect = NSZeroRect;

    if (!beginInput(self, &channel, &viewID)) {
        return rect;
    }
    serial = WKRChannelBeginMessage(channel, &w, viewID, WKR_FLAG_WANTS_REPLY);
    writeRange(&w, range);
    if (WKRChannelSendSync(channel, WKR_MSG_INPUT_TEXT_RECT, &w, MACH_PORT_NULL, 0, serial, WKR_TEXT_TIMEOUT_MS, &reply) != 0) {
        return rect;
    }
    if (WKRReadI32(&reply.body) == WKR_STATUS_OK) {
        WKRReadRect(&reply.body, &x, &y, &width, &height);
        location = WKRReadU32(&reply.body);
        length = WKRReadU32(&reply.body);
        if (!reply.body.failed) {
            rect = [self convertRect:NSMakeRect((CGFloat)x, (CGFloat)y, (CGFloat)width, (CGFloat)height) toView:nil];
            rect.origin = [[self window] convertBaseToScreen:rect.origin];
            if (actualRange != NULL) {
                *actualRange = NSMakeRange(location == WKR_NOT_FOUND ? NSNotFound : location, length);
            }
        }
    }
    WKRMessageDispose(&reply);
    return rect;
}

#pragma mark Drag destination

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender
{
    (void)sender;
    return WKR_HOSTED(self) ? NSDragOperationCopy : NSDragOperationNone;
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender
{
    return [self draggingEntered:sender];
}

- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)sender
{
    (void)sender;
    return WKR_HOSTED(self);
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender
{
    WKRChannel *channel;
    uint32_t viewID;
    WKRWriter w;
    NSPasteboard *pasteboard = [sender draggingPasteboard];
    NSArray *files;
    NSURL *URL;
    NSPoint point;
    NSUInteger i;

    if (!beginInput(self, &channel, &viewID)) {
        return NO;
    }
    files = [pasteboard propertyListForType:NSFilenamesPboardType];
    if (![files isKindOfClass:[NSArray class]]) {
        files = nil;
    }
    URL = [NSURL URLFromPasteboard:pasteboard];
    point = viewPoint(self, [sender draggingLocation]);
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteF64(&w, point.x);
    WKRWriteF64(&w, point.y);
    WKRWriteU32(&w, (uint32_t)[[NSApp currentEvent] modifierFlags]);
    WKRWriteU32(&w, (uint32_t)[files count]);
    for (i = 0; i < [files count]; i++) {
        writeString(&w, [files objectAtIndex:i]);
    }
    writeString(&w, [URL absoluteString]);
    writeString(&w, [pasteboard stringForType:NSStringPboardType]);
    return WKRChannelSend(channel, WKR_MSG_INPUT_DROP, &w, MACH_PORT_NULL, 0) == 0;
}

@end

#pragma mark - Hooks

void WKRInputViewDidMoveToWindow(NSView *hostView)
{
    if (![WKRRemoteView isAvailable] || ![hostView isKindOfClass:[WebView class]]) {
        return;
    }
    [hostView updateTrackingAreas];
    [hostView registerForDraggedTypes:[NSArray arrayWithObjects:NSFilenamesPboardType, NSURLPboardType, NSStringPboardType, nil]];
    [inputState((WebView *)hostView) sendWindowState];
}

// A menu as WKR_MSG_INPUT_CONTEXT_MENU describes it, or nil when it is malformed.
static NSMenu *readMenu(WKRReader *r, WKRInputState *state, int depth)
{
    NSMenu *menu;
    uint32_t i, count = WKRReadU32(r);

    if (r->failed || depth > WKR_MENU_DEPTH_MAX) {
        return nil;
    }
    menu = [[[NSMenu alloc] initWithTitle:@""] autorelease];
    [menu setAutoenablesItems:NO];
    for (i = 0; i < count; i++) {
        uint32_t itemID = WKRReadU32(r);
        uint32_t flags = WKRReadU32(r);
        NSString *title = stringFromReader(r);
        NSMenu *submenu = readMenu(r, state, depth + 1);
        NSMenuItem *item;
        if (r->failed || submenu == nil) {
            return nil;
        }
        if (flags & WKR_MENU_SEPARATOR) {
            [menu addItem:[NSMenuItem separatorItem]];
            continue;
        }
        item = [[[NSMenuItem alloc] initWithTitle:(title ? title : @"") action:@selector(menuItemChosen:)
                                    keyEquivalent:@""] autorelease];
        [item setTarget:state];
        [item setTag:(NSInteger)itemID];
        [item setEnabled:(flags & WKR_MENU_ENABLED) != 0];
        [item setState:(flags & WKR_MENU_CHECKED) ? NSOnState : ((flags & WKR_MENU_MIXED) ? NSMixedState : NSOffState)];
        if ([submenu numberOfItems] > 0) {
            [item setSubmenu:submenu];
        }
        [menu addItem:item];
    }
    return menu;
}

static NSCursor *readCursor(WKRReader *r)
{
    uint32_t kind = WKRReadU32(r);
    const uint8_t *bytes;
    uint32_t length = 0;
    double x, y;
    NSImage *image;
    NSCursor *cursor = nil;

    switch (kind) {
    case WKR_CURSOR_IBEAM: return [NSCursor IBeamCursor];
    case WKR_CURSOR_POINTING_HAND: return [NSCursor pointingHandCursor];
    case WKR_CURSOR_CROSSHAIR: return [NSCursor crosshairCursor];
    case WKR_CURSOR_OPEN_HAND: return [NSCursor openHandCursor];
    case WKR_CURSOR_CLOSED_HAND: return [NSCursor closedHandCursor];
    case WKR_CURSOR_RESIZE_LEFT: return [NSCursor resizeLeftCursor];
    case WKR_CURSOR_RESIZE_RIGHT: return [NSCursor resizeRightCursor];
    case WKR_CURSOR_RESIZE_UP: return [NSCursor resizeUpCursor];
    case WKR_CURSOR_RESIZE_DOWN: return [NSCursor resizeDownCursor];
    case WKR_CURSOR_RESIZE_LEFT_RIGHT: return [NSCursor resizeLeftRightCursor];
    case WKR_CURSOR_RESIZE_UP_DOWN: return [NSCursor resizeUpDownCursor];
    case WKR_CURSOR_IMAGE:
        bytes = WKRReadBytes(r, &length, NULL);
        x = WKRReadF64(r);
        y = WKRReadF64(r);
        if (!r->failed && bytes != NULL) {
            image = [[NSImage alloc] initWithData:[NSData dataWithBytes:bytes length:length]];
            if (image != nil) {
                cursor = [[[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint((CGFloat)x, (CGFloat)y)] autorelease];
                [image release];
            }
        }
        return cursor ? cursor : [NSCursor arrowCursor];
    default:
        return [NSCursor arrowCursor];
    }
}

BOOL WKRInputHandleMessage(WKRRemoteView *remote, WKRMessage *message)
{
    WebView *view = (WebView *)[remote _inputHostView];
    WKRReader *r = &message->body;
    WKRInputState *state;
    WKRChannel *channel;
    uint32_t viewID;

    // other hosts of a remote view (HIWebView, WKWebView) are not handled here
    if (![view isKindOfClass:[WebView class]]) {
        return NO;
    }
    // the first message about a new runner view is when its focus and window state can be sent
    if (WKR_HOSTED(view)) {
        beginInput(view, &channel, &viewID);
    }
    if (message->msgID < WKR_MSG_INPUT_FIRST || message->msgID >= WKR_MSG_SCRIPT_FIRST) {
        return NO;
    }
    state = inputState(view);
    switch (message->msgID) {
    case WKR_MSG_INPUT_CURSOR: {
        NSCursor *cursor = readCursor(r);
        NSPoint mouse;
        if (r->failed) {
            break;
        }
        [state->cursor release];
        state->cursor = [cursor retain];
        [[view window] invalidateCursorRectsForView:view];
        mouse = viewPoint(view, [[view window] mouseLocationOutsideOfEventStream]);
        if (NSPointInRect(mouse, [view visibleRect])) {
            [cursor set];
        }
        break;
    }
    case WKR_MSG_INPUT_TOOLTIP: {
        NSString *toolTip = stringFromReader(r);
        if (!r->failed) {
            [view setToolTip:toolTip];
        }
        break;
    }
    case WKR_MSG_INPUT_CONTEXT_MENU: {
        uint32_t menuID = WKRReadU32(r);
        NSMenu *menu = readMenu(r, state, 0);
        if (menu != nil && !r->failed) {
            [state->menu release];
            state->menu = [menu retain];
            state->menuID = menuID;
            [view performSelector:@selector(_wkrShowContextMenu) withObject:nil afterDelay:0];
        }
        break;
    }
    case WKR_MSG_INPUT_FOCUS_OUT: {
        uint32_t backwards = WKRReadU32(r);
        if (!r->failed) {
            if (backwards) {
                [[view window] selectPreviousKeyView:view];
            } else {
                [[view window] selectNextKeyView:view];
            }
        }
        break;
    }
    default:
        return NO;
    }
    return YES;
}
