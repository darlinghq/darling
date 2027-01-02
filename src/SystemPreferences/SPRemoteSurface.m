/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#import "SPRemoteSurface.h"
#import "SPRemoteView.h"
#import <AppKit/DarlingWindowPresenter.h>
#include <fcntl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

@interface NSApplication (SPRemoteAppKit)
- (void)_setKeyWindow:(NSWindow *)window;
- (void)_setMainWindow:(NSWindow *)window;
@end

@interface NSEvent (SPRemoteAppKit)
- (void)_setButtonNumber:(NSInteger)buttonNumber;
- (void)_setDeltaX:(CGFloat)dx deltaY:(CGFloat)dy;
- (void)_setPreciseScrollingDeltaX:(CGFloat)dx deltaY:(CGFloat)dy phase:(NSEventPhase)phase;
@end

static const NSEventType PointerTypes[] = {
    NSLeftMouseDown, NSLeftMouseUp, NSLeftMouseDragged, NSMouseMoved,
    NSMouseEntered, NSMouseExited, NSRightMouseDown, NSRightMouseUp,
    NSRightMouseDragged, NSOtherMouseDown, NSOtherMouseUp, NSOtherMouseDragged
};

static NSRect CollectDamage(NSView *view, NSView *root)
{
    if (view == nil || [view isHidden])
        return NSZeroRect;
    NSRect damage = NSZeroRect;
    if ([view needsDisplay]) {
        const NSRect *rects;
        NSInteger count;
        [view getRectsBeingDrawn:&rects count:&count];
        for (NSInteger i = 0; i < count; ++i)
            damage = NSUnionRect(damage, [view convertRect:rects[i] toView:root]);
        [view setNeedsDisplay:NO];
    }
    for (NSView *child in [view subviews])
        damage = NSUnionRect(damage, CollectDamage(child, root));
    return damage;
}

static NSBitmapImageRep *NewBitmap(uint32_t width, uint32_t height)
{
    return [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
        pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
        isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width * 4 bitsPerPixel:32];
}

static int NewBacking(uint32_t capacity)
{
    // Unlink before writing any pixels. The peer can only reach the shared
    // object through the descriptor attached to Frame.
    NSString *name = [NSTemporaryDirectory() stringByAppendingPathComponent:@"pane-pixels.XXXXXX"];
    const char *path = [name fileSystemRepresentation];
    char *template = path != NULL ? strdup(path) : NULL;
    if (template == NULL)
        return -1;
    int fd = mkstemp(template);
    if (fd >= 0) {
        if (unlink(template) != 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) != 0 || ftruncate(fd, capacity) != 0) {
            close(fd);
            fd = -1;
        }
    }
    free(template);
    return fd;
}

@implementation SPRemoteSurface

- (id)initWithWindow:(NSWindow *)window connection:(SPRemoteConnection *)connection number:(uint32_t)number
{
    self = [super init];
    if (self != nil) {
        _backing = -1;
        _window = [window retain];
        _connection = [connection retain];
        _number = number;
        _scale = 1;
        _whole = YES;
    }
    return self;
}

- (void)dealloc
{
    if (_backing >= 0) {
        munmap(_mapping, _capacity);
        close(_backing);
    }
    [_window release];
    [_connection release];
    [super dealloc];
}

- (NSWindow *)window { return _window; }
- (uint32_t)number { return _number; }

- (void)refresh
{
    _whole = YES;
    [_window setViewsNeedDisplay:YES];
}

- (void)setScale:(CGFloat)scale
{
    if (scale != _scale) {
        _scale = scale;
        [self refresh];
    }
}

- (BOOL)frameTaken:(uint32_t)sequence
{
    if (sequence == 0 || sequence != _outstanding)
        return NO;
    _outstanding = 0;
    if (_whole || !NSIsEmptyRect(_pending))
        [_window setViewsNeedDisplay:YES];
    return YES;
}

- (BOOL)grow:(uint32_t)needed
{
    uint32_t capacity = _capacity > 0 ? _capacity : 4096;
    while (capacity < needed)
        capacity *= 2;
    int fd = NewBacking(capacity);
    if (fd < 0)
        return NO;
    void *mapping = mmap(NULL, capacity, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mapping == MAP_FAILED) {
        close(fd);
        return NO;
    }
    if (_backing >= 0) {
        munmap(_mapping, _capacity);
        close(_backing);
    }
    _backing = fd;
    _mapping = mapping;
    _capacity = capacity;
    return YES;
}

