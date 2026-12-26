// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The scroll view a PDFView holds its document view in. Public documentation and use: -[PDFView documentView] sits in
// an NSScrollView. GUESS, all of this file, until measured on macOS: the scroll view fills the PDF view, has overlay
// scrollers that hide themselves and no insets, scales by its magnification with the document view's frame unscaled,
// centres a document smaller than itself, and keeps the top left of what is visible. The document view is not flipped.

#import "PDFViewInternal.h"
#import <AppKit/NSClipView.h>
#import <AppKit/NSScrollView.h>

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

@implementation DarlingPDFScrollView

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
        [self setScrollerStyle:NSScrollerStyleOverlay];
        [self setHasVerticalScroller:YES];
        [self setHasHorizontalScroller:YES];
        [self setAutohidesScrollers:YES];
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

- (void)darlingShowInBounds:(NSRect)bounds scale:(CGFloat)scale topLeft:(NSPoint)topLeft
{
    if (!NSEqualRects([self frame], bounds))
        [self setFrame:bounds];
    NSClipView *clip = [self contentView];
    [self setMagnification:scale];
    NSSize frame = [clip frame].size;
    NSSize visible = NSMakeSize(frame.width / scale, frame.height / scale);
    if (visible.width > 0 && visible.height > 0)
        [clip setBoundsSize:visible];
    [clip setBoundsOrigin:[clip constrainScrollPoint:NSMakePoint(topLeft.x, topLeft.y - visible.height)]];
    [self reflectScrolledClipView:clip];
}

@end
