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

#import "SPRemoteView.h"
#include <math.h>
#include <string.h>

@interface NSWindow (SPRemoteToolTip)
+ (id)sharedToolTipWindow;
- (void)setToolTip:(NSString *)text;
- (void)_dismiss;
@end

static const char * const EditActions[SPREditCount] = {
    "undo:", "redo:", "cut:", "copy:", "paste:", "delete:", "selectAll:"
};
static const char * const CursorNames[SPRCursorImage] = {
    "arrowCursor", "IBeamCursor", "crosshairCursor", "openHandCursor",
    "closedHandCursor", "pointingHandCursor", "resizeLeftCursor", "resizeRightCursor",
    "resizeLeftRightCursor", "resizeUpCursor", "resizeDownCursor", "resizeUpDownCursor",
    "disappearingItemCursor", "operationNotAllowedCursor", "dragCopyCursor", "dragLinkCursor",
    "contextualMenuCursor", "IBeamCursorForVerticalLayout"
};

SEL SPREditSelector(unsigned action)
{
    return action < SPREditCount ? sel_registerName(EditActions[action]) : NULL;
}

NSRect SPRReadRect(SPRReader *r)
{
    CGFloat x = SPRReadPoint(r), y = SPRReadPoint(r);
    CGFloat width = SPRReadPoint(r), height = SPRReadPoint(r);
    return NSMakeRect(x, y, width, height);
}

void SPRWriteRect(SPRWriter *w, NSRect rect)
{
    SPRWritePoint(w, rect.origin.x);
    SPRWritePoint(w, rect.origin.y);
    SPRWritePoint(w, rect.size.width);
    SPRWritePoint(w, rect.size.height);
}

NSRange SPRReadRange(SPRReader *reader)
{
    uint32_t start = SPRReadWord(reader), length = SPRReadWord(reader);
    return NSMakeRange(start == UINT32_MAX ? (NSUInteger)NSNotFound : start, length);
}

void SPRWriteRange(SPRWriter *writer, NSRange range)
{
    if (range.location == (NSUInteger)NSNotFound || range.location >= UINT32_MAX ||
        range.length > UINT32_MAX - range.location)
        range = NSMakeRange(UINT32_MAX, 0);
    SPRWriteWord(writer, (uint32_t)range.location);
    SPRWriteWord(writer, (uint32_t)range.length);
}

NSImage *SPRReadImage(SPRReader *r)
{
    uint32_t w = SPRReadWord(r), h = SPRReadWord(r);
    const uint8_t *bytes = SPRReadBytes(r, (size_t)w * h * 4);
    if (!r->ok || w == 0 || h == 0)
        return nil;
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
        pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
        isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32];
    if (rep == nil || [rep bitmapData] == NULL) {
        [rep release];
        return nil;
    }
    memcpy([rep bitmapData], bytes, (size_t)w * h * 4);
    NSImage *image = [[[NSImage alloc] initWithSize:NSMakeSize(w, h)] autorelease];
    [image addRepresentation:rep];
    [rep release];
    return image;
}

static uint32_t EventTime(NSEvent *event)
{
    return (uint32_t)fmod(MAX(0, [event timestamp]) * 1000, 4294967296.0);
}

@implementation SPRemoteView

- (id)initWithFrame:(NSRect)frame connection:(SPRemoteConnection *)connection surface:(uint32_t)surface
{
    self = [super initWithFrame:frame];
    if (self != nil) {
        _connection = [connection retain];
        _surface = surface;
        _selected = _marked = NSMakeRange(NSNotFound, 0);
    }
    return self;
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [_connection release];
    [_pixels release];
    [_tracking release];
    [_remoteCursor release];
    [super dealloc];
}

- (void)disconnect
{
    [self showRemoteToolTip:nil];
    [_connection release];
    _connection = nil;
}