- (void)publish
{
    NSView *view = [_window contentView];
    NSRect bounds = [view bounds];
    if (NSIsEmptyRect(bounds))
        return;
    CGFloat scale = _scale;
    // Keep an oversized logical view usable at a lower pixel density.
    scale = MIN(scale, SPRMaxDimension / MAX(NSWidth(bounds), NSHeight(bounds)));
    scale = MIN(scale, sqrt((SPRMaxSharedBytes / 4.0 - 2 * SPRMaxDimension) /
        (NSWidth(bounds) * NSHeight(bounds))));
    uint32_t width = (uint32_t)ceil(NSWidth(bounds) * scale), height = (uint32_t)ceil(NSHeight(bounds) * scale);
    NSRect rect = _whole || width != _width || height != _height ? bounds : NSIntersectionRect(bounds, _pending);
    _whole = NO;
    _pending = NSZeroRect;
    if (NSIsEmptyRect(rect))
        return;

    uint32_t x = (uint32_t)floor((NSMinX(rect) - NSMinX(bounds)) * scale);
    CGFloat top = [view isFlipped] ? NSMinY(rect) - NSMinY(bounds) : NSMaxY(bounds) - NSMaxY(rect);
    uint32_t y = (uint32_t)floor(top * scale);
    uint32_t w = MIN(width, (uint32_t)ceil((NSMaxX(rect) - NSMinX(bounds)) * scale)) - x;
    uint32_t h = MIN(height, (uint32_t)ceil((top + NSHeight(rect)) * scale)) - y;
    if (w == 0 || h == 0)
        return;
    NSRect capture = NSMakeRect(NSMinX(bounds) + x / scale,
        [view isFlipped] ? NSMinY(bounds) + y / scale : NSMaxY(bounds) - (y + h) / scale,
        w / scale, h / scale);
    NSBitmapImageRep *rep = NewBitmap(w, h);
    uint8_t *bytes = [rep bitmapData];
    if (bytes == NULL) {
        [rep release];
        [_connection invalidate];
        return;
    }
    uint32_t needed = w * h * 4;
    memset(bytes, 0, needed);
    [rep setSize:capture.size];
    // The host's window draws the ordinary background; only another one is part of the picture.
    NSColor *background = [_window backgroundColor];
    if (background != nil && ![background isEqual:[NSColor windowBackgroundColor]]) {
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
        [background set];
        NSRectFill(NSMakeRect(0, 0, capture.size.width, capture.size.height));
        [NSGraphicsContext restoreGraphicsState];
    }
    [view cacheDisplayInRect:capture toBitmapImageRep:rep];
    BOOL replacement = needed > _capacity;
    if (replacement && ![self grow:needed]) {
        [rep release];
        [_connection invalidate];
        return;
    }
    memcpy(_mapping, bytes, needed);
    [rep release];

    uint8_t payload[36];
    SPRWriter writer = SPRWrite(payload, sizeof(payload));
    const uint32_t fields[] = { _number, width, height, x, y, w, h, replacement != NO, _capacity };
    for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i)
        SPRWriteWord(&writer, fields[i]);
    _outstanding = [_connection send:SPRFrame bytes:payload length:sizeof(payload) descriptor:replacement ? _backing : -1];
    _width = width;
    _height = height;
}

// The picture is made by drawing the views again, so this shows what a view draws from its state.
- (void)addDamage:(NSRect)rect
{
    if (_publishing)
        return;
    NSView *content = [_window contentView];
    _pending = NSUnionRect(_pending, NSIntersectionRect([content bounds], [content convertRect:rect fromView:nil]));
    [_window setViewsNeedDisplay:YES];
}

- (void)displayIfNeeded
{
    if (![_window viewsNeedDisplay] || _publishing)
        return;
    _publishing = YES;
    @try {
        [_window setViewsNeedDisplay:NO];
        [_window layoutIfNeeded];
        NSView *content = [_window contentView], *top = content;
        // Views ask the window's outermost view what is invalid, so that one has to be up to date too.
        while ([top superview] != nil)
            top = [top superview];
        _pending = NSUnionRect(_pending, CollectDamage(top, content));
        if (_outstanding == 0)
            [self publish];
    } @finally {
        _publishing = NO;
    }
}

