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

#import "WKREventSynthesis.h"
#import <objc/runtime.h>

static char WKRKeyStateKey;
static __weak NSWindow *gPointerWindow;
static BOOL (*gIsKeyWindow)(id, SEL);
static NSInteger (*gWindowNumberAtPoint)(id, SEL, NSPoint, NSInteger);

static BOOL isKeyWindow(id window, SEL selector)
{
    NSNumber *key = objc_getAssociatedObject(window, &WKRKeyStateKey);
    return key != nil ? [key boolValue] : gIsKeyWindow(window, selector);
}

// WebKit sets the cursor only if the window under the pointer is the web view's. The runner's
// windows are not on screen, so the window system cannot tell; the pointer is in the client.
static NSInteger windowNumberAtPoint(id self, SEL selector, NSPoint point, NSInteger below)
{
    NSWindow *window = gPointerWindow;
    return window != nil ? [window windowNumber] : gWindowNumberAtPoint(self, selector, point, below);
}

static void installOverrides(void)
{
    static BOOL installed;
    if (installed) {
        return;
    }
    installed = YES;
    gIsKeyWindow = (BOOL (*)(id, SEL))method_setImplementation(
        class_getInstanceMethod([NSWindow class], @selector(isKeyWindow)), (IMP)isKeyWindow);
    gWindowNumberAtPoint = (NSInteger (*)(id, SEL, NSPoint, NSInteger))method_setImplementation(
        class_getClassMethod([NSWindow class], @selector(windowNumberAtPoint:belowWindowWithWindowNumber:)),
        (IMP)windowNumberAtPoint);
}

void WKRPrepareWindow(NSWindow *window)
{
    installOverrides();
    // A deferred window has no number until it has a window device; cocotron's -platformWindow
    // makes the device without showing the window.
    if ([window windowNumber] <= 0 && [window respondsToSelector:NSSelectorFromString(@"platformWindow")]) {
        [window valueForKey:@"platformWindow"];
    }
}

void WKRSetWindowKey(NSWindow *window, BOOL key)
{
    NSNumber *old = objc_getAssociatedObject(window, &WKRKeyStateKey);
    if (old != nil && [old boolValue] == key) {
        return;
    }
    installOverrides();
    objc_setAssociatedObject(window, &WKRKeyStateKey, @(key), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [[NSNotificationCenter defaultCenter]
        postNotificationName:(key ? NSWindowDidBecomeKeyNotification : NSWindowDidResignKeyNotification)
                      object:window];
}

void WKRSetPointerWindow(NSWindow *window)
{
    gPointerWindow = window;
}

NSPoint WKRWindowPoint(NSView *view, double x, double y)
{
    // the view's own coordinates are bottom left unless it is flipped
    NSPoint point = NSMakePoint(x, view.isFlipped ? y : NSHeight(view.bounds) - y);
    return [view convertPoint:point toView:nil];
}

NSEvent *WKRMakeMouseEvent(NSWindow *window, NSView *view, const WKRMouseInput *input)
{
    NSPoint location = WKRWindowPoint(view, input->x, input->y);
    NSEventType type = (NSEventType)input->type;
    NSEvent *event;

    switch (type) {
    case NSEventTypeMouseEntered:
    case NSEventTypeMouseExited:
        return [NSEvent enterExitEventWithType:type location:location modifierFlags:input->modifiers
                                     timestamp:input->timestamp windowNumber:window.windowNumber context:nil
                                   eventNumber:0 trackingNumber:0 userData:NULL];
    case NSEventTypeLeftMouseDown:
    case NSEventTypeLeftMouseUp:
    case NSEventTypeLeftMouseDragged:
    case NSEventTypeRightMouseDown:
    case NSEventTypeRightMouseUp:
    case NSEventTypeRightMouseDragged:
    case NSEventTypeOtherMouseDown:
    case NSEventTypeOtherMouseUp:
    case NSEventTypeOtherMouseDragged:
    case NSEventTypeMouseMoved:
        break;
    default:
        return nil;
    }
    event = [NSEvent mouseEventWithType:type location:location modifierFlags:input->modifiers
                              timestamp:input->timestamp windowNumber:window.windowNumber context:nil
                            eventNumber:0 clickCount:input->clickCount pressure:(float)input->pressure];
    if (input->button > 2 && [event respondsToSelector:NSSelectorFromString(@"_setButtonNumber:")]) {
        [event setValue:@(input->button) forKey:@"buttonNumber"];
    }
    return event;
}

// cocotron's own constructor for a scroll event, and its private mark for precise deltas.
@interface NSEvent (WKRScroll)
+ (NSEvent *)mouseEventWithType:(NSEventType)type location:(NSPoint)location
                  modifierFlags:(NSEventModifierFlags)flags window:(NSWindow *)window
                     clickCount:(NSInteger)clickCount deltaX:(CGFloat)deltaX deltaY:(CGFloat)deltaY;
- (void)_setPreciseScrollingDeltaX:(CGFloat)deltaX deltaY:(CGFloat)deltaY phase:(NSEventPhase)phase;
@end

NSEvent *WKRMakeScrollEvent(NSWindow *window, NSView *view, const WKRScrollInput *input)
{
    NSEvent *event = [NSEvent mouseEventWithType:NSEventTypeScrollWheel
                                        location:WKRWindowPoint(view, input->x, input->y)
                                   modifierFlags:input->modifiers window:window clickCount:0
                                          deltaX:input->deltaX deltaY:input->deltaY];
    if (input->precise && [event respondsToSelector:@selector(_setPreciseScrollingDeltaX:deltaY:phase:)]) {
        [event _setPreciseScrollingDeltaX:input->scrollingDeltaX deltaY:input->scrollingDeltaY
                                    phase:(NSEventPhase)input->phase];
    }
    // the momentum phase is not carried into the event: cocotron has no way to set it
    return event;
}

NSEvent *WKRMakeKeyEvent(NSWindow *window, const WKRKeyInput *input)
{
    NSEventType type = (NSEventType)input->type;
    NSString *characters = input->characters ? [NSString stringWithUTF8String:input->characters] : nil;
    NSString *unmodified = input->charactersIgnoringModifiers
        ? [NSString stringWithUTF8String:input->charactersIgnoringModifiers] : nil;

    if (type != NSEventTypeKeyDown && type != NSEventTypeKeyUp && type != NSEventTypeFlagsChanged) {
        return nil;
    }
    return [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:input->modifiers
                           timestamp:input->timestamp windowNumber:window.windowNumber context:nil
                          characters:characters ?: @"" charactersIgnoringModifiers:unmodified ?: @""
                           isARepeat:(input->isARepeat != 0) keyCode:(unsigned short)input->keyCode];
}
