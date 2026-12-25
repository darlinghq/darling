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

#import <WebKit/DOMElement.h>
#import "WKStubForwarding.h"
#import "proxy/WKRScript.h"

// The methods go through the JavaScript object of the node in the WebKit runner (proxy/WKRScript).
@implementation DOMElement

- (NSString *)tagName {
    return WKRDOMGet(self, @"tagName");
}

- (NSString *)idName {
    return WKRDOMGet(self, @"id");
}

- (void)setIdName:(NSString *)value {
    WKRDOMSet(self, @"id", value);
}

- (NSString *)className {
    return WKRDOMGet(self, @"className");
}

- (void)setClassName:(NSString *)value {
    WKRDOMSet(self, @"className", value);
}

- (NSString *)innerHTML {
    return WKRDOMGet(self, @"innerHTML");
}

- (void)setInnerHTML:(NSString *)value {
    WKRDOMSet(self, @"innerHTML", value);
}

- (NSString *)outerHTML {
    return WKRDOMGet(self, @"outerHTML");
}

- (void)setOuterHTML:(NSString *)value {
    WKRDOMSet(self, @"outerHTML", value);
}

- (NSString *)innerText {
    return WKRDOMGet(self, @"innerText");
}

- (void)setInnerText:(NSString *)value {
    WKRDOMSet(self, @"innerText", value);
}

- (NSString *)getAttribute:(NSString *)name {
    return WKRDOMCall(self, @"getAttribute", [NSArray arrayWithObjects:(name ? (id)name : (id)[NSNull null]), nil]);
}

- (void)setAttribute:(NSString *)name value:(NSString *)value {
    WKRDOMCall(self, @"setAttribute", [NSArray arrayWithObjects:(name ? (id)name : (id)[NSNull null]), (value ? (id)value : (id)[NSNull null]), nil]);
}

- (void)removeAttribute:(NSString *)name {
    WKRDOMCall(self, @"removeAttribute", [NSArray arrayWithObjects:(name ? (id)name : (id)[NSNull null]), nil]);
}

- (BOOL)hasAttribute:(NSString *)name {
    return [WKRDOMCall(self, @"hasAttribute", [NSArray arrayWithObjects:(name ? (id)name : (id)[NSNull null]), nil]) boolValue];
}

- (DOMNodeList *)getElementsByTagName:(NSString *)name {
    return WKRDOMCall(self, @"getElementsByTagName", [NSArray arrayWithObjects:(name ? (id)name : (id)[NSNull null]), nil]);
}

- (DOMElement *)querySelector:(NSString *)selectors {
    return WKRDOMCall(self, @"querySelector", [NSArray arrayWithObjects:(selectors ? (id)selectors : (id)[NSNull null]), nil]);
}

- (DOMNodeList *)querySelectorAll:(NSString *)selectors {
    return WKRDOMCall(self, @"querySelectorAll", [NSArray arrayWithObjects:(selectors ? (id)selectors : (id)[NSNull null]), nil]);
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
