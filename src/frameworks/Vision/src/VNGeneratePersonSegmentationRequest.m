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

#import <Vision/VNGeneratePersonSegmentationRequest.h>

@implementation VNGeneratePersonSegmentationRequest

@synthesize qualityLevel = _qualityLevel;
@synthesize outputPixelFormat = _outputPixelFormat;
// The inherited getter returns nil.
@dynamic results;

// The defaults are the documented ones; macOS 26.7.3 also stores any value that is set.
- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing
    completionHandler:(VNRequestCompletionHandler)completionHandler
{
    if ((self = [super initWithFrameAnalysisSpacing: frameAnalysisSpacing completionHandler: completionHandler])) {
        _qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelAccurate;
        _outputPixelFormat = kCVPixelFormatType_OneComponent8;
    }
    return self;
}

// The pixel formats the documentation lists as valid.
- (NSArray<NSNumber *> *)supportedOutputPixelFormatsAndReturnError:(NSError **)error
{
    return @[ @(kCVPixelFormatType_OneComponent8), @(kCVPixelFormatType_OneComponent16Half),
        @(kCVPixelFormatType_OneComponent32Float) ];
}

- (id)copyWithZone:(NSZone *)zone
{
    VNGeneratePersonSegmentationRequest *copy = [super copyWithZone: zone];
    if (copy) {
        copy->_qualityLevel = _qualityLevel;
        copy->_outputPixelFormat = _outputPixelFormat;
    }
    return copy;
}

@end