@end

void SPRSetWindowFocus(NSWindow *window, BOOL focused)
{
    if (focused && ![window isKeyWindow]) {
        [window _keepFirstResponderWhenMadeKey];
        [window _takeKeyStatus];
    } else if (!focused && [window isKeyWindow]) {
        [NSApp _setKeyWindow:nil];
        [window resignKeyWindow];
    }
    if (focused && ![window isMainWindow]) {
        NSWindow *previous = [NSApp mainWindow];
        [NSApp _setMainWindow:window];
        [previous resignMainWindow];
        [[NSNotificationCenter defaultCenter] postNotificationName:NSWindowDidBecomeMainNotification object:window];
    } else if (!focused && [window isMainWindow]) {
        [NSApp _setMainWindow:nil];
        [window resignMainWindow];
    }
}

NSPoint SPRWindowPoint(NSWindow *window, NSPoint location)
{
    NSView *view = [window contentView];
    NSRect bounds = [view bounds];
    return [view convertPoint:NSMakePoint(NSMinX(bounds) + location.x,
        [view isFlipped] ? NSMaxY(bounds) - location.y : NSMinY(bounds) + location.y) toView:nil];
}

@interface SPRemoteScrollEvent : NSEvent {
    NSWindow *_target;
    NSPoint _location;
    NSEventModifierFlags _modifiers;
    NSTimeInterval _time;
    CGFloat _dx, _dy, _preciseX, _preciseY;
    NSEventPhase _phase, _momentum;
    BOOL _precise;
}
- (id)initWithReader:(SPRReader)reader window:(NSWindow *)window;
@end

@implementation SPRemoteScrollEvent
- (id)initWithReader:(SPRReader)r window:(NSWindow *)window
{
    self = [super init];
    if (self != nil) {
        _target = [window retain];
        CGFloat x = SPRReadPoint(&r), y = SPRReadPoint(&r);
        _location = SPRWindowPoint(window, NSMakePoint(x, y));
        _modifiers = SPRReadWord(&r);
        _time = SPRReadWord(&r) / 1000.0;
        _dx = SPRReadPoint(&r);
        _dy = SPRReadPoint(&r);
        _preciseX = SPRReadPoint(&r);
        _preciseY = SPRReadPoint(&r);
        _precise = SPRReadWord(&r) != 0;
        _phase = SPRReadWord(&r);
        _momentum = SPRReadWord(&r);
    }
    return self;
}
- (void)dealloc { [_target release]; [super dealloc]; }
- (NSEventType)type { return NSScrollWheel; }
- (NSWindow *)window { return _target; }
- (NSInteger)windowNumber { return [_target windowNumber]; }
- (NSPoint)locationInWindow { return _location; }
- (NSEventModifierFlags)modifierFlags { return _modifiers; }
- (NSTimeInterval)timestamp { return _time; }
- (CGFloat)deltaX { return _dx; }
- (CGFloat)deltaY { return _dy; }
- (CGFloat)scrollingDeltaX { return _preciseX; }
- (CGFloat)scrollingDeltaY { return _preciseY; }
- (BOOL)hasPreciseScrollingDeltas { return _precise; }
- (NSEventPhase)phase { return _phase; }
- (NSEventPhase)momentumPhase { return _momentum; }
@end

