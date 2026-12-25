/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <WebKit/DOMNode.h>

@class DOMNodeList;

@interface DOMElement : DOMNode
- (NSString *)tagName;
- (NSString *)idName;
- (void)setIdName:(NSString *)value;
- (NSString *)className;
- (void)setClassName:(NSString *)value;
- (NSString *)innerHTML;
- (void)setInnerHTML:(NSString *)value;
- (NSString *)outerHTML;
- (void)setOuterHTML:(NSString *)value;
- (NSString *)innerText;
- (void)setInnerText:(NSString *)value;
- (NSString *)getAttribute:(NSString *)name;
- (void)setAttribute:(NSString *)name value:(NSString *)value;
- (void)removeAttribute:(NSString *)name;
- (BOOL)hasAttribute:(NSString *)name;
- (DOMNodeList *)getElementsByTagName:(NSString *)name;
- (DOMElement *)querySelector:(NSString *)selectors;
- (DOMNodeList *)querySelectorAll:(NSString *)selectors;
@end
