/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CorePDF/CorePDF.h>
#import <CorePDF/PDFPageText.h>

// The text the page's layout has already read.
extern PDFPageText *_darlingPDFLayoutText(CGPDFLayoutRef layout);

// The ranges of a selection, as an array of CFRange.
@interface _DarlingPDFSelection : NSObject
{
@public
    NSMutableData *_ranges;
}
@end

@implementation _DarlingPDFSelection

- (instancetype)init
{
    if ((self = [super init]))
        _ranges = [[NSMutableData alloc] init];
    return self;
}

- (void)dealloc
{
    [_ranges release];
    [super dealloc];
}

@end

// QUIRK: a character is selected when the centre of its bounds is in the rectangle, and the
// ranges number the characters without the line breaks. Tier 2 (black-box), macOS 26,
// tests/src/corepdf_layout.m. Lines are taken in the order of the page's content; macOS takes
// columns one after the other.
CGPDFSelectionRef CGPDFSelectionCreateInRect(CGPDFPageRef page, CGRect rect)
{
    if (page == NULL)
        return NULL;
    _DarlingPDFSelection *selection = [[_DarlingPDFSelection alloc] init];
    rect = CGRectStandardize(rect);
    @autoreleasepool {
        PDFPageText *text = _darlingPDFLayoutText(CGPDFPageGetLayout(page));
        NSString *string = [text string];
        CFRange range = { 0, 0 };
        CFIndex index = 0;
        for (NSUInteger i = 0; i <= [string length]; i++) {
            BOOL lineEnd = i == [string length] || [string characterAtIndex:i] == '\n';
            BOOL selected = NO;
            if (!lineEnd) {
                CGRect bounds = [text boundsAtIndex:i];
                selected = CGRectContainsPoint(rect, CGPointMake(CGRectGetMidX(bounds), CGRectGetMidY(bounds)));
            }
            if (selected) {
                if (range.length == 0)
                    range.location = index;
                range.length++;
            } else if (range.length > 0) {
                [selection->_ranges appendBytes:&range length:sizeof(range)];
                range.length = 0;
            }
            if (!lineEnd)
                index++;
        }
    }
    return selection;
}

void CGPDFSelectionRelease(CGPDFSelectionRef selection)
{
    [(id)selection release];
}

CFIndex CGPDFSelectionGetNumberOfTextRanges(CGPDFSelectionRef selection)
{
    if (selection == NULL)
        return 0;
    return [((_DarlingPDFSelection *)selection)->_ranges length] / sizeof(CFRange);
}

CFRange CGPDFSelectionGetTextRange(CGPDFSelectionRef selection, CFIndex index)
{
    if (index < 0 || index >= CGPDFSelectionGetNumberOfTextRanges(selection))
        return CFRangeMake(kCFNotFound, 0);
    return ((const CFRange *)[((_DarlingPDFSelection *)selection)->_ranges bytes])[index];
}
