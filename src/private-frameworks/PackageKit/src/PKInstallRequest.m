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

@implementation PKInstallRequest

@synthesize packages = _packages;
@synthesize destination = _destination;
@synthesize minimumRequiredTrustLevel = _minimumRequiredTrustLevel;

+ (instancetype)requestWithPackages:(NSArray<PKPackageSpecifier *> *)packages destination:(id)destination
{
    PKInstallRequest *request = [[self alloc] init];

    request->_packages = [packages copy];
    request->_destination = destination;
    return request;
}

- (NSString *)destinationPath
{
    id destination = _destination;

    if ([destination isKindOfClass:[NSURL class]]) {
        return [destination path];
    }
    return [destination isKindOfClass:[NSString class]] ? destination : nil;
}

- (BOOL)authorizeForRight:(NSString *)right allowingInteraction:(BOOL)allowInteraction
{
    return YES;
}

- (BOOL)evaluateTrustReturningError:(NSError **)error
{
    return YES;
}

- (BOOL)performPreflightCheckReturningError:(NSError **)error
{
    BOOL isDirectory = NO;
    NSString *destination = self.destinationPath;

    if (destination == nil || ![[NSFileManager defaultManager] fileExistsAtPath:destination isDirectory:&isDirectory] || !isDirectory) {
        if (error) {
            *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileNoSuchFileError
                                     userInfo:@{NSLocalizedDescriptionKey: @"The install destination does not exist."}];
        }
        return NO;
    }
    for (PKPackageSpecifier *specifier in _packages) {
        NSString *path = specifier.packagePath;

        if (path == nil || ![[NSFileManager defaultManager] isReadableFileAtPath:path]) {
            if (error) {
                *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadNoSuchFileError
                                         userInfo:@{NSLocalizedDescriptionKey: [NSString stringWithFormat:@"The package %@ cannot be read.", specifier.package]}];
            }
            return NO;
        }
    }
    return YES;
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
