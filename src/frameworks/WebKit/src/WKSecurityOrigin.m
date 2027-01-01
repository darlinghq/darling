/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import "WKNavigationValues.h"
#import <objc/runtime.h>

static char schemeKey, hostKey, portKey;

@implementation WKSecurityOrigin

- (instancetype)_initWithURL:(NSURL *)URL {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &schemeKey, URL.scheme.lowercaseString ?: @"", OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &hostKey, URL.host.lowercaseString ?: @"", OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &portKey, URL.port, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (NSString *)protocol { return objc_getAssociatedObject(self, &schemeKey); }
- (NSString *)host { return objc_getAssociatedObject(self, &hostKey); }
- (NSInteger)port { return [objc_getAssociatedObject(self, &portKey) integerValue]; }

@end
