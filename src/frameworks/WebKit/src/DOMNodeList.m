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

#import <WebKit/DOMNodeList.h>
#import "WKStubForwarding.h"
#import "proxy/WKRScript.h"

// The methods go through the JavaScript object of the node in the WebKit runner (proxy/WKRScript).
@implementation DOMNodeList

- (unsigned)length {
    return [WKRDOMGet(self, @"length") unsignedIntValue];
}

- (DOMNode *)item:(unsigned)index {
    return WKRDOMCall(self, @"item", [NSArray arrayWithObjects:[NSNumber numberWithUnsignedInt:index], nil]);
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
