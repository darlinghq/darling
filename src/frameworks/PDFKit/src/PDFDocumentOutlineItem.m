// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Which item of the table of contents a selection falls in.
// Test: tests/src/pdfkit_outline_item.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFSelection.h>
#import <PDFKit/PDFDestination.h>
#import <PDFKit/PDFOutline.h>
#import "PDFPageInternal.h"

@implementation PDFDocument (OutlineItem)

// As macOS 26 does it: among the children of an item, the last before the first one on a page after
// the selection's, then the same among its children. The place on a page does not count, and the
// root is the answer when no child of it qualifies.
- (PDFOutline *)outlineItemForSelection:(PDFSelection *)selection
{
    PDFPage *page = [[selection pages] firstObject];
    if (page == nil)
        return nil;
    NSUInteger selected = [page _pageIndex];
    PDFOutline *item = [self outlineRoot], *chosen = item;
    while (chosen != nil) {
        item = chosen;
        chosen = nil;
        for (NSUInteger i = 0; i < [item numberOfChildren]; i++) {
            PDFOutline *child = [item childAtIndex:i];
            // of the destination's own document, whichever that is
            PDFPage *target = [[child destination] page];
            // not indexForPage:, which searches the pages one by one
            NSUInteger index = target != nil ? [target _pageIndex] : NSNotFound;
            if (index == NSNotFound)
                continue;
            if (index > selected)
                break;
            chosen = child;
        }
    }
    return item;
}

@end