- (BOOL)takeFrame:(SPRReader)r pixels:(const void *)pixels
{
    uint32_t width = SPRReadWord(&r), height = SPRReadWord(&r);
    uint32_t x = SPRReadWord(&r), y = SPRReadWord(&r);
    uint32_t w = SPRReadWord(&r), h = SPRReadWord(&r);
    if (pixels == NULL)
        return NO;
    if (_pixelWidth != width || _pixelHeight != height) {
        if (x != 0 || y != 0 || w != width || h != height)
            return NO;
        NSMutableData *data = [[NSMutableData alloc] initWithLength:(NSUInteger)width * height * 4];
        if (data == nil)
            return NO;
        [_pixels release];
        _pixels = data;
        _pixelWidth = width;
        _pixelHeight = height;
    }
    uint8_t *destination = (uint8_t *)[_pixels mutableBytes] + ((size_t)y * width + x) * 4;
    for (uint32_t row = 0; row < h; ++row)
        memcpy(destination + (size_t)row * width * 4, (const uint8_t *)pixels + (size_t)row * w * 4, w * 4);
    NSRect bounds = [self bounds];
    [self setNeedsDisplayInRect:NSMakeRect(NSMinX(bounds) + x * NSWidth(bounds) / width,
        NSMinY(bounds) + (height - y - h) * NSHeight(bounds) / height,
        w * NSWidth(bounds) / width, h * NSHeight(bounds) / height)];
    return YES;
}

- (void)drawRect:(NSRect)rect
{
    if (_pixels == nil)
        return;
    // The provider owns a snapshot, including if the graphics context keeps
    // the image beyond this drawing call.
    NSData *picture = [_pixels copy];
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef)picture);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    if (provider != NULL && space != NULL) {
        CGImageRef image = CGImageCreate(_pixelWidth, _pixelHeight, 8, 32, _pixelWidth * 4, space,
            (CGBitmapInfo)kCGImageAlphaPremultipliedLast, provider, NULL, false, kCGRenderingIntentDefault);
        if (image != NULL) {
            NSRect bounds = [self bounds];
            CGContextDrawImage([[NSGraphicsContext currentContext] graphicsPort],
                CGRectMake(NSMinX(bounds), NSMinY(bounds), NSWidth(bounds), NSHeight(bounds)), image);
            CGImageRelease(image);
        }
    }
    if (space != NULL)
        CGColorSpaceRelease(space);
    if (provider != NULL)
        CGDataProviderRelease(provider);
    [picture release];
}

- (void)sendViewport
{
    if ([self window] == nil)
        return;
    NSSize size = [self bounds].size;
    if (size.width <= 0 || size.height <= 0)
        return;
    NSWindow *window = [self window];
    CGFloat scale = [window respondsToSelector:@selector(backingScaleFactor)] ? [window backingScaleFactor] : 1;
    scale = MAX(1, MIN(scale, SPRMaxScale / 256.0));
    NSPoint origin = [window convertRectToScreen:[self convertRect:[self bounds] toView:nil]].origin;
    uint8_t buffer[24];
    SPRWriter w = SPRWrite(buffer, sizeof(buffer));
    SPRWriteWord(&w, _surface);
    SPRWritePoint(&w, size.width);
    SPRWritePoint(&w, size.height);
    SPRWritePoint(&w, scale);
    SPRWritePoint(&w, origin.x);
    SPRWritePoint(&w, origin.y);
    [_connection send:SPRViewport writer:w buffer:buffer];
}

- (void)windowChanged:(NSNotification *)note
{
    [self sendViewport];
    [self focusChanged];
}

