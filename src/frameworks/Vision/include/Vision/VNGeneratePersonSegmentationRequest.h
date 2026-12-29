/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <Vision/VNStatefulRequest.h>
#import <CoreVideo/CVPixelBuffer.h>

@class VNPixelBufferObservation;

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, VNGeneratePersonSegmentationRequestQualityLevel) {
    VNGeneratePersonSegmentationRequestQualityLevelAccurate = 0,
    VNGeneratePersonSegmentationRequestQualityLevelBalanced,
    VNGeneratePersonSegmentationRequestQualityLevelFast,
} NS_SWIFT_NAME(VNGeneratePersonSegmentationRequest.QualityLevel);

API_AVAILABLE(macos(12.0))
static const NSUInteger VNGeneratePersonSegmentationRequestRevision1 = 1;

// Darling has no segmentation model: performing the request fails with VNErrorNotImplemented.
API_AVAILABLE(macos(12.0))
@interface VNGeneratePersonSegmentationRequest : VNStatefulRequest {
    VNGeneratePersonSegmentationRequestQualityLevel _qualityLevel;
    OSType _outputPixelFormat;
}

@property (nonatomic, assign, readwrite) VNGeneratePersonSegmentationRequestQualityLevel qualityLevel;
@property (nonatomic, assign, readwrite) OSType outputPixelFormat;
@property (nonatomic, copy, readonly, nullable) NSArray<VNPixelBufferObservation *> *results;

- (nullable NSArray<NSNumber *> *)supportedOutputPixelFormatsAndReturnError:(NSError **)error API_AVAILABLE(macos(15.0));

@end

NS_ASSUME_NONNULL_END
