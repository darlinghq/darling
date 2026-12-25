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

// Ranges of a document.

#import <WebKit/DOMCore.h>

@class DOMRange, WebArchive;

// The name of the exceptions the methods raise, and their codes
extern NSString * const DOMRangeException;

enum {
    DOM_BAD_BOUNDARYPOINTS_ERR = 1,
    DOM_INVALID_NODE_TYPE_ERR = 2
};

enum {
    DOM_START_TO_START = 0,
    DOM_START_TO_END = 1,
    DOM_END_TO_END = 2,
    DOM_END_TO_START = 3,
    DOM_NODE_BEFORE = 0,
    DOM_NODE_AFTER = 1,
    DOM_NODE_BEFORE_AND_AFTER = 2,
    DOM_NODE_INSIDE = 3
};

@interface DOMRange : DOMObject
- (DOMNode *)startContainer;
- (int)startOffset;
- (DOMNode *)endContainer;
- (int)endOffset;
- (BOOL)collapsed;
- (DOMNode *)commonAncestorContainer;
- (NSString *)text;
- (void)setStart:(DOMNode *)refNode offset:(int)offset;
- (void)setEnd:(DOMNode *)refNode offset:(int)offset;
- (void)setStartBefore:(DOMNode *)refNode;
- (void)setStartAfter:(DOMNode *)refNode;
- (void)setEndBefore:(DOMNode *)refNode;
- (void)setEndAfter:(DOMNode *)refNode;
- (void)collapse:(BOOL)toStart;
- (void)selectNode:(DOMNode *)refNode;
- (void)selectNodeContents:(DOMNode *)refNode;
- (short)compareBoundaryPoints:(unsigned short)how sourceRange:(DOMRange *)sourceRange;
- (void)deleteContents;
- (DOMDocumentFragment *)extractContents;
- (DOMDocumentFragment *)cloneContents;
- (void)insertNode:(DOMNode *)newNode;
- (void)surroundContents:(DOMNode *)newParent;
- (DOMRange *)cloneRange;
- (NSString *)toString;
- (void)detach;
- (DOMDocumentFragment *)createContextualFragment:(NSString *)html;
- (short)compareNode:(DOMNode *)refNode;
- (BOOL)intersectsNode:(DOMNode *)refNode;
- (short)comparePoint:(DOMNode *)refNode offset:(int)offset;
- (BOOL)isPointInRange:(DOMNode *)refNode offset:(int)offset;
- (void)setStart:(DOMNode *)refNode :(int)offset;
- (void)setEnd:(DOMNode *)refNode :(int)offset;
- (short)compareBoundaryPoints:(unsigned short)how :(DOMRange *)sourceRange;
- (WebArchive *)webArchive;
- (NSString *)markupString;
@end
