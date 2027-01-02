/* Copyright (c) 2007 Christopher J. W. Lloyd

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

#import "UIFoundation-ExtraIvars.h"
#import <Foundation/NSRaise.h>
#import <Foundation/NSCoder.h>
#import <AppKit/NSTextBlock.h>
#import "NSTextBlockGeometry.h"
#import <UIFoundation/UIFoundationGraphicsContext.h>
#import <AppKit/NSColor.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSNull.h>
#include <stdint.h>

static const NSTextBlockDimension textBlockDimensions[] = {
    NSTextBlockWidth, NSTextBlockMinimumWidth, NSTextBlockMaximumWidth,
    NSTextBlockHeight, NSTextBlockMinimumHeight, NSTextBlockMaximumHeight
};

static BOOL validDimension(NSTextBlockDimension dimension) {
    switch (dimension) {
    case NSTextBlockWidth:
    case NSTextBlockMinimumWidth:
    case NSTextBlockMaximumWidth:
    case NSTextBlockHeight:
    case NSTextBlockMinimumHeight:
    case NSTextBlockMaximumHeight:
        return YES;
    default:
        return NO;
    }
}

static BOOL validLayer(NSTextBlockLayer layer) {
    return layer >= NSTextBlockPadding && layer <= NSTextBlockMargin;
}

static BOOL validEdge(NSRectEdge edge) {
    return edge == NSMinXEdge || edge == NSMinYEdge || edge == NSMaxXEdge || edge == NSMaxYEdge;
}

static NSUInteger layerIndex(NSTextBlockLayer layer) {
    return (NSUInteger) (layer - NSTextBlockPadding);
}

@implementation NSTextBlock

+ (BOOL) supportsSecureCoding {
    return YES;
}

- init {
    if ((self = [super init]) != nil) {
        unsigned i, edge;
        NSInteger layer;
        UIF_EXTRA_NSTextBlock(self)->_borderColors = [[NSMutableArray alloc] initWithObjects:
                [NSNull null], [NSNull null], [NSNull null], [NSNull null], nil];
        UIF_EXTRA_NSTextBlock(self)->_verticalAlignment = NSTextBlockTopAlignment;
        UIF_EXTRA_NSTextBlock(self)->_contentWidth = 0;
        UIF_EXTRA_NSTextBlock(self)->_contentWidthValueType = NSTextBlockAbsoluteValueType;
        for (i = 0; i < sizeof(textBlockDimensions) / sizeof(textBlockDimensions[0]); i++) {
            NSTextBlockDimension dimension = textBlockDimensions[i];
            UIF_EXTRA_NSTextBlock(self)->_dimensionValues[dimension] = 0;
            UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[dimension] = NSTextBlockAbsoluteValueType;
        }
        for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
            for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
                NSUInteger index = layerIndex(layer);
                UIF_EXTRA_NSTextBlock(self)->_layerWidths[index][edge] = 0;
                UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[index][edge] = NSTextBlockAbsoluteValueType;
            }
    }
    return self;
}

- initWithCoder: (NSCoder *) coder {
    if ((self = [self init]) != nil) {
        @try {
            int64_t archivedTypes = [coder decodeInt64ForKey: @"NSValueTypes"];
            uint32_t valueTypes;
            unsigned i, edge;
            NSInteger layer;
            if (archivedTypes < 0 || (uint64_t) archivedTypes > UINT32_MAX)
                [NSException raise: NSInvalidArgumentException format: @"invalid NSTextBlock value types"];
            valueTypes = (uint32_t) archivedTypes;

            // QUIRK: dimensions use their enum values as NSParam numbers; layer edges start at 12 + layer * 4.
            // Value types use the matching bits and vertical alignment uses bits 30-31. Evidence: public-API archives
            // from macOS 26.7.3 (tier 2). Test: uifoundation_paragraph_style_coding.
            for (i = 0; i < sizeof(textBlockDimensions) / sizeof(textBlockDimensions[0]); i++) {
                NSTextBlockDimension dimension = textBlockDimensions[i];
                NSString *key = [NSString stringWithFormat: @"NSParam%lu", (unsigned long) dimension];
                UIF_EXTRA_NSTextBlock(self)->_dimensionValues[dimension] = [coder decodeDoubleForKey: key];
                UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[dimension] =
                        (valueTypes & (1u << dimension)) ? NSTextBlockPercentageValueType : NSTextBlockAbsoluteValueType;
            }
            for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
                for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
                    unsigned parameter = (unsigned) (12 + layer * 4 + edge);
                    NSUInteger index = layerIndex(layer);
                    NSString *key = [NSString stringWithFormat: @"NSParam%u", parameter];
                    UIF_EXTRA_NSTextBlock(self)->_layerWidths[index][edge] = [coder decodeDoubleForKey: key];
                    UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[index][edge] =
                            (valueTypes & (1u << parameter)) ? NSTextBlockPercentageValueType : NSTextBlockAbsoluteValueType;
                }
            UIF_EXTRA_NSTextBlock(self)->_verticalAlignment = (NSTextBlockVerticalAlignment) (valueTypes >> 30);
            // Looked up by name: UIFoundation is below AppKit, and the PPC runtime cannot link a reference to its classes.
            Class colorClass = NSClassFromString(@"NSColor");
            if (colorClass != Nil)
                [self setBackgroundColor: [coder decodeObjectOfClass: colorClass forKey: @"NSBackgroundColor"]];

            // QUIRK: border colors are a mutable four-entry array in edge order, with NSNull for an unset edge.
            // Evidence: public-API archives from macOS 26.7.3 (tier 2).
            // Test: uifoundation_paragraph_style_coding.
            NSArray *colors = nil;
            @try {
                NSSet *classes = [NSSet setWithObjects: [NSArray class], [NSMutableArray class],
                                                            [NSNull class], colorClass, nil];
                colors = [coder decodeObjectOfClasses: classes forKey: @"NSBorderColors"];
            } @catch (NSException *exception) {
                colors = nil;
            }
            if ([colors isKindOfClass: [NSArray class]] && [colors count] == 4) {
                BOOL valid = YES;
                for (i = 0; i < 4; i++) {
                    id color = [colors objectAtIndex: i];
                    if (color != [NSNull null] && ![color isKindOfClass: colorClass])
                        valid = NO;
                }
                if (valid) {
                    [UIF_EXTRA_NSTextBlock(self)->_borderColors release];
                    UIF_EXTRA_NSTextBlock(self)->_borderColors = [colors mutableCopy];
                }
            }
        } @catch (NSException *exception) {
            [self release];
            @throw;
        }
    }
    return self;
}

- (id) copyWithZone: (NSZone *) zone {
    NSTextBlock *copy = [[[self class] allocWithZone: zone] init];
    if (copy != nil) {
        unsigned dimension, layer, edge;
        UIF_EXTRA_NSTextBlock(copy)->_verticalAlignment = UIF_EXTRA_NSTextBlock(self)->_verticalAlignment;
        UIF_EXTRA_NSTextBlock(copy)->_contentWidth = UIF_EXTRA_NSTextBlock(self)->_contentWidth;
        UIF_EXTRA_NSTextBlock(copy)->_contentWidthValueType = UIF_EXTRA_NSTextBlock(self)->_contentWidthValueType;
        for (dimension = 0; dimension < sizeof(textBlockDimensions) / sizeof(textBlockDimensions[0]); dimension++) {
            NSTextBlockDimension which = textBlockDimensions[dimension];
            UIF_EXTRA_NSTextBlock(copy)->_dimensionValues[which] = UIF_EXTRA_NSTextBlock(self)->_dimensionValues[which];
            UIF_EXTRA_NSTextBlock(copy)->_dimensionValueTypes[which] =
                    UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[which];
        }
        for (layer = 0; layer <= layerIndex(NSTextBlockMargin); layer++)
            for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
                UIF_EXTRA_NSTextBlock(copy)->_layerWidths[layer][edge] = UIF_EXTRA_NSTextBlock(self)->_layerWidths[layer][edge];
                UIF_EXTRA_NSTextBlock(copy)->_layerValueTypes[layer][edge] =
                        UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[layer][edge];
            }
        [copy setBackgroundColor: UIF_EXTRA_NSTextBlock(self)->_backgroundColor];
        [UIF_EXTRA_NSTextBlock(copy)->_borderColors setArray: UIF_EXTRA_NSTextBlock(self)->_borderColors];
    }
    return copy;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    uint32_t valueTypes = (uint32_t) UIF_EXTRA_NSTextBlock(self)->_verticalAlignment << 30;
    unsigned i, edge;
    NSInteger layer;
    for (i = 0; i < sizeof(textBlockDimensions) / sizeof(textBlockDimensions[0]); i++) {
        NSTextBlockDimension dimension = textBlockDimensions[i];
        CGFloat value = UIF_EXTRA_NSTextBlock(self)->_dimensionValues[dimension];
        NSString *key = [NSString stringWithFormat: @"NSParam%lu", (unsigned long) dimension];
        if (value != 0)
            [coder encodeDouble: value forKey: key];
        if (UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[dimension] == NSTextBlockPercentageValueType)
            valueTypes |= 1u << dimension;
    }
    for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
        for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
            unsigned parameter = (unsigned) (12 + layer * 4 + edge);
            NSUInteger index = layerIndex(layer);
            CGFloat value = UIF_EXTRA_NSTextBlock(self)->_layerWidths[index][edge];
            NSString *key = [NSString stringWithFormat: @"NSParam%u", parameter];
            if (value != 0)
                [coder encodeDouble: value forKey: key];
            if (UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[index][edge] == NSTextBlockPercentageValueType)
                valueTypes |= 1u << parameter;
        }
    if (valueTypes != 0)
        [coder encodeInt64: valueTypes forKey: @"NSValueTypes"];
    if (UIF_EXTRA_NSTextBlock(self)->_backgroundColor != nil)
        [coder encodeObject: UIF_EXTRA_NSTextBlock(self)->_backgroundColor forKey: @"NSBackgroundColor"];
    for (i = 0; i < 4; i++)
        if ([UIF_EXTRA_NSTextBlock(self)->_borderColors objectAtIndex: i] != [NSNull null]) {
            [coder encodeObject: UIF_EXTRA_NSTextBlock(self)->_borderColors forKey: @"NSBorderColors"];
            break;
        }
}

- (NSColor *) backgroundColor {
    return UIF_EXTRA_NSTextBlock(self)->_backgroundColor;
}

- (NSColor *) borderColorForEdge: (NSRectEdge) edge {
    if (!validEdge(edge))
        return nil;
    id color = [UIF_EXTRA_NSTextBlock(self)->_borderColors objectAtIndex: edge];
    return color == [NSNull null] ? nil : color;
}

- (NSTextBlockVerticalAlignment) verticalAlignment {
    return UIF_EXTRA_NSTextBlock(self)->_verticalAlignment;
}

// QUIRK: content width is the same stored value and type as the public width dimension. Evidence: public-API
// observations on macOS 26.7.3 (tier 2). Test: uifoundation_paragraph_style_coding.
- (CGFloat) contentWidth {
    return [self valueForDimension: NSTextBlockWidth];
}

- (NSTextBlockValueType) contentWidthValueType {
    return [self valueTypeForDimension: NSTextBlockWidth];
}

- (CGFloat) valueForDimension: (NSTextBlockDimension) dimension {
    if (!validDimension(dimension))
        return 0;
    return UIF_EXTRA_NSTextBlock(self)->_dimensionValues[dimension];
}

- (NSTextBlockValueType) valueTypeForDimension: (NSTextBlockDimension) dimension
{
    if (!validDimension(dimension))
        return 0;
    return UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[dimension];
}

- (CGFloat) widthForLayer: (NSTextBlockLayer) layer edge: (NSRectEdge) edge {
    if (!validLayer(layer) || !validEdge(edge))
        return 0;
    return UIF_EXTRA_NSTextBlock(self)->_layerWidths[layerIndex(layer)][edge];
}

- (NSTextBlockValueType) widthValueTypeForLayer: (NSTextBlockLayer) layer
                                           edge: (NSRectEdge) edge
{
    if (!validLayer(layer) || !validEdge(edge))
        return 0;
    return UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[layerIndex(layer)][edge];
}

- (void) setBackgroundColor: (NSColor *) color {
    color = [color copy];
    [UIF_EXTRA_NSTextBlock(self)->_backgroundColor release];
    UIF_EXTRA_NSTextBlock(self)->_backgroundColor = color;
}

- (void) setBorderColor: (NSColor *) color {
    int i, count = [UIF_EXTRA_NSTextBlock(self)->_borderColors count];

    for (i = 0; i < count; i++)
        [UIF_EXTRA_NSTextBlock(self)->_borderColors replaceObjectAtIndex: i
                                                             withObject: color ? (id) color : (id) [NSNull null]];
}

- (void) setBorderColor: (NSColor *) color forEdge: (NSRectEdge) edge {
    if (!validEdge(edge))
        return;
    [UIF_EXTRA_NSTextBlock(self)->_borderColors replaceObjectAtIndex: edge
                                                         withObject: color ? (id) color : (id) [NSNull null]];
}

- (void) setVerticalAlignment: (NSTextBlockVerticalAlignment) alignment {
    UIF_EXTRA_NSTextBlock(self)->_verticalAlignment = alignment;
}

- (void) setContentWidth: (CGFloat) width type: (NSTextBlockValueType) type {
    [self setValue: width type: type forDimension: NSTextBlockWidth];
}

- (void) setValue: (CGFloat) value
                type: (NSTextBlockValueType) type
        forDimension: (NSTextBlockDimension) dimension
{
    if (!validDimension(dimension))
        return;
    UIF_EXTRA_NSTextBlock(self)->_dimensionValues[dimension] = value;
    UIF_EXTRA_NSTextBlock(self)->_dimensionValueTypes[dimension] = type;
}

- (void) setWidth: (CGFloat) value
             type: (NSTextBlockValueType) type
         forLayer: (NSTextBlockLayer) layer
{
    int i;
    NSUInteger index;

    if (!validLayer(layer))
        return;
    index = layerIndex(layer);

    for (i = 0; i <= NSMaxYEdge; i++) {
        UIF_EXTRA_NSTextBlock(self)->_layerWidths[index][i] = value;
        UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[index][i] = type;
    }
}

- (void) setWidth: (CGFloat) value
             type: (NSTextBlockValueType) type
         forLayer: (NSTextBlockLayer) layer
             edge: (NSRectEdge) edge
{
    if (!validLayer(layer) || !validEdge(edge))
        return;
    UIF_EXTRA_NSTextBlock(self)->_layerWidths[layerIndex(layer)][edge] = value;
    UIF_EXTRA_NSTextBlock(self)->_layerValueTypes[layerIndex(layer)][edge] = type;
}

static CGFloat layerWidth(NSTextBlock *block, NSTextBlockLayer layer, NSRectEdge edge, CGFloat available) {
    return NSTextBlockResolveValue([block widthForLayer: layer edge: edge],
            [block widthValueTypeForLayer: layer edge: edge] == NSTextBlockPercentageValueType, available);
}

static CGFloat allLayerWidths(NSTextBlock *block, NSRectEdge edge, CGFloat available) {
    return layerWidth(block, NSTextBlockMargin, edge, available) +
           layerWidth(block, NSTextBlockBorder, edge, available) +
           layerWidth(block, NSTextBlockPadding, edge, available);
}

static CGFloat dimension(NSTextBlock *block, NSTextBlockDimension type, CGFloat available) {
    return NSTextBlockResolveValue([block valueForDimension: type],
            [block valueTypeForDimension: type] == NSTextBlockPercentageValueType, available);
}

- (NSRect) rectForLayoutAtPoint: (NSPoint) point
                         inRect: (NSRect) rect
                  textContainer: (NSTextContainer *) textContainer
                 characterRange: (NSRange) range {
    CGFloat width = NSWidth(rect);
    CGFloat left = allLayerWidths(self, NSMinXEdge, width);
    CGFloat right = allLayerWidths(self, NSMaxXEdge, width);
    NSPoint origin = NSMakePoint(MAX(point.x, NSMinX(rect)) + left, point.y + allLayerWidths(self, NSMinYEdge, width));
    CGFloat room = MAX(NSMaxX(rect) - origin.x - right, 0);

    // A percentage is one of the whole width, and what the layers leave of it is the most there is. A block without a
    // width takes all of it; macOS makes it as wide as nothing, one glyph to a line.
    BOOL percentage = [self contentWidthValueType] == NSTextBlockPercentageValueType;
    CGFloat contentWidth = NSTextBlockResolveValue([self contentWidth], percentage, width);
    if (contentWidth <= 0) {
        contentWidth = dimension(self, NSTextBlockWidth, width);
        percentage = [self valueTypeForDimension: NSTextBlockWidth] == NSTextBlockPercentageValueType;
    }
    if (contentWidth <= 0)
        contentWidth = room;
    contentWidth = NSTextBlockConstrainDimension(contentWidth, dimension(self, NSTextBlockMinimumWidth, width),
                                                 dimension(self, NSTextBlockMaximumWidth, width));
    if (percentage)
        contentWidth = MIN(contentWidth, room);
    return NSMakeRect(origin.x, origin.y, contentWidth, MAX(NSMaxY(rect) - origin.y, 0));
}

// The block is as tall as its height asks for, when the content is not taller.
- (NSRect) boundsRectForContentRect: (NSRect) contentRect
                             inRect: (NSRect) rect
                      textContainer: (NSTextContainer *) textContainer
                     characterRange: (NSRange) range {
    CGFloat width = NSWidth(rect), height = NSHeight(rect);
    CGFloat left = allLayerWidths(self, NSMinXEdge, width);
    CGFloat right = allLayerWidths(self, NSMaxXEdge, width);
    CGFloat top = allLayerWidths(self, NSMinYEdge, width);
    CGFloat bottom = allLayerWidths(self, NSMaxYEdge, width);
    CGFloat contentHeight = MAX(NSHeight(contentRect), MAX(dimension(self, NSTextBlockHeight, height),
                                                          dimension(self, NSTextBlockMinimumHeight, height)));
    return NSMakeRect(NSMinX(contentRect) - left, NSMinY(contentRect) - top,
                      NSWidth(contentRect) + left + right, contentHeight + top + bottom);
}

// QUIRK: the background fills the margin of the block too. Not documented. Evidence: black-box observation on macOS
// 10.14.4 and 27.3 (tier 2). Test: cocotron's tests/appkit-text-system-apis.m
- (void) drawBackgroundWithFrame: (NSRect) frame
                          inView: (NSView *) view
                  characterRange: (NSRange) range
                   layoutManager: (NSLayoutManager *) layoutManager {
    CGContextRef context = _UIFoundationCurrentCGContext();
    if (context == NULL || NSIsEmptyRect(frame))
        return;

    CGFloat width = NSWidth(frame);
    BOOL flipped = _UIFoundationCurrentContextIsFlipped();
    NSRectEdge minY = flipped ? NSMinYEdge : NSMaxYEdge;
    NSRectEdge maxY = flipped ? NSMaxYEdge : NSMinYEdge;
    CGFloat left = layerWidth(self, NSTextBlockMargin, NSMinXEdge, width);
    CGFloat right = layerWidth(self, NSTextBlockMargin, NSMaxXEdge, width);
    CGFloat low = layerWidth(self, NSTextBlockMargin, minY, width);
    CGFloat high = layerWidth(self, NSTextBlockMargin, maxY, width);
    NSRect border = NSMakeRect(NSMinX(frame) + left, NSMinY(frame) + low,
                              width - left - right, NSHeight(frame) - low - high);
    CGContextSaveGState(context);
    NSColor *background = [self backgroundColor];
    if (background != nil) {
        [background setFill];
        CGContextFillRect(context, NSRectToCGRect(frame));
    }
    const NSRectEdge edges[] = {NSMinXEdge, minY, NSMaxXEdge, maxY};
    for (NSUInteger i = 0; i < 4; i++) {
        NSRectEdge edge = edges[i];
        NSColor *color = [self borderColorForEdge: edge];
        CGFloat thickness = layerWidth(self, NSTextBlockBorder, edge, width);
        if (color == nil || thickness <= 0)
            continue;
        NSRect stripe = border;
        if (i % 2 == 0) {
            stripe.size.width = MIN(NSWidth(border), thickness);
            if (i == 2)
                stripe.origin.x = NSMaxX(border) - NSWidth(stripe);
        } else {
            stripe.size.height = MIN(NSHeight(border), thickness);
            if (i == 3)
                stripe.origin.y = NSMaxY(border) - NSHeight(stripe);
        }
        [color setFill];
        CGContextFillRect(context, NSRectToCGRect(stripe));
    }
    CGContextRestoreGState(context);
}

- (void) dealloc {
    [UIF_EXTRA_NSTextBlock(self)->_backgroundColor release];
    [UIF_EXTRA_NSTextBlock(self)->_borderColors release];
    UIF_EXTRA_FREE(NSTextBlock, self);
    [super dealloc];
}

@end
