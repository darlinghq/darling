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

#import "WKStoreInternal.h"
#import <objc/runtime.h>

static char displayNameKey, typesKey, domainsKey;

@implementation WKWebsiteDataRecord

- (instancetype)_initWithDisplayName:(NSString *)name types:(NSSet<NSString *> *)types cookieDomains:(NSSet<NSString *> *)domains {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &displayNameKey, name, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &typesKey, types, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &domainsKey, domains, OBJC_ASSOCIATION_COPY_NONATOMIC);
    }
    return self;
}

- (NSString *)displayName { return objc_getAssociatedObject(self, &displayNameKey); }
- (NSSet<NSString *> *)dataTypes { return objc_getAssociatedObject(self, &typesKey); }
- (NSSet<NSString *> *)cookieDomains { return objc_getAssociatedObject(self, &domainsKey); }

@end
