// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Clicking annotations, of which links take the mouse, and selecting with it: a click and drag, a
// word with two clicks, a line with three, and shift to extend. A drag held outside the view goes on
// scrolling. Each point stands for a caret beside the character nearest to it; the rectangle of two
// points would hold no character on a straight drag.
// Test: tests/src/pdfkit_view_selection.m, pdfkit_view_cursor.m, pdfkit_links.m

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFSelection.h>
#import "PDFPageInternal.h"
#import <CorePDF/PDFPageText.h>
#import "PDFSelectionInternal.h"
#import "PDFViewInternal.h"
#import <AppKit/NSClipView.h>
#import <AppKit/NSEvent.h>
#include <math.h>

// GUESS: how often a drag that rests outside the view scrolls on, each time by its distance from the view.
static const NSTimeInterval autoscrollPeriod = 0.05;

static BOOL comesBefore(DarlingPDFPosition a, DarlingPDFPosition b)
{
    return a.page != b.page ? a.page < b.page : a.caret < b.caret;
}

static BOOL samePosition(DarlingPDFPosition a, DarlingPDFPosition b)
{
    return a.page == b.page && a.caret == b.caret;
}

static BOOL hasBox(PDFPageText *text, NSUInteger index)
{
    return [[text string] characterAtIndex:index] != '\n' && !CGRectIsEmpty([text boundsAtIndex:index]);
}

static CGFloat distanceTo(CGRect box, CGPoint point)
{
    return hypot(fmax(0, fmax(CGRectGetMinX(box) - point.x, point.x - CGRectGetMaxX(box))),
                 fmax(0, fmax(CGRectGetMinY(box) - point.y, point.y - CGRectGetMaxY(box))));
}

typedef struct {
    CGRect first, last, bounds;
    NSUInteger end; // the index of its line feed, or the length of the text
} TextLine;

// The line of the text that starts at an index. NO when none of its characters has a box.
static BOOL lineAt(PDFPageText *text, NSUInteger start, TextLine *line)
{
    NSString *string = [text string];
    BOOL found = NO;
    NSUInteger i = start;
    for (; i < [string length] && [string characterAtIndex:i] != '\n'; i++) {
        if (!hasBox(text, i))
            continue;
        line->last = [text boundsAtIndex:i];
        if (!found)
            line->first = line->bounds = line->last;
        line->bounds = CGRectUnion(line->bounds, line->last);
        found = YES;
    }
    line->end = i;
    return found;
}

// The character of a line whose box is nearest to a point, of several boxes that hold it the one with
// the nearest middle. With level, only a box that is level with the point where the text runs that way.
static NSUInteger nearestInLine(PDFPageText *text, NSUInteger start, NSUInteger end, CGPoint point, BOOL level,
    BOOL upright, CGFloat *least, CGFloat *leastToMiddle)
{
    NSUInteger nearest = NSNotFound;
    for (NSUInteger i = start; i < end; i++) {
        if (!hasBox(text, i))
            continue;
        CGRect box = [text boundsAtIndex:i];
        if (level && (upright ? point.x < CGRectGetMinX(box) || point.x > CGRectGetMaxX(box)
                              : point.y < CGRectGetMinY(box) || point.y > CGRectGetMaxY(box)))
            continue;
        CGFloat away = distanceTo(box, point);
        CGFloat toMiddle = hypot(point.x - CGRectGetMidX(box), point.y - CGRectGetMidY(box));
        if (away < *least || (away == *least && toMiddle < *leastToMiddle)) {
            nearest = i;
            *least = away;
            *leastToMiddle = toMiddle;
        }
    }
    return nearest;
}

