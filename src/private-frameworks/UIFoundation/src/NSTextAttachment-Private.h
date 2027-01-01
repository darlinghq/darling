// Copyright (C) 2026 Lubos Dolezel

#import <AppKit/NSImage.h>
#import <AppKit/NSTextAttachment.h>
#import <UIFoundation/UIFoundationGraphicsContext.h>

// The box an attachment takes in a line when its cell does not decide it: a cell that
// computes bounds is asked; otherwise, for an attachment with an image, bounds other
// than CGRectZero give the size and, relative to the baseline, the position (a zero
// width included). Without an image the bounds do not count and the cell's size does.
static inline BOOL NSTextAttachmentLayoutBounds(NSTextAttachment *attachment, id cell, NSDictionary *attributes,
                                                NSUInteger index, CGRect *bounds)
{
    if ([cell respondsToSelector: @selector(_attachmentBoundsForTextAttributes:characterIndex:)]) {
        *bounds = [cell _attachmentBoundsForTextAttributes: attributes characterIndex: index];
        return YES;
    }
    if (attachment == nil || CGRectEqualToRect([attachment bounds], CGRectZero) ||
        ([attachment image] == nil && [attachment contents] == nil))
        return NO;
    *bounds = [attachment bounds];
    return YES;
}
