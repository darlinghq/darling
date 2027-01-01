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
    if ([[[self _darlingAnnotationAtPoint:point] type] isEqualToString:@"Link"])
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

// A view an application has put on or over this one keeps its own cursor. Darling tells a tracking
// area of the pointer whatever lies over it.
- (void)_darlingShowCursorFor:(NSEvent *)event
{
    // from the top of the window, where a toolbar may lie over this view; without a window, this view
    NSView *top = self;
    while ([top superview] != nil)
        top = [top superview];
    NSPoint point = [event locationInWindow];
    NSView *hit = [top hitTest:point];
    if (hit != nil && hit != self && !([hit isKindOfClass:[NSScroller class]] && [hit isDescendantOf:self]))
        return;
    [self setCursorForAreaOfInterest:[self areaOfInterestForMouse:event]];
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
