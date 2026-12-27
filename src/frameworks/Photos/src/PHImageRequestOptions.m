/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Photos/PHImageRequestOptions.h>
#import <darling-stub-forwarding.h>

// The 32-bit runtime needs the instance variables declared.
@implementation PHImageRequestOptions {
    PHImageRequestOptionsVersion _version;
    PHImageRequestOptionsDeliveryMode _deliveryMode;
    PHImageRequestOptionsResizeMode _resizeMode;
    CGRect _normalizedCropRect;
    BOOL _networkAccessAllowed;
    BOOL _synchronous;
    PHAssetImageProgressHandler _progressHandler;
}

@synthesize version = _version;
@synthesize deliveryMode = _deliveryMode;
@synthesize resizeMode = _resizeMode;
@synthesize normalizedCropRect = _normalizedCropRect;
@synthesize networkAccessAllowed = _networkAccessAllowed;
@synthesize synchronous = _synchronous;
@synthesize progressHandler = _progressHandler;

- (instancetype)init
{
    if ((self = [super init])) {
        _version = PHImageRequestOptionsVersionCurrent;
        _deliveryMode = PHImageRequestOptionsDeliveryModeOpportunistic;
        _resizeMode = PHImageRequestOptionsResizeModeFast;
        _normalizedCropRect = (CGRect){{0.0, 0.0}, {0.0, 0.0}};
        _networkAccessAllowed = NO;
        _synchronous = NO;
    }
    return self;
}

- (void)dealloc
{
    [_progressHandler release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    PHImageRequestOptions *copy = [[[self class] allocWithZone:zone] init];
    copy.version = _version;
    copy.deliveryMode = _deliveryMode;
    copy.resizeMode = _resizeMode;
    copy.normalizedCropRect = _normalizedCropRect;
    copy.networkAccessAllowed = _networkAccessAllowed;
    copy.synchronous = _synchronous;
    copy.progressHandler = _progressHandler;
    return copy;
}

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
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
