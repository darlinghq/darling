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

#import <WebKit/DOMNode.h>
#import "WKStubForwarding.h"
#import "proxy/WKRScript.h"

// The methods go through the JavaScript object of the node in the WebKit runner (proxy/WKRScript).
@implementation DOMNode

- (NSString *)nodeName {
    return WKRDOMGet(self, @"nodeName");
}

- (NSString *)nodeValue {
    return WKRDOMGet(self, @"nodeValue");
}

- (void)setNodeValue:(NSString *)value {
    WKRDOMSet(self, @"nodeValue", value);
}

- (unsigned short)nodeType {
    return [WKRDOMGet(self, @"nodeType") unsignedShortValue];
}

- (NSString *)textContent {
    return WKRDOMGet(self, @"textContent");
}

- (void)setTextContent:(NSString *)value {
    WKRDOMSet(self, @"textContent", value);
}

- (DOMNode *)parentNode {
    return WKRDOMGet(self, @"parentNode");
}

- (DOMNodeList *)childNodes {
    return WKRDOMGet(self, @"childNodes");
}

- (DOMNode *)firstChild {
    return WKRDOMGet(self, @"firstChild");
}

- (DOMNode *)lastChild {
    return WKRDOMGet(self, @"lastChild");
}

- (DOMNode *)previousSibling {
    return WKRDOMGet(self, @"previousSibling");
}

- (DOMNode *)nextSibling {
    return WKRDOMGet(self, @"nextSibling");
}

- (DOMDocument *)ownerDocument {
    return WKRDOMGet(self, @"ownerDocument");
}

- (BOOL)hasChildNodes {
    return [WKRDOMCall(self, @"hasChildNodes", nil) boolValue];
}

- (DOMNode *)appendChild:(DOMNode *)child {
    return WKRDOMCall(self, @"appendChild", [NSArray arrayWithObjects:(child ? (id)child : (id)[NSNull null]), nil]);
}

- (DOMNode *)removeChild:(DOMNode *)child {
    return WKRDOMCall(self, @"removeChild", [NSArray arrayWithObjects:(child ? (id)child : (id)[NSNull null]), nil]);
}

- (DOMNode *)insertBefore:(DOMNode *)child refChild:(DOMNode *)refChild {
    return WKRDOMCall(self, @"insertBefore", [NSArray arrayWithObjects:(child ? (id)child : (id)[NSNull null]), (refChild ? (id)refChild : (id)[NSNull null]), nil]);
}

- (DOMNode *)replaceChild:(DOMNode *)child oldChild:(DOMNode *)oldChild {
    return WKRDOMCall(self, @"replaceChild", [NSArray arrayWithObjects:(child ? (id)child : (id)[NSNull null]), (oldChild ? (id)oldChild : (id)[NSNull null]), nil]);
}

- (DOMNode *)cloneNode:(BOOL)deep {
    return WKRDOMCall(self, @"cloneNode", [NSArray arrayWithObjects:[NSNumber numberWithBool:deep], nil]);
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
