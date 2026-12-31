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

#include <Foundation/Foundation.h>
#import <CoreMedia/CMFormatDescription.h>
#import <AVFoundation/AVMediaFormat.h>

#import <AVFoundation/AVCaptureDevice.h>

@class AVCaptureInput;

@interface AVCaptureInputPort : NSObject

@property(nonatomic, readonly) AVCaptureInput * _Nonnull input;
@property(nonatomic, readonly) AVMediaType _Nonnull mediaType;
@property(nonatomic, readonly, nullable) CMFormatDescriptionRef formatDescription;
@property(nonatomic, getter=isEnabled) BOOL enabled;

@property(nonatomic, readonly, nullable) AVCaptureDeviceType sourceDeviceType API_AVAILABLE(ios(13.0), macCatalyst(14.0), tvos(17.0)) API_UNAVAILABLE(macos, visionos) API_UNAVAILABLE(watchos);
@property(nonatomic, readonly) AVCaptureDevicePosition sourceDevicePosition API_AVAILABLE(ios(13.0), macCatalyst(14.0), tvos(17.0)) API_UNAVAILABLE(macos, visionos) API_UNAVAILABLE(watchos);

@end
