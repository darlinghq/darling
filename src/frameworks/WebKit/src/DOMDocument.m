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

#import <WebKit/DOMDocument.h>
#import "WKStubForwarding.h"
#import "proxy/WKRScript.h"

// The methods go through the JavaScript object of the node in the WebKit runner (proxy/WKRScript).
@implementation DOMDocument

- (DOMElement *)documentElement {
    return WKRDOMGet(self, @"documentElement");
}

- (DOMHTMLElement *)body {
    return WKRDOMGet(self, @"body");
}

- (NSString *)title {
    return WKRDOMGet(self, @"title");
}

- (void)setTitle:(NSString *)value {
    WKRDOMSet(self, @"title", value);
}

- (DOMElement *)getElementById:(NSString *)elementId {
    return WKRDOMCall(self, @"getElementById", [NSArray arrayWithObjects:(elementId ? (id)elementId : (id)[NSNull null]), nil]);
}

- (DOMNodeList *)getElementsByTagName:(NSString *)tagName {
    return WKRDOMCall(self, @"getElementsByTagName", [NSArray arrayWithObjects:(tagName ? (id)tagName : (id)[NSNull null]), nil]);
}

- (DOMElement *)createElement:(NSString *)tagName {
    return WKRDOMCall(self, @"createElement", [NSArray arrayWithObjects:(tagName ? (id)tagName : (id)[NSNull null]), nil]);
}

- (DOMNode *)createTextNode:(NSString *)data {
    return WKRDOMCall(self, @"createTextNode", [NSArray arrayWithObjects:(data ? (id)data : (id)[NSNull null]), nil]);
}

- (DOMElement *)querySelector:(NSString *)selectors {
    return WKRDOMCall(self, @"querySelector", [NSArray arrayWithObjects:(selectors ? (id)selectors : (id)[NSNull null]), nil]);
}

- (DOMNodeList *)querySelectorAll:(NSString *)selectors {
    return WKRDOMCall(self, @"querySelectorAll", [NSArray arrayWithObjects:(selectors ? (id)selectors : (id)[NSNull null]), nil]);
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
