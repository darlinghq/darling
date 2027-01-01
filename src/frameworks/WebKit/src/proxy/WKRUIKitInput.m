/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import "WKRUIKitInput.h"
#import "WKRClient.h"
#include "WKRInputWire.h"
#import <AppKit/NSEvent.h>
#import <UIKit/UIHoverGestureRecognizer.h>
#import <UIKit/UIKey.h>
#import <UIKit/UIPress.h>
#import <UIKit/UITouch.h>
#include <math.h>

void WKRUIKitPresentFrame(UIView *host, CGImageRef image, CGFloat scale)
{
    [host _wkr_presentFrame:image scale:scale];
}

static void sendFocus(UIView *host, BOOL focused)
{
    WKRChannel *channel = WKRClientCurrentChannel();
    uint32_t viewID = [host _wkr_existingViewID];
    if (channel != NULL && viewID != 0) {
        WKRWriter writer;
        WKRChannelBeginMessage(channel, &writer, viewID, 0);
        WKRWriteU32(&writer, focused);
        WKRChannelSend(channel, WKR_MSG_INPUT_FOCUS, &writer, MACH_PORT_NULL, 0);
    }
}

static void sendMouse(UIView *host, CGPoint point, NSEventType type, uint32_t button,
    NSUInteger modifiers, NSTimeInterval timestamp, NSUInteger clickCount, CGFloat pressure)
{
    WKRChannel *channel = WKRClientCurrentChannel();
    uint32_t viewID = [host _wkr_existingViewID];
    if (channel == NULL || viewID == 0) {
        return;
    }
    WKRMouseInput input = {
        .type = (uint32_t)type, .x = point.x, .y = point.y, .button = button,
        .modifiers = (uint32_t)modifiers, .timestamp = timestamp, .clickCount = (uint32_t)clickCount,
        .pressure = pressure,
    };
    WKRWriter writer;
    WKRChannelBeginMessage(channel, &writer, viewID, 0);
    WKRWriteMouseInput(&writer, &input);
    WKRChannelSend(channel, WKR_MSG_INPUT_MOUSE, &writer, MACH_PORT_NULL, 0);
}

// Map HID keyboard usages back to the virtual key codes carried by AppKit events.
static int macKeyCode(UIKeyboardHIDUsage usage)
{
    static const int letters[] = {
        0x00, 0x0B, 0x08, 0x02, 0x0E, 0x03, 0x05, 0x04, 0x22, 0x26, 0x28, 0x25, 0x2E,
        0x2D, 0x1F, 0x23, 0x0C, 0x0F, 0x01, 0x11, 0x20, 0x09, 0x0D, 0x07, 0x10, 0x06,
    };
    static const int digits[] = { 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1A, 0x1C, 0x19, 0x1D };
    static const int functionKeys[] = { 0x7A, 0x78, 0x63, 0x76, 0x60, 0x61, 0x62, 0x64, 0x65, 0x6D, 0x67, 0x6F };
    static const int special[] = { 0x24, 0x35, 0x33, 0x30, 0x31, 0x1B, 0x18, 0x21, 0x1E, 0x2A, -1,
        0x29, 0x27, 0x32, 0x2B, 0x2F, 0x2C, 0x39 };
    static const int navigation[] = { 0x73, 0x74, 0x75, 0x77, 0x79, 0x7C, 0x7B, 0x7D, 0x7E };
    static const int modifierKeys[] = { 0x3B, 0x38, 0x3A, 0x37, 0x3E, 0x3C, 0x3D, 0x36 };
    if (usage >= 0x04 && usage <= 0x1D)
        return letters[usage - 0x04];
    if (usage >= 0x1E && usage <= 0x27)
        return digits[usage - 0x1E];
    if (usage >= 0x28 && usage <= 0x39)
        return special[usage - 0x28];
    if (usage >= 0x3A && usage <= 0x45)
        return functionKeys[usage - 0x3A];
    if (usage >= 0x4A && usage <= 0x52)
        return navigation[usage - 0x4A];
    if (usage >= 0xE0 && usage <= 0xE7)
        return modifierKeys[usage - 0xE0];
    return -1;
}

@implementation WKRUIKitPageView {
    __weak UIView *_host;
    UITouch *_activeTouch;
    uint32_t _button;
}

- (instancetype)initWithFrame:(CGRect)frame host:(UIView *)host
{
    if ((self = [super initWithFrame:frame])) {
        _host = host;
        UIHoverGestureRecognizer *hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(_hover:)];
        [self addGestureRecognizer:hover];
    }
    return self;
}

- (BOOL)canBecomeFirstResponder { return YES; }

- (BOOL)becomeFirstResponder
{
    BOOL changed = !self.isFirstResponder;
    BOOL accepted = [super becomeFirstResponder];
    if (accepted && changed)
        sendFocus(_host, YES);
    return accepted;
}

- (BOOL)resignFirstResponder
{
    BOOL changed = self.isFirstResponder;
    BOOL accepted = [super resignFirstResponder];
    if (accepted && changed)
        sendFocus(_host, NO);
    return accepted;
}

