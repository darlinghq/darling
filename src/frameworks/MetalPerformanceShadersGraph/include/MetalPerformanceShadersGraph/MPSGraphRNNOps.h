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

#ifndef MPSGraphRNNOps_h
#define MPSGraphRNNOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(NSUInteger, MPSGraphRNNActivation) {
    MPSGraphRNNActivationNone = 0,
    MPSGraphRNNActivationRelu = 1,
    MPSGraphRNNActivationTanh = 2,
    MPSGraphRNNActivationSigmoid = 3,
    MPSGraphRNNActivationHardSigmoid = 4,
} MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4))
@interface MPSGraphSingleGateRNNDescriptor : MPSGraphObject <NSCopying>
{
@private
    BOOL _reverse;
    BOOL _bidirectional;
    BOOL _training;
    MPSGraphRNNActivation _activation;
}
@property (nonatomic, readwrite) BOOL reverse;
@property (nonatomic, readwrite) BOOL bidirectional;
@property (nonatomic, readwrite) BOOL training;
@property (nonatomic, readwrite) MPSGraphRNNActivation activation;
+ (nullable instancetype)descriptor;
@end

MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4))
@interface MPSGraphLSTMDescriptor : MPSGraphObject <NSCopying>
{
@private
    BOOL _reverse;
    BOOL _bidirectional;
    BOOL _produceCell;
    BOOL _training;
    BOOL _forgetGateLast;
    MPSGraphRNNActivation _inputGateActivation;
    MPSGraphRNNActivation _forgetGateActivation;
    MPSGraphRNNActivation _cellGateActivation;
    MPSGraphRNNActivation _outputGateActivation;
    MPSGraphRNNActivation _activation;
}
@property (nonatomic, readwrite) BOOL reverse;
@property (nonatomic, readwrite) BOOL bidirectional;
@property (nonatomic, readwrite) BOOL produceCell;
@property (nonatomic, readwrite) BOOL training;
@property (nonatomic, readwrite) BOOL forgetGateLast;
@property (nonatomic, readwrite) MPSGraphRNNActivation inputGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation forgetGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation cellGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation outputGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation activation;
+ (nullable instancetype)descriptor;
@end

MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0))
@interface MPSGraphGRUDescriptor : MPSGraphObject <NSCopying>
{
@private
    BOOL _reverse;
    BOOL _bidirectional;
    BOOL _training;
    BOOL _resetGateFirst;
    MPSGraphRNNActivation _updateGateActivation;
    MPSGraphRNNActivation _resetGateActivation;
    MPSGraphRNNActivation _outputGateActivation;
    BOOL _flipZ;
    BOOL _resetAfter;
}
@property (nonatomic, readwrite) BOOL reverse;
@property (nonatomic, readwrite) BOOL bidirectional;
@property (nonatomic, readwrite) BOOL training;
@property (nonatomic, readwrite) BOOL resetGateFirst;
@property (nonatomic, readwrite) MPSGraphRNNActivation updateGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation resetGateActivation;
@property (nonatomic, readwrite) MPSGraphRNNActivation outputGateActivation;
@property (nonatomic, readwrite) BOOL flipZ;
@property (nonatomic, readwrite) BOOL resetAfter;
+ (nullable instancetype)descriptor;
@end

@interface MPSGraph (MPSGraphRNNOps)

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    peephole:(MPSGraphTensor * _Nullable)peephole
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    cellGradient:(MPSGraphTensor * _Nullable)cellGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    peephole:(MPSGraphTensor * _Nullable)peephole
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    secondaryBias:(MPSGraphTensor * _Nullable)secondaryBias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    secondaryBias:(MPSGraphTensor * _Nullable)secondaryBias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphRNNOps_h */
