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

#import <WebKit/WKPDFConfiguration.h>
#import "WKStubForwarding.h"

// 64-bit only, like on macOS.
// Test: tests/src/webkit_capture_configurations.m
#if __LP64__

@implementation WKPDFConfiguration

- (instancetype)init {
    if ((self = [super init]))
        _rect = CGRectNull;
    return self;
}

- (id)copyWithZone:(NSZone *)zone {
    WKPDFConfiguration *copy = [[[self class] allocWithZone:zone] init];
    copy.rect = _rect;
    copy.allowTransparentBackground = _allowTransparentBackground;
    return copy;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
