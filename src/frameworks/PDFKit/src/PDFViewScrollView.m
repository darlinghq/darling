// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The scroll view a PDFView holds its document view in. As observed on macOS 26.7.3 (x86_64), values only: it is a
// direct subview that fills the PDF view, scales by its magnification with the document view's frame unscaled and not
// flipped, does not hide its scrollers itself but has one only while the document is larger than the PDF view in that
// direction, centres a document smaller than what is visible, keeps the centre of what is visible when the scale
// changes and its origin when the view's size does. macOS's scrollers took 17 points;
// their style was not printed, so the system's preferred one is used.
// Test: tests/src/pdfkit_view_mac.m

#import "PDFViewInternal.h"
#import <AppKit/NSClipView.h>
#import <AppKit/NSScrollView.h>
#import <AppKit/NSScroller.h>

@interface DarlingPDFClipView : NSClipView
@end

@implementation DarlingPDFClipView

- (NSPoint)constrainScrollPoint:(NSPoint)point
{
    point = [super constrainScrollPoint:point];
    NSRect bounds = [self bounds], document = [[self documentView] frame];
    if (document.size.width < bounds.size.width)
        point.x = NSMidX(document) - bounds.size.width * 0.5;
    if (document.size.height < bounds.size.height)
        point.y = NSMidY(document) - bounds.size.height * 0.5;
    return point;
}

@end

// Methods of Darling's NSScrollView through which the user's scrolls go.
@interface NSScrollView (DarlingUserScrolls)
- (void)_scrollWheelImmediately:(NSEvent *)event;
- (void)_motionMoveTo:(NSPoint)origin;
- (void)_verticalScroll:(NSScroller *)scroller;
- (void)_horizontalScroll:(NSScroller *)scroller;
@end

@implementation DarlingPDFScrollView

// Runs a scroll of the user's and tells the PDF view if it moved anything. The PDF view is kept alive meanwhile, as
// observers of the scroll may let go of it.
- (void)darlingScrollByUser:(void (^)(void))scroll
{
    NSView *superview = [self superview];
    PDFView *view = [superview isKindOfClass:[PDFView class]] ? (PDFView *)[[superview retain] autorelease] : nil;
    NSPoint before = [[self contentView] bounds].origin;
    scroll();
    if (!NSEqualPoints(before, [[self contentView] bounds].origin))
        [view _darlingUserScrolled];
}

// The wheel and the touchpad: a step taken at once, and one that is animated. autoscroll: is not hooked: nothing here
// calls it, and an application that does scrolls by code.
- (void)_scrollWheelImmediately:(NSEvent *)event
{
    [self darlingScrollByUser:^{ [super _scrollWheelImmediately:event]; }];
}

- (void)_motionMoveTo:(NSPoint)origin
{
    [self darlingScrollByUser:^{ [super _motionMoveTo:origin]; }];
}

// Dragging and clicking the scrollers. GUESS: like the wheel; not measured. Placing the views comes here too, which the
// PDF view tells apart.
- (void)_verticalScroll:(NSScroller *)scroller
{
    [self darlingScrollByUser:^{ [super _verticalScroll:scroller]; }];
}

- (void)_horizontalScroll:(NSScroller *)scroller
{
    [self darlingScrollByUser:^{ [super _horizontalScroll:scroller]; }];
}

- (instancetype)initWithFrame:(NSRect)frame
{
    if ((self = [super initWithFrame:frame])) {
        DarlingPDFClipView *clip = [[DarlingPDFClipView alloc] initWithFrame:[[self contentView] frame]];
        [self setContentView:clip];
        [clip release];
        [self setBorderType:NSNoBorder];
        // the PDF view draws the background
        [self setDrawsBackground:NO];
        [clip setDrawsBackground:NO];
        [clip setCopiesOnScroll:NO];
        [self setScrollerStyle:[NSScroller preferredScrollerStyle]];
        [self setAutohidesScrollers:NO];
        [self setAllowsMagnification:YES];
        // the PDF view has limits of its own
        [self setMinMagnification:0.0001];
        [self setMaxMagnification:1000000.0];
    }
    return self;
}

// A PDF view is archived without it, and makes a new one with its next document. NSScrollView cannot be encoded here.
- (void)encodeWithCoder:(NSCoder *)coder
{
    (void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    (void)coder;
    // an empty one, which the PDF view takes out again
    return [super initWithFrame:NSZeroRect];
}

- (void)darlingShowInBounds:(NSRect)bounds scale:(CGFloat)scale anchor:(NSPoint)anchor at:(NSPoint)fraction
{
    if (!NSEqualRects([self frame], bounds))
        [self setFrame:bounds];
    // By the size of the whole view, not of what the other scroller leaves. The hundredth takes up the rounding of a
    // scale that fits the document exactly.
    NSSize document = [[self documentView] frame].size;
    [self setHasHorizontalScroller:document.width * scale > bounds.size.width + 0.01];
    [self setHasVerticalScroller:document.height * scale > bounds.size.height + 0.01];
    NSClipView *clip = [self contentView];
    [self setMagnification:scale];
    NSSize frame = [clip frame].size;
    NSSize visible = NSMakeSize(frame.width / scale, frame.height / scale);
    if (visible.width > 0 && visible.height > 0)
        [clip setBoundsSize:visible];
    NSPoint origin = NSMakePoint(anchor.x - visible.width * fraction.x, anchor.y - visible.height * fraction.y);
    [clip setBoundsOrigin:[clip constrainScrollPoint:origin]];
    [self reflectScrolledClipView:clip];
}

@end
