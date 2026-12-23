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

#import <CoreVideo/CVPixelBuffer.h>
#import <Vision/VNObservation.h>

@class VNImageRequestHandler;

NS_ASSUME_NONNULL_BEGIN

// No request produces one of these on Darling; the class exists for programs that name it.
API_AVAILABLE(macos(14.0))
@interface VNInstanceMaskObservation : VNObservation

// NULL here: there is no mask.
@property (nonatomic, assign, readonly) CVPixelBufferRef instanceMask;
@property (nonatomic, copy, readonly) NSIndexSet *allInstances;

- (nullable CVPixelBufferRef)generateMaskedImageOfInstances:(NSIndexSet *)instances
                                         fromRequestHandler:(VNImageRequestHandler *)requestHandler
                                   croppedToInstancesExtent:(BOOL)cropResult
                                                      error:(NSError **)error CF_RETURNS_RETAINED;
- (nullable CVPixelBufferRef)generateMaskForInstances:(NSIndexSet *)instances
                                                error:(NSError **)error CF_RETURNS_RETAINED;
- (nullable CVPixelBufferRef)generateScaledMaskForImageForInstances:(NSIndexSet *)instances
                                                 fromRequestHandler:(VNImageRequestHandler *)requestHandler
                                                              error:(NSError **)error CF_RETURNS_RETAINED;

@end

NS_ASSUME_NONNULL_END
