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
#import <PackageKit/PKPackageInfo.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

// Keep the instance layout used by clients of the i386 Objective-C runtime.
static char identifierKey;
static char versionKey;

@implementation PKPackageInfo

- (instancetype)initWithIdentifier:(NSString *)identifier version:(NSString *)version
{
    self = [super init];
    if (self) {
        objc_setAssociatedObject(self, &identifierKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &versionKey, version, OBJC_ASSOCIATION_COPY_NONATOMIC);
    }
    return self;
}

- (NSString *)identifier
{
    return objc_getAssociatedObject(self, &identifierKey);
}

- (NSString *)version
{
    return objc_getAssociatedObject(self, &versionKey);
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
