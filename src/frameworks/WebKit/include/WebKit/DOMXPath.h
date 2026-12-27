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

// XPath queries.

#import <WebKit/DOMCore.h>

@class DOMXPathResult;

// The name of the exceptions the methods raise, and their codes
extern NSString * const DOMXPathException;

enum {
    DOM_INVALID_EXPRESSION_ERR = 51,
    DOM_TYPE_ERR = 52
};

enum {
    DOM_ANY_TYPE = 0,
    DOM_NUMBER_TYPE = 1,
    DOM_STRING_TYPE = 2,
    DOM_BOOLEAN_TYPE = 3,
    DOM_UNORDERED_NODE_ITERATOR_TYPE = 4,
    DOM_ORDERED_NODE_ITERATOR_TYPE = 5,
    DOM_UNORDERED_NODE_SNAPSHOT_TYPE = 6,
    DOM_ORDERED_NODE_SNAPSHOT_TYPE = 7,
    DOM_ANY_UNORDERED_NODE_TYPE = 8,
    DOM_FIRST_ORDERED_NODE_TYPE = 9
};

@interface DOMXPathExpression : DOMObject
- (DOMXPathResult *)evaluate:(DOMNode *)contextNode type:(unsigned short)type inResult:(DOMXPathResult *)inResult;
- (DOMXPathResult *)evaluate:(DOMNode *)contextNode :(unsigned short)type :(DOMXPathResult *)inResult;
@end

@interface DOMXPathResult : DOMObject
- (unsigned short)resultType;
- (double)numberValue;
- (NSString *)stringValue;
- (BOOL)booleanValue;
- (DOMNode *)singleNodeValue;
- (BOOL)invalidIteratorState;
- (unsigned)snapshotLength;
- (DOMNode *)iterateNext;
- (DOMNode *)snapshotItem:(unsigned)index;
@end