// The number of characters before the caret a point of the page stands for: beside the character box
// nearest to it, after that one when past its middle in the way its line runs. A line level with the
// point goes before a nearer one that it lies above or below of, so that a short line can be selected
// from beyond its end, but not from another column.
static NSUInteger caretAtPoint(PDFPage *page, CGPoint point)
{
    PDFPageText *text = [page _pageText];
    NSUInteger length = [[text string] length], nearest = NSNotFound;
    CGFloat least = INFINITY, toMiddle = INFINITY;
    TextLine line, other;
    for (NSUInteger start = 0; start < length; start = other.end + 1) {
        if (!lineAt(text, start, &other))
            continue;
        NSUInteger found = nearestInLine(text, start, other.end, point, NO, NO, &least, &toMiddle);
        if (found != NSNotFound) {
            nearest = found;
            line = other;
        }
    }
    if (nearest == NSNotFound)
        return 0;

    // left to right for a character alone
    CGFloat dx = CGRectGetMidX(line.last) - CGRectGetMidX(line.first);
    CGFloat dy = CGRectGetMidY(line.last) - CGRectGetMidY(line.first);
    BOOL upright = fabs(dy) > fabs(dx);
    CGRect along = line.bounds;
    least = toMiddle = INFINITY;
    for (NSUInteger start = 0; start < length; start = other.end + 1) {
        if (!lineAt(text, start, &other))
            continue;
        if (upright ? CGRectGetMinY(other.bounds) >= CGRectGetMaxY(along) ||
                          CGRectGetMaxY(other.bounds) <= CGRectGetMinY(along)
                    : CGRectGetMinX(other.bounds) >= CGRectGetMaxX(along) ||
                          CGRectGetMaxX(other.bounds) <= CGRectGetMinX(along))
            continue;
        NSUInteger found = nearestInLine(text, start, other.end, point, YES, upright, &least, &toMiddle);
        if (found != NSNotFound) {
            nearest = found;
            line = other;
        }
    }

    dx = CGRectGetMidX(line.last) - CGRectGetMidX(line.first);
    dy = CGRectGetMidY(line.last) - CGRectGetMidY(line.first);
    CGRect box = [text boundsAtIndex:nearest];
    CGFloat past = fabs(dy) > fabs(dx) ? (point.y - CGRectGetMidY(box)) * copysign(1, dy)
                                       : (point.x - CGRectGetMidX(box)) * copysign(1, dx);
    if (past <= 0)
        return nearest;
    // the characters of a ligature share one box
    do
        nearest++;
    while (nearest < line.end && CGRectEqualToRect([text boundsAtIndex:nearest], box));
    return nearest;
}

static BOOL isLink(PDFAnnotation *annotation)
{
    return [[annotation type] isEqualToString:@"Link"];
}

// In one of the quadrilaterals of a link, each taken as the upright rectangle around it. Without any, with one
// that has no area, or with a corner outside the bounds (ISO 32000-1, 12.5.6.5), the bounds count.
static BOOL linkContains(PDFAnnotation *link, CGPoint point)
{
    NSRect bounds = [link bounds];
    if (!CGRectContainsPoint(NSRectToCGRect(bounds), point))
        return NO;
    NSArray *corners = [link quadrilateralPoints]; // from the origin of the bounds
    NSUInteger count = [corners count];
    if (count == 0 || count % 4 != 0)
        return YES;
    CGPoint at = CGPointMake(point.x - NSMinX(bounds), point.y - NSMinY(bounds));
    BOOL hit = NO;
    for (NSUInteger i = 0; i < count; i += 4) {
        CGFloat minX = INFINITY, minY = INFINITY, maxX = -INFINITY, maxY = -INFINITY;
        for (NSUInteger j = 0; j < 4; j++) {
            NSPoint corner = [[corners objectAtIndex:i + j] pointValue];
            // with room for the rounding of the subtraction
            if (!(corner.x >= -0.01 && corner.x <= NSWidth(bounds) + 0.01 &&
                    corner.y >= -0.01 && corner.y <= NSHeight(bounds) + 0.01))
                return YES;
            minX = MIN(minX, corner.x), maxX = MAX(maxX, corner.x);
            minY = MIN(minY, corner.y), maxY = MAX(maxY, corner.y);
        }
        if (!(maxX > minX && maxY > minY))
            return YES;
        hit = hit || (at.x >= minX && at.x <= maxX && at.y >= minY && at.y <= maxY);
    }
    return hit;
}

