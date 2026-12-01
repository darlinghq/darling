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

#import <ImageCaptureCore/ICDevice.h>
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

@implementation ICDevice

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
