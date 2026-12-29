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

@implementation VNStatefulRequest

@synthesize frameAnalysisSpacing = _frameAnalysisSpacing;

// The spacing and the frame count of a request that analyzes every frame by itself
// (black-box, macOS 26.7.3, the person segmentation request).
- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing
    completionHandler:(VNRequestCompletionHandler)completionHandler
{
    if ((self = [super initWithCompletionHandler: completionHandler])) {
        _frameAnalysisSpacing = frameAnalysisSpacing;
    }
    return self;
}

- (instancetype)initWithCompletionHandler:(VNRequestCompletionHandler)completionHandler
{
    return [self initWithFrameAnalysisSpacing: CMTimeMake(0, 1) completionHandler: completionHandler];
}

- (NSInteger)minimumLatencyFrameCount
{
    return 1;
}

- (id)copyWithZone:(NSZone *)zone
{
    VNStatefulRequest *copy = [super copyWithZone: zone];
    if (copy) {
        copy->_frameAnalysisSpacing = _frameAnalysisSpacing;
    }
    return copy;
}

@end
