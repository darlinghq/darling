/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// NSTextListElement, written from the public documentation and black-box observation of the public API on macOS 27.3:
// the text of an item is a tab, its marker, a tab and its contents; an item at depth n (the number of lists around it)
// has a head indent of 36 n points with tab stops 25 points before it and at it; an element made only of children has no
// text of its own.

#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSTextTab.h>
#import <UIFoundation/NSTextListElement.h>
#import "NSTextKit2-Private.h"

static const CGFloat IndentPerLevel = 36, MarkerTabOffset = 25;

@implementation NSTextListElement

- (instancetype) initWithParentElement: (NSTextListElement *) parent
                              textList: (NSTextList *) textList
                              contents: (NSAttributedString *) contents
                      markerAttributes: (NSDictionary *) markerAttributes
                         childElements: (NSArray *) childElements
{
    self = [super initWithAttributedString: nil];
    if (self == nil)
        return nil;
    _parentElement = parent;
    _textList = [textList retain];
    _contents = [contents copy];
    _markerAttributes = [markerAttributes copy];
    _childElements = [childElements copy];
    for (NSTextListElement *child in _childElements)
        child->_parentElement = self;
    return self;
}

+ (instancetype) textListElementWithContents: (NSAttributedString *) contents
                            markerAttributes: (NSDictionary *) markerAttributes
                                    textList: (NSTextList *) textList
                               childElements: (NSArray *) childElements
{
    return [[[self alloc] initWithParentElement: nil textList: textList contents: contents
                               markerAttributes: markerAttributes childElements: childElements] autorelease];
}

+ (instancetype) textListElementWithChildElements: (NSArray *) childElements
                                         textList: (NSTextList *) textList
                                     nestingLevel: (NSInteger) nestingLevel
{
    if ([childElements count] == 0 || nestingLevel < 1)
        return nil;
    NSTextListElement *element = [self textListElementWithContents: nil markerAttributes: nil textList: textList
                                                     childElements: childElements];
    element->_nestingLevel = nestingLevel;
    return element;
}

- (void) dealloc {
    for (NSTextListElement *child in _childElements) {
        if (child->_parentElement == self)
            child->_parentElement = nil;
    }
    [_textList release];
    [_contents release];
    [_markerAttributes release];
    [_childElements release];
    [_listString release];
    [super dealloc];
}

- (NSTextList *) textList {
    return _textList;
}

- (NSAttributedString *) contents {
    return _contents;
}

- (NSDictionary *) markerAttributes {
    return _markerAttributes;
}

- (NSArray *) childElements {
    return _childElements ?: [NSArray array];
}

- (NSTextListElement *) parentElement {
    return _parentElement;
}

// The lists around the item, outermost first. A grouping element stands for as many levels as its nesting level.
- (NSArray *) _textLists {
    NSMutableArray *lists = [NSMutableArray array];
    for (NSTextListElement *element = self; element != nil; element = element->_parentElement) {
        for (NSInteger level = 0; level < MAX(1, element->_nestingLevel); level++) {
            if (element->_textList != nil)
                [lists insertObject: element->_textList atIndex: 0];
        }
    }
    return lists;
}

- (NSString *) _marker {
    NSInteger number = [_textList startingItemNumber];
    NSUInteger index = [_parentElement->_childElements indexOfObjectIdenticalTo: self];
    if (_parentElement != nil && index != NSNotFound)
        number += index;
    NSString *marker = [_textList markerForItemNumber: (int) number] ?: @"";
    if (([_textList listOptions] & NSTextListPrependEnclosingMarker) && _parentElement != nil &&
        _parentElement->_contents != nil)
        marker = [[_parentElement _marker] stringByAppendingString: marker];
    return marker;
}

- (NSAttributedString *) attributedString {
    if (_contents == nil)
        return nil;
    if (_listString == nil) {
        NSArray *lists = [self _textLists];
        CGFloat indent = IndentPerLevel * [lists count];
        NSParagraphStyle *own = [_contents length] > 0
                ? [_contents attribute: NSParagraphStyleAttributeName atIndex: 0 effectiveRange: NULL]
                : nil;
        NSMutableParagraphStyle *style = [[(own ?: [NSParagraphStyle defaultParagraphStyle]) mutableCopy] autorelease];
        NSMutableArray *tabs = [NSMutableArray array];
        for (CGFloat location = indent - MarkerTabOffset; location <= indent; location += MarkerTabOffset) {
            NSTextTab *tab = [[NSTextTab alloc] initWithType: NSLeftTabStopType location: location];
            [tabs addObject: tab];
            [tab release];
        }
        for (NSTextTab *tab in [style tabStops]) {
            if ([tab location] > indent)
                [tabs addObject: tab];
        }
        [style setTabStops: tabs];
        [style setHeadIndent: indent];
        [style setTextLists: lists];

        NSString *marker = [NSString stringWithFormat: @"\t%@\t", [self _marker]];
        NSMutableAttributedString *text = [[NSMutableAttributedString alloc] initWithString: marker
                                                                                 attributes: _markerAttributes];
        [text appendAttributedString: _contents];
        [text addAttribute: NSParagraphStyleAttributeName value: style range: NSMakeRange(0, [text length])];
        _listString = [text copy];
        [text release];
    }
    return _listString;
}

@end