@implementation PDFView (DarlingMouse)

- (BOOL)acceptsFirstResponder
{
    return YES;
}

// The position nearest to a point of the view.
- (DarlingPDFPosition)_darlingPositionAtPoint:(NSPoint)point
{
    PDFPage *page = [self pageForPoint:point nearest:YES];
    if (page == nil)
        return (DarlingPDFPosition){0, 0};
    NSPoint inPage = [self convertPoint:point toPage:page];
    return (DarlingPDFPosition){[[self document] indexForPage:page], caretAtPoint(page, NSPointToCGPoint(inPage))};
}

// GUESS: the topmost link at a point of the view, so that a highlight over it does not hide it, else
// the topmost annotation. nil where annotations are not displayed.
- (PDFAnnotation *)_darlingAnnotationAtPoint:(NSPoint)point
{
    PDFPage *page = [self pageForPoint:point nearest:NO];
    if (page == nil || ![page displaysAnnotations])
        return nil;
    CGPoint inPage = NSPointToCGPoint([self convertPoint:point toPage:page]);
    for (PDFAnnotation *annotation in [[page annotations] reverseObjectEnumerator]) {
        if (isLink(annotation) && [annotation shouldDisplay] && linkContains(annotation, inPage))
            return annotation;
    }
    // a link that was not hit between its quadrilaterals is none here either
    PDFAnnotation *top = [page annotationAtPoint:inPage];
    return isLink(top) && !linkContains(top, inPage) ? nil : top;
}

// Tells of a click on an annotation and follows a link.
- (void)_darlingHit:(PDFAnnotation *)annotation
{
    // an observer may drop the last reference
    [[self retain] autorelease];
    NSDictionary *info = [NSDictionary dictionaryWithObject:annotation forKey:@"PDFAnnotationHit"];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center postNotificationName:PDFViewAnnotationWillHitNotification object:self userInfo:info];
    [center postNotificationName:PDFViewAnnotationHitNotification object:self userInfo:info];
    // not after an observer has shown another document
    PDFDocument *document = [self document];
    if (isLink(annotation) && document != nil && [[annotation page] document] == document)
        [self performAction:[annotation action]];
}

// Where the current selection starts and ends; NO without one in this document.
- (BOOL)_darlingSelectionStart:(DarlingPDFPosition *)start end:(DarlingPDFPosition *)end
{
    PDFPage *first = nil, *last = nil;
    NSUInteger from = 0, to = 0;
    PDFSelection *selection = [self currentSelection];
    if (![selection _getPage:&first location:&from atEnd:NO] || ![selection _getPage:&last location:&to atEnd:YES])
        return NO;
    *start = (DarlingPDFPosition){[[self document] indexForPage:first], from};
    *end = (DarlingPDFPosition){[[self document] indexForPage:last], to};
    return start->page != NSNotFound && end->page != NSNotFound;
}

// Selects from one position to the other, without line feeds and page ends at the edges.
- (void)_darlingSelectFrom:(DarlingPDFPosition)start to:(DarlingPDFPosition)end
{
    PDFDocument *document = [self document];
    while (comesBefore(start, end)) {
        NSString *string = [[document pageAtIndex:start.page] string];
        if (start.caret >= [string length])
            start = (DarlingPDFPosition){start.page + 1, 0};
        else if ([string characterAtIndex:start.caret] == '\n')
            start.caret++;
        else
            break;
    }
    while (comesBefore(start, end)) {
        if (end.caret == 0) {
            end.page--;
            end.caret = [[[document pageAtIndex:end.page] string] length];
        } else if ([[[document pageAtIndex:end.page] string] characterAtIndex:end.caret - 1] == '\n') {
            end.caret--;
        } else {
            break;
        }
    }
    _darlingState->selectedStart = start;
    _darlingState->selectedEnd = end;
    PDFSelection *selection = nil;
    if (comesBefore(start, end)) {
        // not again while the pointer stays between the same characters
        DarlingPDFPosition first, last;
        if ([self _darlingSelectionStart:&first end:&last] && samePosition(first, start) && samePosition(last, end))
            return;
        selection = [document selectionFromPage:[document pageAtIndex:start.page] atCharacterIndex:start.caret
                                         toPage:[document pageAtIndex:end.page] atCharacterIndex:end.caret - 1];
    }
    [self setCurrentSelection:selection];
}

