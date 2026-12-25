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

@implementation DOMNodeIterator
GET_OBJECT(DOMNode *, root)
GET_NUMBER(unsigned, whatToShow, unsignedIntValue)
GET_OBJECT(id <DOMNodeFilter>, filter)
GET_NUMBER(BOOL, expandEntityReferences, boolValue)
GET_OBJECT(DOMNode *, referenceNode)
GET_NUMBER(BOOL, pointerBeforeReferenceNode, boolValue)
GET_OBJECT(DOMNode *, nextNode)
GET_OBJECT(DOMNode *, previousNode)
- (void)detach
{
    WKRDOMInvoke(self, _cmd, nil);
}
@end

@implementation DOMTreeWalker
GET_OBJECT(DOMNode *, root)
GET_NUMBER(unsigned, whatToShow, unsignedIntValue)
GET_OBJECT(id <DOMNodeFilter>, filter)
GET_NUMBER(BOOL, expandEntityReferences, boolValue)
GET_OBJECT(DOMNode *, currentNode)
SET_OBJECT(DOMNode *, setCurrentNode)
GET_OBJECT(DOMNode *, parentNode)
GET_OBJECT(DOMNode *, firstChild)
GET_OBJECT(DOMNode *, lastChild)
GET_OBJECT(DOMNode *, previousSibling)
GET_OBJECT(DOMNode *, nextSibling)
GET_OBJECT(DOMNode *, previousNode)
GET_OBJECT(DOMNode *, nextNode)
@end
