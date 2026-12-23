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

#ifndef _DCDEVICE_H_
#define _DCDEVICE_H_

#import <Foundation/Foundation.h>
#import <DeviceCheck/DCError.h>

NS_ASSUME_NONNULL_BEGIN

// Device tokens come from Apple's service, which this system cannot use:
// isSupported is NO and token generation fails with DCErrorFeatureUnsupported.
@interface DCDevice : NSObject
@property (class, readonly) DCDevice *currentDevice;
@property (readonly, getter=isSupported) BOOL supported;
- (void)generateTokenWithCompletionHandler:(void (^)(NSData * _Nullable token, NSError * _Nullable error))completion;
@end

NS_ASSUME_NONNULL_END

#endif
