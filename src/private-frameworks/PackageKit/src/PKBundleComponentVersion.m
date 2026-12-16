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

#import <Foundation/Foundation.h>
#import <PackageKit/PackageKit.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PKPackageMetadata.h"

#include <limits.h>
#include <stdlib.h>

// Keep the Objective-C instance layout intact on the i386 runtime.
static char attributesKey;

static NSString *NormalizeBundleVersion(NSString *version)
{
    if (version.length == 0)
        return nil;

    // Native PackageKit reports three integer components and stops at a suffix.
    // The original version attributes remain available through attributeDictionary.
    const char *cursor = version.UTF8String;
    unsigned parts[3] = {0};
    for (unsigned index = 0; cursor && index < 3; ++index) {
        if (*cursor >= '0' && *cursor <= '9') {
            char *end;
            unsigned long long value = strtoull(cursor, &end, 10);
            parts[index] = value > INT_MAX ? INT_MAX : (unsigned)value;
            cursor = end;
        }
        if (*cursor != '.')
            break;
        ++cursor;
    }
    return [NSString stringWithFormat:@"%u.%u.%u", parts[0], parts[1], parts[2]];
}

@implementation PKBundleComponentVersion

- (instancetype)initWithAttributes:(NSDictionary *)attributes
{
    self = [super init];
    if (self) {
        NSArray *keys = @[@"CFBundleShortVersionString", @"CFBundleVersion", @"SourceVersion", @"BuildVersion"];
        NSMutableDictionary *versions = [NSMutableDictionary dictionary];
        for (NSString *key in keys) {
            if (attributes[key])
                versions[key] = attributes[key];
        }
        objc_setAssociatedObject(self, &attributesKey, versions, OBJC_ASSOCIATION_COPY_NONATOMIC);
    }
    return self;
}

- (NSString *)shortVersionString
{
    return NormalizeBundleVersion([objc_getAssociatedObject(self, &attributesKey) objectForKey:@"CFBundleShortVersionString"]);
}

- (NSString *)bundleVersion
{
    return NormalizeBundleVersion([objc_getAssociatedObject(self, &attributesKey) objectForKey:@"CFBundleVersion"]);
}

- (NSString *)sourceVersion
{
    return [objc_getAssociatedObject(self, &attributesKey) objectForKey:@"SourceVersion"];
}

- (NSString *)buildVersion
{
    return [objc_getAssociatedObject(self, &attributesKey) objectForKey:@"BuildVersion"];
}

- (NSString *)combinedVersionString
{
    return [NSString stringWithFormat:@"%@-%@-%@", self.shortVersionString ?: @"*",
        self.bundleVersion ?: @"*", self.sourceVersion ?: @"*"];
}

- (NSDictionary *)attributeDictionary
{
    NSMutableDictionary *attributes = [objc_getAssociatedObject(self, &attributesKey) mutableCopy];
    [attributes removeObjectForKey:@"BuildVersion"];
    return [attributes copy];
}

- (NSString *)description
{
    return [NSString stringWithFormat:@"PKBundleComponentVersion <%@>", self.combinedVersionString];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
