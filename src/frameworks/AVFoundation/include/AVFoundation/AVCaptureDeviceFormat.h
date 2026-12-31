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

@class AVFrameRateRange;

@interface AVCaptureDeviceFormat : NSObject

@property(nonatomic, readonly) CMFormatDescriptionRef _Nonnull formatDescription;
@property(nonatomic, readonly) NSArray<AVFrameRateRange *> * _Nonnull videoSupportedFrameRateRanges;

// AVCaptureColorSpace values, narrowest first.
@property (nonatomic, readonly) NSArray<NSNumber *> *supportedColorSpaces NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, getter=isMultiCamSupported) BOOL multiCamSupported;

@end
