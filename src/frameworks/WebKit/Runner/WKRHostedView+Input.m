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

// Replays the client's input in the hosted view and reports what it changes: cursor, tool tip,
// context menu and keyboard focus. Events are given to the views directly; while a nested event
// tracking loop runs (a scroller being dragged), they are posted to the queue it reads.

#import "WKRHostedView+Input.h"
#import "WKREventSynthesis.h"
#import <objc/runtime.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static char WKRInputKey;

// The per-view input state (the class's instance variables belong to WKRHostedView.m).
@interface WKRRunnerInput : NSObject <NSDraggingInfo> {
@public
    NSView *mouseTarget[3];
    NSCursor *cursor;
    NSString *toolTip;
    NSView *pointerView;
    NSPoint pointer;           // window coordinates
    NSMenu *menu;              // the context menu the client is showing
    NSMutableArray *menuItems; // item ID - 1 -> NSMenuItem
    uint32_t menuID;
    // the drop being replayed
    NSPasteboard *dragPasteboard;
    NSWindow *dragWindow;
}
@end

@implementation WKRRunnerInput
@synthesize draggingFormation = _draggingFormation;
@synthesize animatesToDestination = _animatesToDestination;
@synthesize numberOfValidItemsForDrop = _numberOfValidItemsForDrop;
- (NSSpringLoadingHighlight)springLoadingHighlight { return NSSpringLoadingHighlightNone; }
- (void)resetSpringLoading {}
// there are no dragging items to show in the runner
- (void)enumerateDraggingItemsWithOptions:(NSDraggingItemEnumerationOptions)options forView:(NSView *)view
                                  classes:(NSArray<Class> *)classes
                            searchOptions:(NSDictionary<NSPasteboardReadingOptionKey, id> *)searchOptions
                               usingBlock:(void (^)(NSDraggingItem *, NSInteger, BOOL *))block
{
    (void)options; (void)view; (void)classes; (void)searchOptions; (void)block;
}
- (NSWindow *)draggingDestinationWindow { return dragWindow; }
- (NSDragOperation)draggingSourceOperationMask { return NSDragOperationCopy | NSDragOperationLink | NSDragOperationGeneric; }
- (NSPoint)draggingLocation { return pointer; }
- (NSPoint)draggedImageLocation { return pointer; }
- (NSImage *)draggedImage { return nil; }
- (NSPasteboard *)draggingPasteboard { return dragPasteboard; }
- (id)draggingSource { return nil; }
- (NSInteger)draggingSequenceNumber { return (NSInteger)menuID; }
- (void)slideDraggedImageTo:(NSPoint)point { (void)point; }
- (NSArray *)namesOfPromisedFilesDroppedAtDestination:(NSURL *)destination { (void)destination; return nil; }
@end

static NSString *stringFromReader(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = utf8 ? [NSString stringWithUTF8String:utf8] : nil;
    free(utf8);
    return string;
}

static void writeString(WKRWriter *w, NSString *string)
{
    WKRWriteCString(w, string.UTF8String);
}

static NSRange rangeFromReader(WKRReader *r)
{
    uint32_t location = WKRReadU32(r);
    uint32_t length = WKRReadU32(r);
    return NSMakeRange(location == WKR_NOT_FOUND ? NSNotFound : location, length);
}

@implementation WKRHostedView (Input)

