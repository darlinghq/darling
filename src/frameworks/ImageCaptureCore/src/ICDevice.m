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

#import "ICScannerPrivate.h"
#import <darling-stub-forwarding.h>

// Value observed on macOS 26 by printing the public constant (rung 4).
ICDeviceTransport const ICTransportTypeMassStorage = @"ICTransportTypeMassStorage";
// The documentation gives no string values; macOS 26.7.3 and 10.14.4 report the symbol name for each of these, as for
// ICTransportTypeMassStorage above (black-box observation). Test: tests/src/imagecapturecore_constants.m
ICDeviceTransport const ICTransportTypeUSB = @"ICTransportTypeUSB";
ICDeviceTransport const ICTransportTypeBluetooth = @"ICTransportTypeBluetooth";
ICDeviceTransport const ICTransportTypeTCPIP = @"ICTransportTypeTCPIP";
ICDeviceStatus const ICStatusNotificationKey = @"ICStatusNotificationKey";
ICDeviceStatus const ICLocalizedStatusNotificationKey = @"ICLocalizedStatusNotificationKey";
// macOS 10.14.4 does not export the constant and the documentation gives no string; the value is what macOS 26.7.3
// reports (black-box observation).
NSString* const ICErrorDomain = @"com.apple.ImageCaptureCore";

NSError *ICError(ICReturnCode code, NSString *description)
{
    return [NSError errorWithDomain:ICErrorDomain code:code
        userInfo:@{ NSLocalizedDescriptionKey: description }];
}

@implementation ICDevice

@synthesize delegate = _delegate;
@synthesize type = _type;
@synthesize name = _name;
@synthesize UUIDString = _UUIDString;
@synthesize transportType = _transportType;
@synthesize locationDescription = _locationDescription;
@synthesize hasOpenSession = _hasOpenSession;

- (void)setType:(ICDeviceType)type name:(NSString *)name UUID:(NSString *)uuid
    transport:(ICDeviceTransport)transport location:(NSString *)location
{
    _type = type;
    _name = [name copy];
    _UUIDString = [uuid copy];
    _transportType = [transport copy];
    _locationDescription = [location copy];
}

- (void)dealloc
{
    [_name release];
    [_UUIDString release];
    [_transportType release];
    [_locationDescription release];
    [_userData release];
    [super dealloc];
}

- (NSString *)persistentIDString
{
    return _UUIDString;
}

- (NSString *)serialNumberString
{
    return nil;
}

- (NSArray *)capabilities
{
    return @[];
}

- (NSMutableDictionary *)userData
{
    if (!_userData) {
        _userData = [[NSMutableDictionary alloc] init];
    }
    return _userData;
}

- (BOOL)isRemote
{
    return NO;
}

// Implemented by the kinds of devices.
- (void)requestOpenSession
{
}

- (void)requestCloseSession
{
}

// Members of the public class that are not implemented answer through the placeholder forwarding.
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
