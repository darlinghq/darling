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

#ifndef MPSGraphRun_h
#define MPSGraphRun_h

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphExecutable.h>

// internal declarations: the framework itself needs no availability checks
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

NS_ASSUME_NONNULL_BEGIN

typedef void (^MPSGraphRunHandler)(MPSGraphTensorDataDictionary *results, NSError * _Nullable error);

// One run of a graph. Without a command buffer the run makes one (from commandQueue, else from a
// queue of the graph's own for the device) and commits it; with one it only encodes into it.
typedef struct MPSGraphRunRequest {
    MPSGraphTensorDataDictionary * _Nullable feeds;
    NSArray<MPSGraphTensor *> * _Nullable targetTensors;
    NSArray<MPSGraphOperation *> * _Nullable targetOperations;
    MPSGraphTensorDataDictionary * _Nullable resultsDictionary;
    id<MTLCommandQueue> _Nullable commandQueue;
    id<MTLCommandBuffer> _Nullable commandBuffer;
    MPSGraphRunHandler _Nullable scheduledHandler;
    MPSGraphRunHandler _Nullable completionHandler;
    BOOL waitUntilCompleted;
    NSArray * _Nullable waitEvents;   // [event, value] pairs
    NSArray * _Nullable signalEvents; // [event, value] pairs
} MPSGraphRunRequest;

// The results (or resultsDictionary) once encoded; nil with *error set when the run cannot be
// encoded. Results hold their values after the command buffer completes.
__attribute__((visibility("hidden")))
MPSGraphTensorDataDictionary * _Nullable MPSGraphRunGraph(MPSGraph *graph, MPSGraphRunRequest *request,
                                                           NSError **error);

__attribute__((visibility("hidden")))
NSArray *MPSGraphEventPairs(NSArray * _Nullable records);

@interface MPSGraph (MPSGraphRun)
- (nullable id<MTLCommandQueue>)_commandQueueForDevice:(id<MTLDevice>)device;
@end

@interface MPSGraphExecutionDescriptor (MPSGraphRun)
- (NSArray *)_waitEvents;
- (NSArray *)_signalEvents;
@end

@interface MPSGraphExecutableExecutionDescriptor (MPSGraphRun)
- (NSArray *)_waitEvents;
- (NSArray *)_signalEvents;
@end

@interface MPSGraphExecutable (MPSGraphRun)
- (void)_setGraph:(MPSGraph *)graph targetOperations:(nullable NSArray<MPSGraphOperation *> *)targetOperations;
@end

@interface MPSGraphTensorData (MPSGraphRun)
// The elements as a packed value on the encoder's device. hostReady is YES when the buffer's
// contents already hold them (so inference can read shape and axis operands from it).
- (BOOL)_getValue:(MPSGraphValue *)value
        hostReady:(BOOL *)hostReady
          encoder:(MPSGraphEncoder *)encoder
            error:(NSError **)error;
// A packed Metal buffer a run may write the elements into directly.
- (BOOL)_getWritableValue:(MPSGraphValue *)value;
// Whether _writeBytesLater:length: can store elements (tensor data without a writable buffer).
- (BOOL)_canWriteBytesLater;
- (void)_writeBytesLater:(const void *)bytes length:(NSUInteger)length;
@end

NS_ASSUME_NONNULL_END

#pragma clang diagnostic pop

#endif /* MPSGraphRun_h */
