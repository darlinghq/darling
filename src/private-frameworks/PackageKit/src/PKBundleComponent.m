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

// Keep the Objective-C instance layout intact on the i386 runtime.
static char identifierKey;
static char pathKey;
static char versionKey;

@implementation PKBundleComponent

- (instancetype)initWithAttributes:(NSDictionary *)attributes
{
    self = [super init];
    if (self) {
        NSString *path = attributes[@"path"];
        if ([path hasPrefix:@"./"])
            path = [path substringFromIndex:2];
        else if ([path hasPrefix:@"/"])
            path = [path substringFromIndex:1];

        objc_setAssociatedObject(self, &identifierKey, attributes[@"id"], OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &pathKey, path, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &versionKey,
            [[PKBundleComponentVersion alloc] initWithAttributes:attributes], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (NSString *)identifier
{
    return objc_getAssociatedObject(self, &identifierKey);
}

- (NSString *)bundlePath
{
    return objc_getAssociatedObject(self, &pathKey);
}

- (PKBundleComponentVersion *)bundleVersion
{
    return objc_getAssociatedObject(self, &versionKey);
}

- (NSString *)version
{
    return self.bundleVersion.combinedVersionString;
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
