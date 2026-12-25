/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <WebKit/DOMObject.h>

@class DOMDocument;
@class DOMNodeList;
@class NSString;

@interface DOMNode : DOMObject
- (NSString *)nodeName;
- (NSString *)nodeValue;
- (void)setNodeValue:(NSString *)value;
- (unsigned short)nodeType;
- (NSString *)textContent;
- (void)setTextContent:(NSString *)value;
- (DOMNode *)parentNode;
- (DOMNodeList *)childNodes;
- (DOMNode *)firstChild;
- (DOMNode *)lastChild;
- (DOMNode *)previousSibling;
- (DOMNode *)nextSibling;
- (DOMDocument *)ownerDocument;
- (BOOL)hasChildNodes;
- (DOMNode *)appendChild:(DOMNode *)child;
- (DOMNode *)removeChild:(DOMNode *)child;
- (DOMNode *)insertBefore:(DOMNode *)child refChild:(DOMNode *)refChild;
- (DOMNode *)replaceChild:(DOMNode *)child oldChild:(DOMNode *)oldChild;
- (DOMNode *)cloneNode:(BOOL)deep;
@end
