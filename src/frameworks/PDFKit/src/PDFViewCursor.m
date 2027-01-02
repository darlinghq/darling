// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The pointer over a PDFView: what is under it, and the cursor for that.
// GUESS (none of it observed on macOS): which areas go together, that only a character box counts as
// text, and which cursor each area has.
// Test: tests/src/pdfkit_view_cursor.m

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFPage.h>
#import "PDFViewInternal.h"
#import <AppKit/NSClipView.h>
#import <AppKit/NSCursor.h>
#import <AppKit/NSEvent.h>
#import <AppKit/NSScroller.h>
#import <AppKit/NSTrackingArea.h>

// Owns the tracking area in the view's place: Darling's NSTrackingArea retains its owner.
@interface DarlingPDFCursorTracker : NSObject
{
@public
    PDFView *_view; // not retained; nil once the view goes
}
@end

@implementation DarlingPDFCursorTracker

// The window has set the arrow; what is shown from now on is not this view's.
- (void)mouseExited:(NSEvent *)event
{
    (void)event;
    [_view _darlingForgetCursor];
}

- (void)mouseMoved:(NSEvent *)event
{
    [_view mouseMoved:event];
}

- (void)cursorUpdate:(NSEvent *)event
{
    [_view cursorUpdate:event];
}

@end

@implementation PDFView (DarlingCursor)

- (void)_darlingStartTracking
{
    if (_darlingState == NULL)
        return;
    DarlingPDFCursorTracker *tracker = [[DarlingPDFCursorTracker alloc] init];
    tracker->_view = self;
    _darlingState->tracking = [[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved | NSTrackingCursorUpdate | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
        owner:tracker userInfo:nil];
    [tracker release];
    [self addTrackingArea:_darlingState->tracking];
}

- (void)_darlingStopTracking
{
    if (_darlingState == NULL || _darlingState->tracking == nil)
        return;
    // not through _darlingDropCursor: leaving the window has done that
    [self _darlingForgetCursor];
    ((DarlingPDFCursorTracker *)[_darlingState->tracking owner])->_view = nil;
    [self removeTrackingArea:_darlingState->tracking];
    [_darlingState->tracking release];
    _darlingState->tracking = nil;
}

- (PDFAreaOfInterest)areaOfInterestForPoint:(NSPoint)point
{
    NSScrollView *scroll = _darlingState != NULL ? _darlingState->scrollView : nil;
    // not on the scrollers, nor outside the view
    if ([self document] == nil || [scroll superview] != self ||
        !NSPointInRect(point, [self convertRect:[[scroll contentView] frame] fromView:scroll]))
        return kPDFNoArea;
    PDFPage *page = [self pageForPoint:point nearest:NO];
    if (page == nil)
        return kPDFNoArea;
    CGPoint inPage = NSPointToCGPoint([self convertPoint:point toPage:page]);
    PDFAreaOfInterest area = kPDFPageArea;
    if ([page characterIndexAtPoint:inPage] >= 0)
        area |= kPDFTextArea;
    // GUESS: a link is an annotation area too
    PDFAnnotation *annotation = [self _darlingAnnotationAtPoint:point];
    if (annotation != nil)
        area |= kPDFAnnotationArea;
    if ([[annotation type] isEqualToString:@"Link"])
        area |= kPDFLinkArea;
    return area;
}

- (PDFAreaOfInterest)areaOfInterestForMouse:(NSEvent *)event
{
    return [self areaOfInterestForPoint:[self convertPoint:[event locationInWindow] fromView:nil]];
}

- (void)setCursorForAreaOfInterest:(PDFAreaOfInterest)area
{
    if ((area & kPDFLinkArea) != 0)
        [[NSCursor pointingHandCursor] set];
    else if ((area & kPDFTextArea) != 0)
        [[NSCursor IBeamCursor] set];
    else
        [[NSCursor arrowCursor] set];
}

// Back to the arrow, unless somebody else has set a cursor since this view did.
- (void)_darlingDropCursor
{
    if (_darlingState == NULL || _darlingState->cursor == nil)
        return;
    if ([NSCursor currentCursor] == _darlingState->cursor)
        [[NSCursor arrowCursor] set];
    [self _darlingForgetCursor];
}

- (void)_darlingForgetCursor
{
    if (_darlingState == NULL)
        return;
    [_darlingState->cursor release];
    _darlingState->cursor = nil;
}

// Sets the cursor for the area and remembers it as this view's.
- (void)_darlingSetCursorForArea:(PDFAreaOfInterest)area
{
    [self setCursorForAreaOfInterest:area];
    if (_darlingState != NULL) {
        [_darlingState->cursor release];
        _darlingState->cursor = [[NSCursor currentCursor] retain];
    }
}

// A view an application has put on or over this one keeps its own cursor. Darling tells a tracking
// area of the pointer whatever lies over it.
- (void)_darlingShowCursorFor:(NSEvent *)event
{
    // While a selection is dragged the cursor stays as it is inside the view. Leaving brings the arrow, and
    // the window asks with cursorUpdate: on the way back. The release may not have reached us.
    if (_darlingState != NULL && _darlingState->dragging && [self _darlingDragButtonIsDown]) {
        if ([event type] == NSCursorUpdate)
            [self _darlingSetCursorForArea:kPDFPageArea | kPDFTextArea];
        return;
    }
    // from the top of the window, where a toolbar may lie over this view; without a window, this view
    NSView *top = self;
    while ([top superview] != nil)
        top = [top superview];
    NSPoint point = [event locationInWindow];
    NSView *hit = [top hitTest:point];
    if (hit != nil && hit != self && !([hit isKindOfClass:[NSScroller class]] && [hit isDescendantOf:self]))
    {
        [self _darlingDropCursor];
        return;
    }
    [self _darlingSetCursorForArea:[self areaOfInterestForMouse:event]];
}

// A hidden view, or one below a hidden view, is told of the pointer no more.
- (void)viewDidHide
{
    [super viewDidHide];
    [self _darlingDropCursor];
}

- (void)mouseMoved:(NSEvent *)event
{
    [super mouseMoved:event];
    [self _darlingShowCursorFor:event];
}

- (void)cursorUpdate:(NSEvent *)event
{
    [self _darlingShowCursorFor:event];
}

@end