- (WKRRunnerInput *)_input
{
    WKRRunnerInput *input = objc_getAssociatedObject(self, &WKRInputKey);
    if (input == nil) {
        input = [[WKRRunnerInput alloc] init];
        objc_setAssociatedObject(self, &WKRInputKey, input, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return input;
}

- (void)_sendInputMessage:(uint32_t)msgID fields:(void (^)(WKRWriter *w))fields
{
    WKRChannel *channel = self.inputChannel;
    if (channel == NULL) {
        return;
    }
    WKRWriter w;
    WKRChannelBeginMessage(channel, &w, self.inputViewID, 0);
    fields(&w);
    WKRChannelSend(channel, msgID, &w, MACH_PORT_NULL, 0);
}

// The first responder of the window, inside the web view.
- (NSResponder *)_inputResponder
{
    NSView *webView = self.inputContentView;
    NSWindow *window = webView.window;
    NSResponder *responder = window.firstResponder;
    if (responder == nil || responder == window) {
        [window makeFirstResponder:webView];
        responder = window.firstResponder;
    }
    return responder;
}

// -hitTest: takes a point of the superview.
- (NSView *)_inputHitTest:(NSPoint)windowPoint
{
    NSView *webView = self.inputContentView;
    NSView *superview = webView.superview;
    return [webView hitTest:superview ? [superview convertPoint:windowPoint fromView:nil] : windowPoint];
}

- (BOOL)_deliverThroughQueue:(NSEvent *)event
{
    if (![[NSRunLoop currentRunLoop].currentMode isEqualToString:NSEventTrackingRunLoopMode]) {
        return NO;
    }
    [NSApp postEvent:event atStart:NO];
    return YES;
}

#pragma mark - Cursor and tool tip

- (void)_updatePointerState
{
    if (self.inputContentView == nil) {
        return;
    }
    WKRRunnerInput *input = [self _input];
    NSCursor *cursor = [NSCursor currentCursor] ?: [NSCursor arrowCursor];
    NSString *toolTip = nil;

    if (cursor != input->cursor) {
        static NSString *const names[] = {
            @"arrowCursor", @"IBeamCursor", @"pointingHandCursor", @"crosshairCursor", @"openHandCursor",
            @"closedHandCursor", @"resizeLeftCursor", @"resizeRightCursor", @"resizeUpCursor",
            @"resizeDownCursor", @"resizeLeftRightCursor", @"resizeUpDownCursor"
        };
        uint32_t kind = WKR_CURSOR_IMAGE;
        for (uint32_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
            if (cursor == [NSCursor performSelector:NSSelectorFromString(names[i])]) {
                kind = i;    // the order of WKR_CURSOR_*
                break;
            }
        }
        NSData *image = kind == WKR_CURSOR_IMAGE ? cursor.image.TIFFRepresentation : nil;
        if (kind == WKR_CURSOR_IMAGE && image == nil) {
            kind = WKR_CURSOR_ARROW;
        }
        input->cursor = cursor;
        NSPoint hotSpot = cursor.hotSpot;
        [self _sendInputMessage:WKR_MSG_INPUT_CURSOR fields:^(WKRWriter *w) {
            WKRWriteU32(w, kind);
            if (kind == WKR_CURSOR_IMAGE) {
                WKRWriteBytes(w, image.bytes, (uint32_t)image.length);
                WKRWriteF64(w, hotSpot.x);
                WKRWriteF64(w, hotSpot.y);
            }
        }];
    }

    // WebHTMLView owns its tool tip rectangle and answers for it (NSViewToolTipOwner).
    NSView *view = input->pointerView;
    if ([view respondsToSelector:@selector(view:stringForToolTip:point:userData:)]) {
        toolTip = [(id<NSViewToolTipOwner>)view view:view stringForToolTip:0
                                              point:[view convertPoint:input->pointer fromView:nil] userData:NULL];
    }
    if (toolTip.length == 0) {
        toolTip = nil;
    }
    if (toolTip != input->toolTip && ![toolTip isEqualToString:input->toolTip]) {
        input->toolTip = [toolTip copy];
        [self _sendInputMessage:WKR_MSG_INPUT_TOOLTIP fields:^(WKRWriter *w) {
            writeString(w, toolTip);
        }];
    }
}

- (void)_schedulePointerUpdate
{
    [self _updatePointerState];
    // WebCore may update the cursor after the event, from a timer
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(_updatePointerState) object:nil];
    [self performSelector:@selector(_updatePointerState) withObject:nil afterDelay:0.05];
}

#pragma mark - Context menu

- (void)_writeMenu:(NSMenu *)menu to:(WKRWriter *)w items:(NSMutableArray *)items
{
    [menu update];
    NSArray<NSMenuItem *> *entries = menu.itemArray;
    WKRWriteU32(w, (uint32_t)entries.count);
    for (NSMenuItem *item in entries) {
        uint32_t flags = 0;
        [items addObject:item];
        flags |= item.isSeparatorItem ? WKR_MENU_SEPARATOR : 0;
        flags |= item.isEnabled ? WKR_MENU_ENABLED : 0;
        flags |= item.state == NSControlStateValueOn ? WKR_MENU_CHECKED : 0;
        flags |= item.state == NSControlStateValueMixed ? WKR_MENU_MIXED : 0;
        WKRWriteU32(w, (uint32_t)items.count);
        WKRWriteU32(w, flags);
        writeString(w, item.title);
        if (item.submenu != nil) {
            [self _writeMenu:item.submenu to:w items:items];
        } else {
            WKRWriteU32(w, 0);
        }
    }
}

- (void)_offerContextMenuForView:(NSView *)target event:(NSEvent *)event
{
    // WebHTMLView sends the page its mousedown and contextmenu events from here; a page that
    // cancels the latter gets no menu.
    NSMenu *menu = [target menuForEvent:event];
    if (menu.numberOfItems == 0) {
        return;
    }
    WKRRunnerInput *input = [self _input];
    input->menu = menu;
    input->menuItems = [NSMutableArray array];
    uint32_t menuID = ++input->menuID;
    [self _sendInputMessage:WKR_MSG_INPUT_CONTEXT_MENU fields:^(WKRWriter *w) {
        WKRWriteU32(w, menuID);
        [self _writeMenu:menu to:w items:input->menuItems];
    }];
}

#pragma mark - Events

- (void)_handleMouse:(const WKRMouseInput *)mouse
{
    NSView *webView = self.inputContentView;
    NSWindow *window = webView.window;
    WKRRunnerInput *input = [self _input];
    NSEvent *event;
    NSView *hit;
    NSEventType type = (NSEventType)mouse->type;
    int button;
    BOOL legacy = [webView isKindOfClass:[WebView class]];

    WKRPrepareWindow(window);
    WKRSetPointerWindow(window);
    event = WKRMakeMouseEvent(window, webView, mouse);
    if (event == nil) {
        return;
    }
    input->pointer = event.locationInWindow;
    hit = [self _inputHitTest:input->pointer];
    input->pointerView = hit;
    if ([self _deliverThroughQueue:event]) {
        return;
    }

    button = (type == NSEventTypeRightMouseDown || type == NSEventTypeRightMouseUp || type == NSEventTypeRightMouseDragged) ? 1
        : (type == NSEventTypeOtherMouseDown || type == NSEventTypeOtherMouseUp || type == NSEventTypeOtherMouseDragged) ? 2 : 0;

    switch (type) {
    case NSEventTypeLeftMouseDown:
    case NSEventTypeRightMouseDown:
    case NSEventTypeOtherMouseDown:
        if (hit.acceptsFirstResponder) {
            [window makeFirstResponder:hit];
        }
        // A WKWebView takes the secondary button as any view does; the menu of a WebView is asked for here.
        if (legacy && (button == 1 || (button == 0 && (event.modifierFlags & NSEventModifierFlagControl)))) {
            input->mouseTarget[button] = button == 1 ? hit : nil;
            [self _offerContextMenuForView:hit event:event];
            break;
        }
        input->mouseTarget[button] = hit;
        if (button == 0) {
            [hit mouseDown:event];
        } else if (button == 1) {
            [hit rightMouseDown:event];
        } else {
            [hit otherMouseDown:event];
        }
        break;
    case NSEventTypeLeftMouseDragged:
        [input->mouseTarget[0] mouseDragged:event];
        break;
    case NSEventTypeRightMouseDragged:
        [input->mouseTarget[1] rightMouseDragged:event];
        break;
    case NSEventTypeOtherMouseDragged:
        [input->mouseTarget[2] otherMouseDragged:event];
        break;
    case NSEventTypeLeftMouseUp:
        [input->mouseTarget[0] mouseUp:event];
        input->mouseTarget[0] = nil;
        break;
    case NSEventTypeRightMouseUp:
        [input->mouseTarget[1] rightMouseUp:event];
        input->mouseTarget[1] = nil;
        break;
    case NSEventTypeOtherMouseUp:
        [input->mouseTarget[2] otherMouseUp:event];
        input->mouseTarget[2] = nil;
        break;
    case NSEventTypeMouseMoved:
        [hit mouseMoved:event];
        break;
    case NSEventTypeMouseEntered:
        [hit ?: webView mouseEntered:event];
        break;
    case NSEventTypeMouseExited:
        [hit ?: webView mouseExited:event];
        input->pointerView = nil;
        break;
    default:
        break;
    }
    [self _schedulePointerUpdate];
}

- (void)_handleScroll:(const WKRScrollInput *)scroll
{
    NSView *webView = self.inputContentView;
    NSWindow *window = webView.window;
    WKRPrepareWindow(window);
    WKRSetPointerWindow(window);
    NSEvent *event = WKRMakeScrollEvent(window, webView, scroll);
    if (event == nil || [self _deliverThroughQueue:event]) {
        return;
    }
    NSView *hit = [self _inputHitTest:event.locationInWindow];
    [hit ?: webView scrollWheel:event];
    [self _schedulePointerUpdate];
}

- (void)_handleKey:(const WKRKeyInput *)key
{
    NSView *webView = self.inputContentView;
    NSWindow *window = webView.window;
    WKRPrepareWindow(window);
    NSEvent *event = WKRMakeKeyEvent(window, key);
    if (event == nil || [self _deliverThroughQueue:event]) {
        return;
    }
    NSResponder *responder = [self _inputResponder];
    if (event.type == NSEventTypeFlagsChanged) {
        [responder flagsChanged:event];
    } else if (event.type == NSEventTypeKeyUp) {
        [responder keyUp:event];
    } else {
        if (!((event.modifierFlags & NSEventModifierFlagCommand) && [webView performKeyEquivalent:event])) {
            [responder keyDown:event];
        }
        // Tabbing past the last element of the page moves the focus out of the web view
        NSResponder *now = window.firstResponder;
        if (![now isKindOfClass:[NSView class]] || ![(NSView *)now isDescendantOf:webView]) {
            if ([event.charactersIgnoringModifiers isEqualToString:@"\t"]
                || [event.charactersIgnoringModifiers isEqualToString:@"\x19"]) {
                uint32_t backwards = (event.modifierFlags & NSEventModifierFlagShift) ? 1 : 0;
                [self _sendInputMessage:WKR_MSG_INPUT_FOCUS_OUT fields:^(WKRWriter *w) {
                    WKRWriteU32(w, backwards);
                }];
            }
        }
    }
}

- (void)_handleDrop:(WKRReader *)r
{
    double x = WKRReadF64(r);
    double y = WKRReadF64(r);
    (void)WKRReadU32(r);    // modifiers: NSDraggingInfo has no place for them
    uint32_t count = WKRReadU32(r);
    NSMutableArray *files = [NSMutableArray array];
    for (uint32_t i = 0; i < count && !r->failed; i++) {
        NSString *path = stringFromReader(r);
        if (path != nil) {
            [files addObject:path];
        }
    }
    NSString *URLString = stringFromReader(r);
    NSString *text = stringFromReader(r);
    if (r->failed) {
        return;
    }

    NSView *webView = self.inputContentView;
    WKRRunnerInput *input = [self _input];
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    NSMutableArray *types = [NSMutableArray array];
    if (files.count > 0) {
        [types addObject:NSFilenamesPboardType];
    }
    if (URL != nil) {
        [types addObject:NSURLPboardType];
    }
    if (text != nil) {
        [types addObject:NSStringPboardType];
    }
    NSPasteboard *pasteboard = [NSPasteboard pasteboardWithUniqueName];
    [pasteboard declareTypes:types owner:nil];
    if (files.count > 0) {
        [pasteboard setPropertyList:files forType:NSFilenamesPboardType];
    }
    [URL writeToPasteboard:pasteboard];
    if (text != nil) {
        [pasteboard setString:text forType:NSStringPboardType];
    }

    WKRPrepareWindow(webView.window);
    input->dragPasteboard = pasteboard;
    input->dragWindow = webView.window;
    input->pointer = WKRWindowPoint(webView, x, y);
    // The page's drop handlers run here; a drop it does not take is loaded, as in any WebView.
    id destination = webView;    // a WebView or a WKWebView
    if ([destination draggingEntered:input] != NSDragOperationNone && [destination draggingUpdated:input] != NSDragOperationNone
        && [destination prepareForDragOperation:input] && [destination performDragOperation:input]) {
        [destination concludeDragOperation:input];
    } else {
        [destination draggingExited:input];
    }
    input->dragPasteboard = nil;
    input->dragWindow = nil;
    [pasteboard releaseGlobally];
}

#pragma mark - Messages

- (BOOL)handleInputMessage:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    NSView *webView = self.inputContentView;

    if (webView == nil) {
        return NO;
    }
    switch (message->msgID) {
    case WKR_MSG_VIEW_STATE: {
        (void)WKRReadU32(r);    // visibility: the base class's (frame rate)
        uint32_t key = WKRReadU32(r);
        if (!r->failed) {
            WKRPrepareWindow(webView.window);
            WKRSetWindowKey(webView.window, key != 0);
        }
        return NO;              // the base class still handles the message
    }
    case WKR_MSG_INPUT_MOUSE: {
        WKRMouseInput mouse;
        if (WKRReadMouseInput(r, &mouse)) {
            [self _handleMouse:&mouse];
        }
        return YES;
    }
    case WKR_MSG_INPUT_SCROLL: {
        WKRScrollInput scroll;
        if (WKRReadScrollInput(r, &scroll)) {
            [self _handleScroll:&scroll];
        }
        return YES;
    }
    case WKR_MSG_INPUT_KEY: {
        WKRKeyInput key;
        if (WKRReadKeyInput(r, &key)) {
            [self _handleKey:&key];
            WKRKeyInputFree(&key);
        }
        return YES;
    }
    case WKR_MSG_INPUT_FOCUS: {
        uint32_t focused = WKRReadU32(r);
        if (!r->failed) {
            [webView.window makeFirstResponder:focused ? webView : nil];
        }
        return YES;
    }
    case WKR_MSG_INPUT_MARKED_TEXT: {
        NSString *string = stringFromReader(r);
        NSRange selected = rangeFromReader(r);
        NSRange replacement = rangeFromReader(r);
        NSResponder<NSTextInputClient> *client = (NSResponder<NSTextInputClient> *)[self _inputResponder];
        if (!r->failed && [client respondsToSelector:@selector(setMarkedText:selectedRange:replacementRange:)]) {
            [client setMarkedText:string ?: @"" selectedRange:selected replacementRange:replacement];
        }
        return YES;
    }
    case WKR_MSG_INPUT_INSERT_TEXT: {
        NSString *string = stringFromReader(r);
        NSRange replacement = rangeFromReader(r);
        NSResponder<NSTextInputClient> *client = (NSResponder<NSTextInputClient> *)[self _inputResponder];
        if (!r->failed && string != nil && [client respondsToSelector:@selector(insertText:replacementRange:)]) {
            [client insertText:string replacementRange:replacement];
        }
        return YES;
    }
    case WKR_MSG_INPUT_UNMARK_TEXT: {
        NSResponder<NSTextInputClient> *client = (NSResponder<NSTextInputClient> *)[self _inputResponder];
        if ([client respondsToSelector:@selector(unmarkText)]) {
            [client unmarkText];
        }
        return YES;
    }
    case WKR_MSG_INPUT_TEXT_RECT: {
        NSRange range = rangeFromReader(r);
        NSRange actual = range;
        NSRect rect = NSZeroRect;
        NSResponder<NSTextInputClient> *client = (NSResponder<NSTextInputClient> *)[self _inputResponder];
        if (!r->failed && [client respondsToSelector:@selector(firstRectForCharacterRange:actualRange:)]) {
            rect = [client firstRectForCharacterRange:range actualRange:&actual];
            rect = [webView convertRect:[webView.window convertRectFromScreen:rect] fromView:nil];
            if (!webView.isFlipped) {
                rect.origin.y = NSHeight(webView.bounds) - NSMaxY(rect);
            }
        }
        WKRWriter w;
        WKRChannelBeginReply(self.inputChannel, &w, message, r->failed ? WKR_STATUS_BAD_MESSAGE : WKR_STATUS_OK);
        WKRWriteRect(&w, rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
        WKRWriteU32(&w, actual.location == NSNotFound ? WKR_NOT_FOUND : (uint32_t)actual.location);
        WKRWriteU32(&w, (uint32_t)actual.length);
        WKRChannelSend(self.inputChannel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
        return YES;
    }
    case WKR_MSG_INPUT_COMMAND: {
        NSString *name = stringFromReader(r);
        NSArray *allowed = @[@"copy:", @"cut:", @"paste:", @"pasteAsPlainText:", @"delete:", @"selectAll:", @"undo:", @"redo:"];
        if (!r->failed && name != nil && [allowed containsObject:name]) {
            [[self _inputResponder] tryToPerform:NSSelectorFromString(name) with:nil];
        }
        return YES;
    }
    case WKR_MSG_INPUT_MENU_CHOICE: {
        uint32_t menuID = WKRReadU32(r);
        uint32_t itemID = WKRReadU32(r);
        WKRRunnerInput *input = [self _input];
        if (!r->failed && menuID == input->menuID && itemID >= 1 && itemID <= input->menuItems.count) {
            NSMenuItem *item = input->menuItems[itemID - 1];
            if (item.action != NULL) {
                [NSApp sendAction:item.action to:item.target from:item];
            }
        }
        return YES;
    }
    case WKR_MSG_INPUT_DROP:
        [self _handleDrop:r];
        return YES;
    default:
        return NO;
    }
}

@end