- (void)_hover:(UIHoverGestureRecognizer *)hover
{
    NSEventType type = NSEventTypeMouseMoved;
    if (hover.state == UIGestureRecognizerStateBegan)
        type = NSEventTypeMouseEntered;
    else if (hover.state == UIGestureRecognizerStateEnded || hover.state == UIGestureRecognizerStateCancelled)
        type = NSEventTypeMouseExited;
    sendMouse(_host, [hover locationInView:_host], type, 0, hover.modifierFlags,
        NSProcessInfo.processInfo.systemUptime, 0, 0);
}

- (void)_sendTouch:(UITouch *)touch event:(UIEvent *)event type:(NSEventType)type
{
    sendMouse(_host, [touch locationInView:_host], type, _button, event.modifierFlags,
        touch.timestamp, touch.tapCount, touch.force);
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    if (!_activeTouch) {
        _activeTouch = touches.anyObject;
        _button = event.buttonMask & UIEventButtonMaskSecondary ? 1 : 0;
        [self becomeFirstResponder];
        [self _sendTouch:_activeTouch event:event type:_button ? NSEventTypeRightMouseDown : NSEventTypeLeftMouseDown];
    }
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    if (_activeTouch && [touches containsObject:_activeTouch])
        [self _sendTouch:_activeTouch event:event type:_button ? NSEventTypeRightMouseDragged : NSEventTypeLeftMouseDragged];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    if (_activeTouch && [touches containsObject:_activeTouch]) {
        [self _sendTouch:_activeTouch event:event type:_button ? NSEventTypeRightMouseUp : NSEventTypeLeftMouseUp];
        _activeTouch = nil;
    }
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
    [self touchesEnded:touches withEvent:event];
}

- (BOOL)_sendPress:(UIPress *)press ending:(BOOL)ending
{
    WKRChannel *channel = WKRClientCurrentChannel();
    uint32_t viewID = [_host _wkr_existingViewID];
    UIKey *key = press.key;
    if (channel == NULL || viewID == 0 || !key) {
        return NO;
    }
    int keyCode = macKeyCode(key.keyCode);
    if (keyCode < 0) {
        return NO;
    }
    WKRKeyInput input = {
        .type = (key.keyCode >= 0xE0 && key.keyCode <= 0xE7) ? NSEventTypeFlagsChanged
            : (ending ? NSEventTypeKeyUp : NSEventTypeKeyDown),
        .modifiers = (uint32_t)key.modifierFlags, .timestamp = press.timestamp, .keyCode = (uint32_t)keyCode,
        .characters = (char *)key.characters.UTF8String,
        .charactersIgnoringModifiers = (char *)key.charactersIgnoringModifiers.UTF8String,
    };
    WKRWriter writer;
    WKRChannelBeginMessage(channel, &writer, viewID, 0);
    WKRWriteKeyInput(&writer, &input);
    WKRChannelSend(channel, WKR_MSG_INPUT_KEY, &writer, MACH_PORT_NULL, 0);
    return YES;
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    NSMutableSet *unhandled = [NSMutableSet set];
    for (UIPress *press in presses) {
        if (![self _sendPress:press ending:NO])
            [unhandled addObject:press];
    }
    if (unhandled.count)
        [super pressesBegan:unhandled withEvent:event];
}

- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    NSMutableSet *unhandled = [NSMutableSet set];
    for (UIPress *press in presses) {
        if (![self _sendPress:press ending:YES])
            [unhandled addObject:press];
    }
    if (unhandled.count)
        [super pressesEnded:unhandled withEvent:event];
}

- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    [self pressesEnded:presses withEvent:event];
}

@end

@implementation WKRUIKitScrollView {
    BOOL _applyingPageOffset;
}

- (void)applyPageContentSize:(CGSize)size offset:(CGPoint)offset
{
    _applyingPageOffset = YES;
    self.contentSize = size;
    if (!self.dragging && !self.decelerating) {
        CGRect bounds = self.bounds;
        bounds.origin = offset;
        [self setBounds:bounds];
    }
    _applyingPageOffset = NO;
}

- (void)setBounds:(CGRect)bounds
{
    CGPoint oldOffset = self.contentOffset;
    [super setBounds:bounds];
    UIView *host = self.superview;
    if (![host respondsToSelector:@selector(_wkr_existingViewID)]) {
        return;
    }
    // The image contains the viewport, so it remains at the visible origin while scrolling.
    for (UIView *view in self.subviews) {
        if ([view isKindOfClass:[WKRUIKitPageView class]]) {
            view.frame = (CGRect){self.contentOffset, self.bounds.size};
            break;
        }
    }

    WKRChannel *channel = WKRClientCurrentChannel();
    uint32_t viewID = [host _wkr_existingViewID];
    CGPoint newOffset = self.contentOffset;
    if (_applyingPageOffset || !viewID || channel == NULL || CGPointEqualToPoint(oldOffset, newOffset)) {
        return;
    }
    WKRWriter writer;
    WKRChannelBeginMessage(channel, &writer, viewID, 0);
    WKRWriteF64(&writer, newOffset.x);
    WKRWriteF64(&writer, newOffset.y);
    WKRChannelSend(channel, WKR_MSG_MODERN_SCROLL_TO, &writer, MACH_PORT_NULL, 0);
}

@end
