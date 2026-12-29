/* Copyright (c) 2006-2007 Christopher J. W. Lloyd <cjwl@objc.net>

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import <AppKit/NSParagraphStyle.h>

@interface NSParagraphStyle ()
#if __OBJC2__
{
@protected
    _NSPARAGRAPHSTYLE_IVARS
}
#endif
+ (NSArray *) _defaultTabStops;
- initWithParagraphStyle: (NSParagraphStyle *) other;
@end

// The private horizontal alignment of a paragraph style (NSInteger values: 0 natural, 1 trailing,
// 2 left, 3 right, 4 center) and the public alignment (NSTextAlignment) describe the same thing and
// are kept in step, as macOS does when either is set: left, right and center alignments set the
// horizontal alignment to 2, 3 and 4, justified and natural to 0; setting the horizontal alignment
// to 2, 3 or 4 sets left, right or center alignment, and 0, 1 or another value leaves the
// alignment alone. Trailing (1) is the one value with no public alignment: it aligns to the end of
// the paragraph direction (right in a left-to-right paragraph, left in a right-to-left one).
static inline NSInteger UIFHorizontalAlignmentForAlignment(NSTextAlignment alignment) {
    switch (alignment) {
    case NSTextAlignmentLeft:
        return 2;
    case NSTextAlignmentRight:
        return 3;
    case NSTextAlignmentCenter:
        return 4;
    default:
        return 0;
    }
}

// Archives hold the x86_64 numbers (right 1, center 2) on both architectures: observed on macOS 26 for paragraph styles.
// GUESS: the same for tab stops and typed streams. The swap is its own inverse. Test: uifoundation_paragraph_style_coding.
static inline NSTextAlignment UIFArchivedAlignment(NSInteger alignment) {
#if TARGET_ABI_USES_IOS_VALUES
    if (alignment == 1 || alignment == 2)
        return (NSTextAlignment) (3 - alignment);
#endif
    return (NSTextAlignment) alignment;
}
