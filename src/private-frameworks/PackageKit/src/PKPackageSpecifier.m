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

#import <PackageKit/PackageKit.h>
#import <darling-stub-forwarding.h>

@implementation PKPackageSpecifier

@synthesize package = _package;
@synthesize prefixPath = _prefixPath;

- (instancetype)initWithPackage:(id)package
{
    if ((self = [super init])) {
        _package = package;
    }
    return self;
}

- (NSString *)packagePath
{
    id package = _package;

    if ([package isKindOfClass:[NSString class]]) {
        return package;
    }
    if ([package isKindOfClass:[NSURL class]]) {
        return [package isFileURL] ? [package path] : nil;
    }
    if ([package isKindOfClass:[PKPackage class]]) {
        NSURL *url = [package url];
        return [url isFileURL] ? [url path] : nil;
    }
    return nil;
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