// Selects the anchor and on to the position.
- (void)_darlingExtendTo:(DarlingPDFPosition)position
{
    struct DarlingPDFViewState *state = _darlingState;
    [self _darlingSelectFrom:comesBefore(position, state->anchorStart) ? position : state->anchorStart
                          to:comesBefore(state->anchorEnd, position) ? position : state->anchorEnd];
    state->selectedByDrag = comesBefore(state->selectedStart, state->selectedEnd);
}

- (void)mouseDown:(NSEvent *)event
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || [self document] == nil) {
        [super mouseDown:event];
        return;
    }
    [self _darlingStopAutoscroll];
    NSPoint point = [self convertPoint:[event locationInWindow] fromView:nil];
    [state->pressed release];
    state->pressed = [[self _darlingAnnotationAtPoint:point] retain];
    state->selectedByDrag = NO;
    // nothing is selected from a link
    if (isLink(state->pressed)) {
        state->dragging = NO;
        return;
    }
    DarlingPDFPosition position = [self _darlingPositionAtPoint:point];
    state->dragging = YES;
    DarlingPDFPosition start, end;
    if (([event modifierFlags] & NSShiftKeyMask) != 0) {
        if ([self _darlingSelectionStart:&start end:&end]) {
            // the anchor of the last click stays, unless the selection was set in another way since
            if (!state->anchored || !samePosition(start, state->selectedStart) ||
                !samePosition(end, state->selectedEnd)) {
                state->anchorStart = state->selectedStart = start;
                state->anchorEnd = state->selectedEnd = end;
                state->anchored = YES;
            }
            [self _darlingExtendTo:position];
            return;
        }
        // a click selects nothing, and shift with the next one selects from there
        if (state->anchored && samePosition(state->selectedStart, state->selectedEnd)) {
            [self _darlingExtendTo:position];
            return;
        }
    }
    start = end = position;
    PDFPage *page = [event clickCount] > 1 ? [self pageForPoint:point nearest:NO] : nil;
    if (page != nil) {
        CGPoint inPage = NSPointToCGPoint([self convertPoint:point toPage:page]);
        PDFSelection *unit = [event clickCount] == 2 ? [page selectionForWordAtPoint:inPage]
                                                     : [page selectionForLineAtPoint:inPage];
        if (unit != nil) {
            NSRange range = [unit rangeAtIndex:0 onPage:page];
            start.caret = range.location;
            end.caret = NSMaxRange(range);
        }
    }
    state->anchorStart = start;
    state->anchorEnd = end;
    state->anchored = YES;
    [self _darlingSelectFrom:start to:end];
}

// How far a point is outside the view.
- (NSSize)_darlingDistanceOutside:(NSPoint)point
{
    NSRect bounds = [self bounds];
    return NSMakeSize(point.x - fmin(fmax(point.x, NSMinX(bounds)), NSMaxX(bounds)),
                      point.y - fmin(fmax(point.y, NSMinY(bounds)), NSMaxY(bounds)));
}

// Scrolls by as much as the point is outside the view; NO when nothing moved.
- (BOOL)_darlingScrollTowards:(NSPoint)point
{
    NSScrollView *scroll = _darlingState->scrollView;
    NSSize outside = [self _darlingDistanceOutside:point];
    if (NSEqualSizes(outside, NSZeroSize) || [scroll superview] != self)
        return NO;
    NSClipView *clip = [scroll contentView];
    NSPoint before = [clip bounds].origin;
    CGFloat scale = [self scaleFactor];
    NSPoint origin = [clip constrainScrollPoint:
        NSMakePoint(before.x + outside.width / scale, before.y + outside.height / scale)];
    if (NSEqualPoints(origin, before))
        return NO;
    [clip setBoundsOrigin:origin];
    [scroll reflectScrolledClipView:clip];
    [self _darlingUserScrolled];
    return YES;
}

