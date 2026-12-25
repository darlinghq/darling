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

// TextKit 2 list items (public API, macOS 13), written from the public documentation.

#import <AppKit/NSAttributedString.h>
#import <AppKit/NSTextList.h>
#import <UIFoundation/NSTextElement.h>

@interface NSTextListElement : NSTextParagraph {
    NSTextListElement *_parentElement; // not retained: the parent holds its children
    NSTextList *_textList;
    NSAttributedString *_contents;
    NSDictionary *_markerAttributes;
    NSArray *_childElements;
    NSAttributedString *_listString;
    NSInteger _nestingLevel;
}
- (instancetype) initWithParentElement: (NSTextListElement *) parent
                              textList: (NSTextList *) textList
                              contents: (NSAttributedString *) contents
                      markerAttributes: (NSDictionary *) markerAttributes
                         childElements: (NSArray *) childElements;
+ (instancetype) textListElementWithContents: (NSAttributedString *) contents
                            markerAttributes: (NSDictionary *) markerAttributes
                                    textList: (NSTextList *) textList
                               childElements: (NSArray *) childElements;
+ (instancetype) textListElementWithChildElements: (NSArray *) childElements
                                         textList: (NSTextList *) textList
                                     nestingLevel: (NSInteger) nestingLevel;
@property(readonly) NSTextList *textList;
@property(readonly) NSAttributedString *contents;
@property(readonly) NSDictionary *markerAttributes;
@property(readonly, copy) NSArray *childElements;
@property(readonly, assign) NSTextListElement *parentElement;
@end
