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

#import <Foundation/Foundation.h>
#import <WebKit/WKFindConfiguration.h>
#import <WebKit/WKFindResult.h>
#import <objc/runtime.h>

static char backwardsKey, caseSensitiveKey, noWrapKey, matchFoundKey;

@implementation WKFindConfiguration

- (BOOL)backwards { return [objc_getAssociatedObject(self, &backwardsKey) boolValue]; }
- (void)setBackwards:(BOOL)value {
    objc_setAssociatedObject(self, &backwardsKey, [NSNumber numberWithBool:value], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (BOOL)caseSensitive { return [objc_getAssociatedObject(self, &caseSensitiveKey) boolValue]; }
- (void)setCaseSensitive:(BOOL)value {
    objc_setAssociatedObject(self, &caseSensitiveKey, [NSNumber numberWithBool:value], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (BOOL)wraps { return ![objc_getAssociatedObject(self, &noWrapKey) boolValue]; }
- (void)setWraps:(BOOL)value {
    objc_setAssociatedObject(self, &noWrapKey, [NSNumber numberWithBool:!value], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (id)copyWithZone:(NSZone *)zone {
    WKFindConfiguration *copy = [[[self class] allocWithZone:zone] init];
    copy.backwards = self.backwards;
    copy.caseSensitive = self.caseSensitive;
    copy.wraps = self.wraps;
    return copy;
}

@end

@implementation WKFindResult

- (instancetype)_initWithMatchFound:(BOOL)found {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &matchFoundKey, [NSNumber numberWithBool:found], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (BOOL)matchFound { return [objc_getAssociatedObject(self, &matchFoundKey) boolValue]; }

@end
