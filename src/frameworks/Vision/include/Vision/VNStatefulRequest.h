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

#import <Vision/VNImageBasedRequest.h>
#import <CoreMedia/CMTime.h>

NS_ASSUME_NONNULL_BEGIN

// The base of the requests that build on the frames they have seen. Only its subclasses are used.
API_AVAILABLE(macos(11.0))
@interface VNStatefulRequest : VNImageBasedRequest {
    CMTime _frameAnalysisSpacing;
}

- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing
    completionHandler:(nullable VNRequestCompletionHandler)completionHandler;

@property (nonatomic, readonly) NSInteger minimumLatencyFrameCount;
@property (nonatomic, readonly) CMTime frameAnalysisSpacing;

@end

NS_ASSUME_NONNULL_END
