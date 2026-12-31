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

#import <AVFoundation/AVCaptureDevice.h>
#import <AVFoundation/AVCaptureDeviceFormat.h>
#import <darling-stub-forwarding.h>
#import "audio/DarlingAudioCapture.h"
#import "camera/DarlingCameraBackend.h"

@implementation AVCaptureDeviceFormat

- (CMFormatDescriptionRef)formatDescription
{
	return DarlingAudioFormatDescription(self) ?: [self darling_videoFormatDescription];
}

- (NSArray *)videoSupportedFrameRateRanges
{
	return DarlingAudioFormatDescription(self) ? [NSArray array] : [self darling_frameRateRanges];
}

// The cameras of the host deliver no wide color.
- (NSArray<NSNumber *> *)supportedColorSpaces {
    return DarlingAudioFormatDescription(self) ? [NSArray array] : @[ @(AVCaptureColorSpace_sRGB) ];
}

- (BOOL)isMultiCamSupported {
    return NO;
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
