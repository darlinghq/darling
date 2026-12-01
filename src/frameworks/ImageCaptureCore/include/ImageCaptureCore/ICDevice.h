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

#include <Foundation/Foundation.h>

typedef NSString* ICDeviceTransport;

extern const ICDeviceTransport ICTransportTypeMassStorage;
extern const ICDeviceTransport ICTransportTypeUSB;
extern const ICDeviceTransport ICTransportTypeBluetooth;
extern const ICDeviceTransport ICTransportTypeTCPIP;

typedef NSString* ICDeviceStatus;

// Keys of the status dictionary that -device:didReceiveStatusInformation: receives.
extern const ICDeviceStatus ICStatusNotificationKey;
extern const ICDeviceStatus ICLocalizedStatusNotificationKey;

@interface ICDevice : NSObject

@end