NSEvent *SPREventFromPacket(SPRType type, SPRReader r, NSWindow *window)
{
    if (type == SPRScroll)
        return [[[SPRemoteScrollEvent alloc] initWithReader:r window:window] autorelease];

    NSInteger windowNumber = [window windowNumber];
    uint32_t kind = SPRReadWord(&r);
    if (type == SPRKey) {
        NSEventType event = kind == SPRKeyFlags ? NSFlagsChanged : kind == SPRKeyUp ? NSKeyUp : NSKeyDown;
        uint32_t modifiers = SPRReadWord(&r), time = SPRReadWord(&r), code = SPRReadWord(&r);
        BOOL repeat = SPRReadWord(&r) != 0;
        NSString *chars = SPRReadString(&r), *plain = SPRReadString(&r);
        return [NSEvent keyEventWithType:event location:NSZeroPoint modifierFlags:modifiers
            timestamp:time / 1000.0 windowNumber:windowNumber context:nil
            characters:chars charactersIgnoringModifiers:plain isARepeat:repeat keyCode:code];
    }

    CGFloat x = SPRReadPoint(&r), y = SPRReadPoint(&r);
    NSPoint location = SPRWindowPoint(window, NSMakePoint(x, y));
    uint32_t modifiers = SPRReadWord(&r), time = SPRReadWord(&r), button = SPRReadWord(&r), clicks = SPRReadWord(&r);
    float pressure = SPRReadPoint(&r);
    // Entering and leaving are for the tracking areas only.
    if (kind == SPRMouseEnter || kind == SPRMouseExit)
        return nil;
    NSEvent *answer = [NSEvent mouseEventWithType:PointerTypes[kind] location:location modifierFlags:modifiers
        timestamp:time / 1000.0 windowNumber:windowNumber context:nil eventNumber:0 clickCount:clicks pressure:pressure];
    [answer _setButtonNumber:button];
    return answer;
}

static void WriteBitmap(SPRWriter *w, NSBitmapImageRep *rep)
{
    size_t width = [rep pixelsWide], height = [rep pixelsHigh];
    const uint8_t *bytes = [rep bitmapData];
    if (bytes == NULL || width == 0 || height == 0 || width > SPRMaxImageDimension || height > SPRMaxImageDimension) {
        SPRWriteWord(w, 0);
        SPRWriteWord(w, 0);
        return;
    }
    SPRWriteWord(w, (uint32_t)width);
    SPRWriteWord(w, (uint32_t)height);
    for (size_t y = 0; y < height; ++y)
        SPRWriteBytes(w, bytes + y * [rep bytesPerRow], width * 4);
}

static NSBitmapImageRep *SmallBitmap(NSSize size)
{
    if (!(size.width > 0 && size.height > 0))
        return nil;
    CGFloat scale = MIN(1, SPRMaxImageDimension / MAX(size.width, size.height));
    NSBitmapImageRep *rep = [NewBitmap(ceil(size.width * scale), ceil(size.height * scale)) autorelease];
    if ([rep bitmapData] != NULL)
        memset([rep bitmapData], 0, [rep bytesPerRow] * [rep pixelsHigh]);
    [rep setSize:size];
    return rep;
}

void SPRWriteImage(SPRWriter *w, NSImage *image)
{
    // On PowerPC a structure returned for nil is not cleared.
    NSSize size = image != nil ? [image size] : NSZeroSize;
    NSBitmapImageRep *rep = SmallBitmap(size);
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    if (context != nil) {
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:context];
        [image drawInRect:NSMakeRect(0, 0, size.width, size.height) fromRect:NSZeroRect
            operation:NSCompositeSourceOver fraction:1];
        [NSGraphicsContext restoreGraphicsState];
    }
    WriteBitmap(w, rep);
}

void SPRWriteViewImage(SPRWriter *w, NSView *view)
{
    NSRect bounds = [view bounds];
    NSBitmapImageRep *rep = SmallBitmap(bounds.size);
    [view cacheDisplayInRect:bounds toBitmapImageRep:rep];
    WriteBitmap(w, rep);
}

uint32_t SPRCursorKind(NSCursor *cursor)
{
    const char *names[] = {
        "arrowCursor", "IBeamCursor", "crosshairCursor", "openHandCursor",
        "closedHandCursor", "pointingHandCursor", "resizeLeftCursor", "resizeRightCursor",
        "resizeLeftRightCursor", "resizeUpCursor", "resizeDownCursor", "resizeUpDownCursor",
        "disappearingItemCursor", "operationNotAllowedCursor", "dragCopyCursor", "dragLinkCursor",
        "contextualMenuCursor", "IBeamCursorForVerticalLayout"
    };
    for (uint32_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        SEL selector = sel_registerName(names[i]);
        if ([NSCursor respondsToSelector:selector] && cursor == [NSCursor performSelector:selector])
            return i;
    }
    return SPRCursorImage;
}
