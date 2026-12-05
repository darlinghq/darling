/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <CoreSimulator/SimServiceContext.h>
#import <CoreSimulator/SimDeviceSet.h>
#import <darling-stub-forwarding.h>

@implementation SimServiceContext

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    if (error != nil) {
        *error = [NSError errorWithDomain: @"CoreSimulatorErrorDomain"
                                     code: 1
                                 userInfo: @{
            NSLocalizedDescriptionKey: @"The iOS Simulator isn't available on Darling."
        }];
    }
    static SimServiceContext *shared = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        shared = [[SimServiceContext alloc] init];
    });
    return shared;
}

- (NSArray *)supportedDeviceTypes
{
    return @[];
}

- (NSArray *)supportedRuntimes
{
    return @[];
}

- (NSDictionary *)supportedDeviceTypesByIdentifier
{
    return @{};
}

- (NSDictionary *)supportedRuntimesByIdentifier
{
    return @{};
}

- (NSArray *)allDeviceSets
{
    return @[];
}

- (NSArray *)allDeviceSetsWithError:(NSError **)error
{
    if (error != NULL) {
        *error = nil;
    }
    return @[];
}

- (SimDeviceSet *)defaultDeviceSetWithError:(NSError **)error
{
    if (error != NULL) {
        *error = nil;
    }
    static SimDeviceSet *sharedSet = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        sharedSet = [[SimDeviceSet alloc] init];
    });
    return sharedSet;
}

- (SimDeviceSet *)deviceSetWithPath:(NSString *)setPath error:(NSError **)error
{
    (void)setPath;
    return [self defaultDeviceSetWithError:error];
}

+ (instancetype)serviceContextForDeveloperDir: (NSString*)developerDir error: (NSError**)error
{
    return [self sharedServiceContextForDeveloperDir: developerDir error: error];
}

@end
