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

#import <WebKit/DOMHTMLInputElement.h>
#import "WKStubForwarding.h"
#import "proxy/WKRScript.h"

// The methods go through the JavaScript object of the node in the WebKit runner (proxy/WKRScript).
@implementation DOMHTMLInputElement

- (NSString *)value {
    return WKRDOMGet(self, @"value");
}

- (void)setValue:(NSString *)value {
    WKRDOMSet(self, @"value", value);
}

- (BOOL)checked {
    return [WKRDOMGet(self, @"checked") boolValue];
}

- (void)setChecked:(BOOL)checked {
    WKRDOMSet(self, @"checked", [NSNumber numberWithBool:checked]);
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
