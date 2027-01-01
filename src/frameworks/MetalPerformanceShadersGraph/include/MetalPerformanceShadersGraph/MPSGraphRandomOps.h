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

#ifndef MPSGraphRandomOps_h
#define MPSGraphRandomOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(uint64_t, MPSGraphRandomDistribution) {
    MPSGraphRandomDistributionUniform = 0,
    MPSGraphRandomDistributionNormal = 1,
    MPSGraphRandomDistributionTruncatedNormal = 2,
} MPS_ENUM_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));

typedef NS_ENUM(uint64_t, MPSGraphRandomNormalSamplingMethod) {
    MPSGraphRandomNormalSamplingInvCDF = 0,
    MPSGraphRandomNormalSamplingBoxMuller = 1,
} MPS_ENUM_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphRandomOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphRandomDistribution _distribution;
    MPSDataType _dataType;
    float _min, _max, _mean, _standardDeviation;
    NSInteger _minInteger, _maxInteger;
    MPSGraphRandomNormalSamplingMethod _samplingMethod;
}

@property (readwrite, nonatomic) MPSGraphRandomDistribution distribution;
@property (readwrite, nonatomic) MPSDataType dataType;
@property (readwrite, nonatomic) float min;
@property (readwrite, nonatomic) float max;
@property (readwrite, nonatomic) NSInteger minInteger;
@property (readwrite, nonatomic) NSInteger maxInteger;
@property (readwrite, nonatomic) float mean;
@property (readwrite, nonatomic) float standardDeviation;
@property (readwrite, nonatomic) MPSGraphRandomNormalSamplingMethod samplingMethod;

+ (nullable MPSGraphRandomOpDescriptor *)descriptorWithDistribution:(MPSGraphRandomDistribution)distribution
                                                           dataType:(MPSDataType)dataType;

@end

@interface MPSGraph (RandomOps)

- (MPSGraphTensor *)randomPhiloxStateTensorWithSeed:(NSUInteger)seed name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomPhiloxStateTensorWithCounterLow:(NSUInteger)counterLow counterHigh:(NSUInteger)counterHigh key:(NSUInteger)key name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomTensorWithShape:(MPSShape *)shape descriptor:(MPSGraphRandomOpDescriptor *)descriptor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomTensorWithShape:(MPSShape *)shape descriptor:(MPSGraphRandomOpDescriptor *)descriptor seed:(NSUInteger)seed name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (NSArray<MPSGraphTensor *> *)randomTensorWithShape:(MPSShape *)shape descriptor:(MPSGraphRandomOpDescriptor *)descriptor stateTensor:(MPSGraphTensor *)state name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomUniformTensorWithShape:(MPSShape *)shape name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomUniformTensorWithShape:(MPSShape *)shape seed:(NSUInteger)seed name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (NSArray<MPSGraphTensor *> *)randomUniformTensorWithShape:(MPSShape *)shape stateTensor:(MPSGraphTensor *)state name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor descriptor:(MPSGraphRandomOpDescriptor *)descriptor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor descriptor:(MPSGraphRandomOpDescriptor *)descriptor seed:(NSUInteger)seed name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (NSArray<MPSGraphTensor *> *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor descriptor:(MPSGraphRandomOpDescriptor *)descriptor stateTensor:(MPSGraphTensor *)state name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor seed:(NSUInteger)seed name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (NSArray<MPSGraphTensor *> *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor stateTensor:(MPSGraphTensor *)state name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)dropoutTensor:(MPSGraphTensor *)tensor rate:(double)rate name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)dropoutTensor:(MPSGraphTensor *)tensor rateTensor:(MPSGraphTensor *)rate name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphRandomOps_h */
