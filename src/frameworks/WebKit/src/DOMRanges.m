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

#import <WebKit/DOM.h>
#import "proxy/WKRDOM.h"

NSString * const DOMRangeException = @"DOMRangeException";

@implementation DOMRange
GET_OBJECT(DOMNode *, startContainer)
GET_NUMBER(int, startOffset, intValue)
GET_OBJECT(DOMNode *, endContainer)
GET_NUMBER(int, endOffset, intValue)
GET_NUMBER(BOOL, collapsed, boolValue)
GET_OBJECT(DOMNode *, commonAncestorContainer)
GET_OBJECT(NSString *, text)
- (void)setStart:(DOMNode *)refNode offset:(int)offset
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset)));
}
- (void)setEnd:(DOMNode *)refNode offset:(int)offset
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset)));
}
SET_OBJECT(DOMNode *, setStartBefore)
SET_OBJECT(DOMNode *, setStartAfter)
SET_OBJECT(DOMNode *, setEndBefore)
SET_OBJECT(DOMNode *, setEndAfter)
- (void)collapse:(BOOL)toStart
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(toStart)));
}
- (void)selectNode:(DOMNode *)refNode
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, refNode));
}
- (void)selectNodeContents:(DOMNode *)refNode
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, refNode));
}
- (short)compareBoundaryPoints:(unsigned short)how sourceRange:(DOMRange *)sourceRange
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(how), sourceRange)) shortValue];
}
- (void)deleteContents
{
    WKRDOMInvoke(self, _cmd, nil);
}
GET_OBJECT(DOMDocumentFragment *, extractContents)
GET_OBJECT(DOMDocumentFragment *, cloneContents)
- (void)insertNode:(DOMNode *)newNode
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newNode));
}
- (void)surroundContents:(DOMNode *)newParent
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newParent));
}
GET_OBJECT(DOMRange *, cloneRange)
GET_OBJECT(NSString *, toString)
- (void)detach
{
    WKRDOMInvoke(self, _cmd, nil);
}
- (DOMDocumentFragment *)createContextualFragment:(NSString *)html
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, html));
}
- (short)compareNode:(DOMNode *)refNode
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, refNode)) shortValue];
}
- (BOOL)intersectsNode:(DOMNode *)refNode
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, refNode)) boolValue];
}
- (short)comparePoint:(DOMNode *)refNode offset:(int)offset
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset))) shortValue];
}
- (BOOL)isPointInRange:(DOMNode *)refNode offset:(int)offset
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset))) boolValue];
}
- (void)setStart:(DOMNode *)refNode :(int)offset
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset)));
}
- (void)setEnd:(DOMNode *)refNode :(int)offset
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, refNode, NUM(offset)));
}
- (short)compareBoundaryPoints:(unsigned short)how :(DOMRange *)sourceRange
{
    return [WKRDOMInvoke(self, _cmd, WKRDOMArguments(2, NUM(how), sourceRange)) shortValue];
}
GET_OBJECT(WebArchive *, webArchive)
GET_OBJECT(NSString *, markupString)
@end
