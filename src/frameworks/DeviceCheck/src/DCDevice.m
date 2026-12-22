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

#import <DeviceCheck/DCDevice.h>
#import <dispatch/dispatch.h>

@implementation DCDevice

+ (DCDevice *)currentDevice {
    static DCDevice *device = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        device = [[DCDevice alloc] init];
    });
    return device;
}

- (BOOL)isSupported {
    return NO;
}

- (void)generateTokenWithCompletionHandler:(void (^)(NSData *, NSError *))completion {
    void (^handler)(NSData *, NSError *) = [completion copy];
    // Apple does not document which queue calls the handler.
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        handler(nil, [NSError errorWithDomain:DCErrorDomain code:DCErrorFeatureUnsupported userInfo:nil]);
        [handler release];
    });
}

@end
