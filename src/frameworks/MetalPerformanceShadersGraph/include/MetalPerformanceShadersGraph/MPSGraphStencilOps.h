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

#ifndef MPSGraphStencilOps_h
#define MPSGraphStencilOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphStencilOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphReductionMode _reductionMode;
    MPSShape *_offsets;
    MPSShape *_strides;
    MPSShape *_dilationRates;
    MPSShape *_explicitPadding;
    MPSGraphPaddingMode _boundaryMode;
    MPSGraphPaddingStyle _paddingStyle;
    float _paddingConstant;
}

@property (nonatomic, readwrite) MPSGraphReductionMode reductionMode;
@property (nonatomic, copy, readwrite) MPSShape * offsets;
@property (nonatomic, copy, readwrite) MPSShape * strides;
@property (nonatomic, copy, readwrite) MPSShape * dilationRates;
@property (nonatomic, copy, readwrite) MPSShape * explicitPadding;
@property (nonatomic, readwrite) MPSGraphPaddingMode boundaryMode;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) float paddingConstant;

+ (instancetype)descriptorWithExplicitPadding:(MPSShape *)explicitPadding;

+ (instancetype)descriptorWithOffsets:(MPSShape *)offsets
                      explicitPadding:(MPSShape *)explicitPadding;

+ (instancetype)descriptorWithPaddingStyle:(MPSGraphPaddingStyle)paddingStyle;

+ (instancetype)descriptorWithReductionMode:(MPSGraphReductionMode)reductionMode
                                    offsets:(MPSShape *)offsets
                                    strides:(MPSShape *)strides
                              dilationRates:(MPSShape *)dilationRates
                            explicitPadding:(MPSShape *)explicitPadding
                               boundaryMode:(MPSGraphPaddingMode)boundaryMode
                               paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                            paddingConstant:(float)paddingConstant;

@end

@interface MPSGraph (StencilOps)

- (MPSGraphTensor *)stencilWithSourceTensor:(MPSGraphTensor *)source
                              weightsTensor:(MPSGraphTensor *)weights
                                 descriptor:(MPSGraphStencilOpDescriptor *)descriptor
                                       name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphStencilOps_h */
