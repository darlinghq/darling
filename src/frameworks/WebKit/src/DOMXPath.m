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

NSString * const DOMXPathException = @"DOMXPathException";

@implementation DOMXPathExpression
- (DOMXPathResult *)evaluate:(DOMNode *)contextNode type:(unsigned short)type inResult:(DOMXPathResult *)inResult
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, contextNode, NUM(type), inResult));
}
- (DOMXPathResult *)evaluate:(DOMNode *)contextNode :(unsigned short)type :(DOMXPathResult *)inResult
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(3, contextNode, NUM(type), inResult));
}
@end

@implementation DOMXPathResult
GET_NUMBER(unsigned short, resultType, unsignedShortValue)
GET_NUMBER(double, numberValue, doubleValue)
GET_OBJECT(NSString *, stringValue)
GET_NUMBER(BOOL, booleanValue, boolValue)
GET_OBJECT(DOMNode *, singleNodeValue)
GET_NUMBER(BOOL, invalidIteratorState, boolValue)
GET_NUMBER(unsigned, snapshotLength, unsignedIntValue)
GET_OBJECT(DOMNode *, iterateNext)
- (DOMNode *)snapshotItem:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end