- (void)_darlingStopAutoscroll
{
    if (_darlingState == NULL)
        return;
    [_darlingState->autoscroll invalidate];
    [_darlingState->autoscroll release];
    _darlingState->autoscroll = nil;
}

// Whether the button of the drag is still down. Its release may go to a modal session opened in the
// middle of the drag, or to an override of mouseUp: that does not call super.
- (BOOL)_darlingDragButtonIsDown
{
    return ([NSEvent pressedMouseButtons] & 1) != 0;
}

// The drag goes on where it rests.
- (void)_darlingAutoscroll:(NSTimer *)timer
{
    (void)timer;
    // the timer lets go of the view when stopped, and an observer of the scroll may
    [[self retain] autorelease];
    struct DarlingPDFViewState *state = _darlingState;
    // nor in a window that was closed, which may never hear of the button
    if (!state->dragging || !state->anchored || ![self _darlingDragButtonIsDown] ||
        ([self window] != nil && ![[self window] isVisible])) {
        [self _darlingStopAutoscroll];
        return;
    }
    NSPoint point = [self convertPoint:state->draggedTo fromView:nil];
    // not after an observer of the scroll has ended the drag or shown another document
    if ([self _darlingScrollTowards:point] && state->dragging && state->anchored)
        [self _darlingExtendTo:[self _darlingPositionAtPoint:point]];
}

- (void)viewWillMoveToWindow:(NSWindow *)window
{
    // no button release follows a view that has left its window, nor does it see the pointer leave
    if (_darlingState != NULL && [self window] != nil) {
        _darlingState->dragging = NO;
        [self _darlingDropCursor];
    }
    [self _darlingStopAutoscroll];
    [super viewWillMoveToWindow:window];
}

- (void)mouseDragged:(NSEvent *)event
{
    if (_darlingState != NULL && isLink(_darlingState->pressed))
        return;
    // also not after another document was set in the middle of a drag
    if (_darlingState == NULL || !_darlingState->dragging || !_darlingState->anchored) {
        [super mouseDragged:event];
        return;
    }
    NSPoint point = [self convertPoint:[event locationInWindow] fromView:nil];
    struct DarlingPDFViewState *state = _darlingState;
    [self _darlingScrollTowards:point];
    // an observer of the scroll may have ended the drag or shown another document
    if (!state->dragging || !state->anchored)
        return;
    [self _darlingExtendTo:[self _darlingPositionAtPoint:point]];
    // and one of the selection may have taken the view away
    if (!state->dragging || !state->anchored)
        return;
    state->draggedTo = [event locationInWindow];
    if (NSEqualSizes([self _darlingDistanceOutside:point], NSZeroSize)) {
        [self _darlingStopAutoscroll];
    } else if (state->autoscroll == nil) {
        state->autoscroll = [[NSTimer timerWithTimeInterval:autoscrollPeriod target:self
            selector:@selector(_darlingAutoscroll:) userInfo:nil repeats:YES] retain];
        [[NSRunLoop currentRunLoop] addTimer:state->autoscroll forMode:NSRunLoopCommonModes];
    }
}

- (void)mouseUp:(NSEvent *)event
{
    [self _darlingStopAutoscroll];
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL) {
        [super mouseUp:event];
        return;
    }
    PDFAnnotation *pressed = [state->pressed autorelease];
    state->pressed = nil;
    if (state->dragging)
        state->dragging = NO;
    else if (!isLink(pressed))
        [super mouseUp:event];
    // a click is let go over what was pressed, and selected no text on the way
    if (pressed == nil || state->selectedByDrag)
        return;
    NSPoint point = [self convertPoint:[event locationInWindow] fromView:nil];
    if ([self _darlingAnnotationAtPoint:point] == pressed)
        [self _darlingHit:pressed];
}

@end
