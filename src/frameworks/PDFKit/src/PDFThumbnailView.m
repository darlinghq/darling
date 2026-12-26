/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <PDFKit/PDFThumbnailView.h>
#import <PDFKit/PDFView.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#include <math.h>

// The documentation gives no string value for this notification name; macOS 26.7.3 and 10.14.4 report
// the symbol name (black-box observation). Test: tests/src/pdfkit_constants.m
NSString * const PDFThumbnailViewDocumentEditedNotification = @"PDFThumbnailViewDocumentEditedNotification";

static void initThumbnailDefaults(NSSize *thumbSize, NSInteger *maxCols, NSColor **bg)
{
    *thumbSize = NSMakeSize(64.0, 64.0);
    *maxCols = 1;
    *bg = [[NSColor windowBackgroundColor] retain];
}

@implementation PDFThumbnailView

- (instancetype)initWithFrame:(NSRect)frameRect
{
    if ((self = [super initWithFrame:frameRect]))
        initThumbnailDefaults(&_thumbnailSize, &_maximumNumberOfColumns, &_backgroundColor);
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        initThumbnailDefaults(&_thumbnailSize, &_maximumNumberOfColumns, &_backgroundColor);
        if ([coder allowsKeyedCoding]) {
            if ([coder containsValueForKey:@"PDFThumbnailView.thumbnailSize"]) {
                NSSize sz = [coder decodeSizeForKey:@"PDFThumbnailView.thumbnailSize"];
                if (isfinite(sz.width) && isfinite(sz.height) && sz.width >= 0.0 && sz.height >= 0.0)
                    _thumbnailSize = sz;
            }
            if ([coder containsValueForKey:@"PDFThumbnailView.maximumNumberOfColumns"])
                _maximumNumberOfColumns = MAX((NSInteger)0, [coder decodeIntegerForKey:@"PDFThumbnailView.maximumNumberOfColumns"]);
            if ([coder containsValueForKey:@"PDFThumbnailView.allowsDragging"])
                _allowsDragging = [coder decodeBoolForKey:@"PDFThumbnailView.allowsDragging"];
            if ([coder containsValueForKey:@"PDFThumbnailView.allowsMultipleSelection"])
                _allowsMultipleSelection = [coder decodeBoolForKey:@"PDFThumbnailView.allowsMultipleSelection"];
            NSColor *bg = [coder decodeObjectForKey:@"PDFThumbnailView.backgroundColor"];
            if ([bg isKindOfClass:[NSColor class]]) {
                [bg retain];
                [_backgroundColor release];
                _backgroundColor = bg;
            }
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeSize:_thumbnailSize forKey:@"PDFThumbnailView.thumbnailSize"];
        [coder encodeInteger:_maximumNumberOfColumns forKey:@"PDFThumbnailView.maximumNumberOfColumns"];
        [coder encodeBool:_allowsDragging forKey:@"PDFThumbnailView.allowsDragging"];
        [coder encodeBool:_allowsMultipleSelection forKey:@"PDFThumbnailView.allowsMultipleSelection"];
        if (_backgroundColor != nil)
            [coder encodeObject:_backgroundColor forKey:@"PDFThumbnailView.backgroundColor"];
    }
}

- (void)dealloc
{
    objc_storeWeak(&_pdfView, nil);
    [_backgroundColor release];
    [super dealloc];
}

- (PDFView *)PDFView { return objc_loadWeak(&_pdfView); }
- (void)setPDFView:(PDFView *)pdfView { objc_storeWeak(&_pdfView, pdfView); }

- (NSColor *)backgroundColor { return _backgroundColor; }

- (void)setBackgroundColor:(NSColor *)color
{
    if (color == _backgroundColor)
        return;
    NSColor *next = [color retain];
    [_backgroundColor release];
    _backgroundColor = next;
    [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect
{
    (void)dirtyRect;
    [(_backgroundColor ?: [NSColor windowBackgroundColor]) setFill];
    NSRectFill([self bounds]);
}

- (NSArray<PDFPage *> *)selectedPages
{
    PDFPage *page = [[self PDFView] currentPage];
    return (page != nil) ? [NSArray arrayWithObject:page] : nil;
}

- (NSSize)thumbnailSize { return _thumbnailSize; }
- (void)setThumbnailSize:(NSSize)size
{
    if (!isfinite(size.width) || !isfinite(size.height) || size.width < 0.0 || size.height < 0.0)
        return;
    _thumbnailSize = size;
    [self setNeedsDisplay:YES];
}

- (NSInteger)maximumNumberOfColumns { return _maximumNumberOfColumns; }
- (void)setMaximumNumberOfColumns:(NSInteger)cols
{
    _maximumNumberOfColumns = (cols < 0) ? 0 : cols;
    [self setNeedsDisplay:YES];
}

- (BOOL)allowsDragging { return _allowsDragging; }
- (void)setAllowsDragging:(BOOL)flag { _allowsDragging = flag; }

- (BOOL)allowsMultipleSelection { return _allowsMultipleSelection; }
- (void)setAllowsMultipleSelection:(BOOL)flag { _allowsMultipleSelection = flag; }

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