- (void)viewDidMoveToWindow
{
    [super viewDidMoveToWindow];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center removeObserver:self];
    NSWindow *window = [self window];
    if (window != nil) {
        [center addObserver:self selector:@selector(windowChanged:) name:NSWindowDidBecomeKeyNotification object:window];
        [center addObserver:self selector:@selector(windowChanged:) name:NSWindowDidResignKeyNotification object:window];
        [center addObserver:self selector:@selector(windowChanged:) name:NSWindowDidMoveNotification object:window];
        [center addObserver:self selector:@selector(windowChanged:) name:NSWindowDidChangeBackingPropertiesNotification object:window];
        [center addObserver:self selector:@selector(windowChanged:) name:NSApplicationDidBecomeActiveNotification object:NSApp];
        [center addObserver:self selector:@selector(windowChanged:) name:NSApplicationDidResignActiveNotification object:NSApp];
    }
    [self windowChanged:nil];
}

- (void)setFrameSize:(NSSize)size
{
    [super setFrameSize:size];
    [self sendViewport];
}

- (void)updateTrackingAreas
{
    [super updateTrackingAreas];
    if (_tracking != nil) {
        [self removeTrackingArea:_tracking];
        [_tracking release];
    }
    _tracking = [[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }

- (void)setFocused:(BOOL)focused entry:(uint32_t)entry
{
    BOOL active = [NSApp isActive];
    if (_hasFocus == focused && _applicationActive == active && entry == 0)
        return;
    _hasFocus = focused;
    _applicationActive = active;
    uint32_t words[] = { _surface, focused != NO, active != NO, entry };
    [_connection send:SPRFocus words:words count:4];
}

- (BOOL)becomeFirstResponder
{
    NSWindow *window = [self window];
    NSSelectionDirection direction = [window keyViewSelectionDirection];
    [self setFocused:[window isKeyWindow] entry:direction == NSSelectingNext ? 1 :
        direction == NSSelectingPrevious ? 2 : 0];
    return YES;
}

- (BOOL)resignFirstResponder
{
    [self setFocused:NO entry:0];
    return YES;
}

- (void)focusChanged
{
    [self setFocused:[[self window] isKeyWindow] && [[self window] firstResponder] == self entry:0];
}

- (void)pointer:(NSEvent *)e kind:(uint32_t)kind
{
    NSPoint location = [self convertPoint:[e locationInWindow] fromView:nil];
    uint8_t bytes[36];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteWord(&w, _surface);
    SPRWriteWord(&w, kind);
    SPRWritePoint(&w, location.x);
    SPRWritePoint(&w, location.y);
    SPRWriteWord(&w, [e modifierFlags] & 0x00ff0000);
    SPRWriteWord(&w, EventTime(e));
    BOOL hasButton = kind != SPRMouseMove && kind != SPRMouseEnter && kind != SPRMouseExit;
    SPRWriteWord(&w, hasButton ? MIN(31, MAX(0, [e buttonNumber])) : 0);
    SPRWriteWord(&w, hasButton ? MIN(255, MAX(0, [e clickCount])) : 0);
    SPRWritePoint(&w, hasButton ? MIN(1, MAX(0, [e pressure])) : 0);
    [_connection send:SPRPointer writer:w buffer:bytes];
}

- (void)mouseDown:(NSEvent *)e
{
    [[self window] makeFirstResponder:self];
    [self pointer:e kind:SPRMouseDown];
}
- (void)mouseUp:(NSEvent *)e { [self pointer:e kind:SPRMouseUp]; }
- (void)mouseDragged:(NSEvent *)e { [self pointer:e kind:SPRMouseDrag]; }
- (void)mouseMoved:(NSEvent *)e { [self pointer:e kind:SPRMouseMove]; }
- (void)mouseEntered:(NSEvent *)e
{
    _pointerInside = YES;
    [_remoteCursor set];
    [self pointer:e kind:SPRMouseEnter];
}
- (void)mouseExited:(NSEvent *)e
{
    _pointerInside = NO;
    [[NSCursor arrowCursor] set];
    [self pointer:e kind:SPRMouseExit];
}
- (void)rightMouseDown:(NSEvent *)e { [self pointer:e kind:SPRRightDown]; }
- (void)rightMouseUp:(NSEvent *)e { [self pointer:e kind:SPRRightUp]; }
- (void)rightMouseDragged:(NSEvent *)e { [self pointer:e kind:SPRRightDrag]; }
- (void)otherMouseDown:(NSEvent *)e { [self pointer:e kind:SPROtherDown]; }
- (void)otherMouseUp:(NSEvent *)e { [self pointer:e kind:SPROtherUp]; }
- (void)otherMouseDragged:(NSEvent *)e { [self pointer:e kind:SPROtherDrag]; }

- (void)scrollWheel:(NSEvent *)e
{
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    uint8_t bytes[48];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteWord(&w, _surface);
    SPRWritePoint(&w, p.x);
    SPRWritePoint(&w, p.y);
    SPRWriteWord(&w, [e modifierFlags] & 0x00ff0000);
    SPRWriteWord(&w, EventTime(e));
    SPRWritePoint(&w, [e deltaX]);
    SPRWritePoint(&w, [e deltaY]);
    SPRWritePoint(&w, [e scrollingDeltaX]);
    SPRWritePoint(&w, [e scrollingDeltaY]);
    SPRWriteWord(&w, [e hasPreciseScrollingDeltas] != NO);
    SPRWriteWord(&w, [e phase] & 63);
    SPRWriteWord(&w, [e momentumPhase] & 63);
    [_connection send:SPRScroll writer:w buffer:bytes];
}

- (void)key:(NSEvent *)e kind:(uint32_t)kind
{
    // The focus may leave the text: until the helper says where it is, keys are sent as they are.
    if (kind == SPRKeyDown && [e keyCode] == 48)
        _selected = NSMakeRange(NSNotFound, 0);
    uint8_t bytes[2 * SPRMaxText + 32];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteWord(&w, _surface);
    SPRWriteWord(&w, kind);
    SPRWriteWord(&w, [e modifierFlags] & 0x00ff0000);
    SPRWriteWord(&w, EventTime(e));
    SPRWriteWord(&w, [e keyCode]);
    SPRWriteWord(&w, kind != SPRKeyFlags && [e isARepeat]);
    SPRWriteString(&w, kind != SPRKeyFlags ? [e characters] : nil);
    SPRWriteString(&w, kind != SPRKeyFlags ? [e charactersIgnoringModifiers] : nil);
    [_connection send:SPRKey writer:w buffer:bytes];
}

- (void)keyDown:(NSEvent *)e
{
    // AppKit has already offered command equivalents to the host's menu.
    // Ask the input context about text keys while the pane has a text client.
    if (_selected.location != (NSUInteger)NSNotFound &&
        !([e modifierFlags] & (NSCommandKeyMask | NSControlKeyMask))) {
        _interpreting = e;
        _interpreted = NO;
        [[self inputContext] handleEvent:e];
        _interpreting = nil;
        if (_interpreted)
            return;
    }
    [self key:e kind:SPRKeyDown];
}
- (void)keyUp:(NSEvent *)e { [self key:e kind:SPRKeyUp]; }
- (void)flagsChanged:(NSEvent *)e { [self key:e kind:SPRKeyFlags]; }

- (void)tabOutBackwards:(BOOL)backwards
{
    if ([[self window] firstResponder] != self)
        return;
    if (backwards)
        [[self window] selectKeyViewPrecedingView:self];
    else
        [[self window] selectKeyViewFollowingView:self];
}

- (void)setRemoteEditState:(uint32_t)state { _editState = state; }

- (BOOL)validateMenuItem:(NSMenuItem *)item
{
    for (unsigned i = 0; i < SPREditCount; ++i)
        if (sel_isEqual([item action], SPREditSelector(i)))
            return (_editState & (1U << i)) != 0;
    return YES;
}

- (void)edit:(unsigned)action
{
    const uint32_t words[] = { _surface, action };
    [_connection send:SPREdit words:words count:2];
}
- (void)undo:(id)sender { [self edit:SPRUndo]; }
- (void)redo:(id)sender { [self edit:SPRRedo]; }
- (void)cut:(id)sender { [self edit:SPRCut]; }
- (void)copy:(id)sender { [self edit:SPRCopy]; }
- (void)paste:(id)sender { [self edit:SPRPaste]; }
- (void)delete:(id)sender { [self edit:SPRDelete]; }
- (void)selectAll:(id)sender { [self edit:SPRSelectAll]; }

- (void)setRemoteTextState:(SPRReader)reader
{
    _selected = SPRReadRange(&reader);
    _marked = SPRReadRange(&reader);
    _candidate = SPRReadRect(&reader);
    [[self inputContext] invalidateCharacterCoordinates];
}

- (void)text:(id)text operation:(uint32_t)operation replacement:(NSRange)replacement selection:(NSRange)selection
{
    _interpreted = YES;
    uint8_t bytes[SPRMaxText + 28];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteWord(&w, _surface);
    SPRWriteWord(&w, operation);
    SPRWriteRange(&w, replacement);
    SPRWriteRange(&w, selection);
    NSString *string = [text isKindOfClass:[NSAttributedString class]] ? [text string] : text;
    SPRWriteString(&w, string);
    [_connection send:SPRText writer:w buffer:bytes];
}
- (void)insertText:(id)string replacementRange:(NSRange)range
{
    [self text:string operation:SPRInsertText replacement:range selection:NSMakeRange(NSNotFound, 0)];
}
- (void)setMarkedText:(id)string selectedRange:(NSRange)selection replacementRange:(NSRange)replacement
{
    [self text:string operation:SPRMarkText replacement:replacement selection:selection];
}
- (void)unmarkText
{
    NSRange missing = NSMakeRange(NSNotFound, 0);
    [self text:nil operation:SPRUnmarkText replacement:missing selection:missing];
}
- (BOOL)hasMarkedText { return _marked.location != (NSUInteger)NSNotFound; }
- (NSRange)markedRange { return _marked; }
- (NSRange)selectedRange { return _selected; }
- (NSArray *)validAttributesForMarkedText { return [NSArray array]; }
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual
{
    if (actual != NULL)
        *actual = NSMakeRange(NSNotFound, 0);
    return nil;
}
- (NSUInteger)characterIndexForPoint:(NSPoint)point { return NSNotFound; }
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual
{
    if (actual != NULL)
        *actual = _selected;
    return [[self window] convertRectToScreen:[self convertRect:_candidate toView:nil]];
}
- (void)doCommandBySelector:(SEL)selector
{
    if (_interpreting != nil && !_interpreted) {
        _interpreted = YES;
        [self key:_interpreting kind:SPRKeyDown];
    }
}

// The helper's AppKit has waited already: the tip is shown at once, at the pointer.
- (void)showRemoteToolTip:(NSString *)text
{
    BOOL show = [text length] != 0 && [[self window] isVisible];
    if (!show && !_showsToolTip)
        return;
    _showsToolTip = show;
    NSWindow *window = [NSClassFromString(@"NSToolTipWindow") sharedToolTipWindow];
    [window _dismiss];
    if (show) {
        [window setToolTip:text];
        [window orderFront:nil];
    }
}

- (void)setRemoteCursor:(SPRReader)r
{
    uint32_t kind = SPRReadWord(&r);
    CGFloat x = SPRReadPoint(&r), y = SPRReadPoint(&r);
    NSCursor *cursor = nil;
    if (kind < SPRCursorImage) {
        SEL selector = sel_registerName(CursorNames[kind]);
        if ([NSCursor respondsToSelector:selector])
            cursor = [NSCursor performSelector:selector];
    } else {
        NSImage *image = SPRReadImage(&r);
        if (image != nil)
            cursor = [[[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(x, y)] autorelease];
    }
    [cursor retain];
    [_remoteCursor release];
    _remoteCursor = cursor;
    if (_pointerInside)
        [(_remoteCursor != nil ? _remoteCursor : [NSCursor arrowCursor]) set];
}

@end
