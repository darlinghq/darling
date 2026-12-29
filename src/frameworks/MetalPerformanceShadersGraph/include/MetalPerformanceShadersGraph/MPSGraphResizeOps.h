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

#ifndef MPSGraphResizeOps_h
#define MPSGraphResizeOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(NSUInteger, MPSGraphResizeMode) {
    MPSGraphResizeNearest = 0L,
    MPSGraphResizeBilinear = 1L,
};

typedef NS_ENUM(NSUInteger, MPSGraphResizeNearestRoundingMode) {
    MPSGraphResizeNearestRoundingModeRoundPreferCeil = 0L,
    MPSGraphResizeNearestRoundingModeRoundPreferFloor = 1L,
    MPSGraphResizeNearestRoundingModeCeil = 2L,
    MPSGraphResizeNearestRoundingModeFloor = 3L,
    MPSGraphResizeNearestRoundingModeRoundToEven = 4L,
    MPSGraphResizeNearestRoundingModeRoundToOdd = 5L,
};

@interface MPSGraph (ResizeOps)

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor
                            size:(MPSShape *)size
                            mode:(MPSGraphResizeMode)mode
                    centerResult:(BOOL)centerResult
                    alignCorners:(BOOL)alignCorners
                          layout:(MPSGraphTensorNamedDataLayout)layout
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor
                      sizeTensor:(MPSGraphTensor *)size
                            mode:(MPSGraphResizeMode)mode
                    centerResult:(BOOL)centerResult
                    alignCorners:(BOOL)alignCorners
                          layout:(MPSGraphTensorNamedDataLayout)layout
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor
                      sizeTensor:(MPSGraphTensor *)size
                            mode:(MPSGraphResizeMode)mode
                    centerResult:(BOOL)centerResult
                    alignCorners:(BOOL)alignCorners
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor
                      sizeTensor:(MPSGraphTensor *)size
               scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                            mode:(MPSGraphResizeMode)mode
                          layout:(MPSGraphTensorNamedDataLayout)layout
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor
                      sizeTensor:(MPSGraphTensor *)size
                     scaleTensor:(MPSGraphTensor *)scale
                    offsetTensor:(MPSGraphTensor *)offset
                            mode:(MPSGraphResizeMode)mode
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient
                                       input:(MPSGraphTensor *)input
                                        mode:(MPSGraphResizeMode)mode
                                centerResult:(BOOL)centerResult
                                alignCorners:(BOOL)alignCorners
                                      layout:(MPSGraphTensorNamedDataLayout)layout
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient
                                       input:(MPSGraphTensor *)input
                                 scaleTensor:(MPSGraphTensor *)scale
                                offsetTensor:(MPSGraphTensor *)offset
                                        mode:(MPSGraphResizeMode)mode
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient
                                       input:(MPSGraphTensor *)input
                           scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                        mode:(MPSGraphResizeMode)mode
                                      layout:(MPSGraphTensorNamedDataLayout)layout
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor
                                  sizeTensor:(MPSGraphTensor *)size
                                centerResult:(BOOL)centerResult
                                alignCorners:(BOOL)alignCorners
                                      layout:(MPSGraphTensorNamedDataLayout)layout
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor
                                  sizeTensor:(MPSGraphTensor *)size
                                centerResult:(BOOL)centerResult
                                alignCorners:(BOOL)alignCorners
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor
                                  sizeTensor:(MPSGraphTensor *)size
                           scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                      layout:(MPSGraphTensorNamedDataLayout)layout
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor
                                  sizeTensor:(MPSGraphTensor *)size
                                 scaleTensor:(MPSGraphTensor *)scale
                                offsetTensor:(MPSGraphTensor *)offset
                                        name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient
                                               input:(MPSGraphTensor *)input
                                        centerResult:(BOOL)centerResult
                                        alignCorners:(BOOL)alignCorners
                                              layout:(MPSGraphTensorNamedDataLayout)layout
                                                name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient
                                               input:(MPSGraphTensor *)input
                                         scaleTensor:(MPSGraphTensor *)scale
                                        offsetTensor:(MPSGraphTensor *)offset
                                                name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient
                                               input:(MPSGraphTensor *)input
                                   scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                              layout:(MPSGraphTensorNamedDataLayout)layout
                                                name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor
                                 sizeTensor:(MPSGraphTensor *)size
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                               centerResult:(BOOL)centerResult
                               alignCorners:(BOOL)alignCorners
                                     layout:(MPSGraphTensorNamedDataLayout)layout
                                       name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor
                                 sizeTensor:(MPSGraphTensor *)size
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                               centerResult:(BOOL)centerResult
                               alignCorners:(BOOL)alignCorners
                                       name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor
                                 sizeTensor:(MPSGraphTensor *)size
                          scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                     layout:(MPSGraphTensorNamedDataLayout)layout
                                       name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor
                                 sizeTensor:(MPSGraphTensor *)size
                                scaleTensor:(MPSGraphTensor *)scale
                               offsetTensor:(MPSGraphTensor *)offset
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                       name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient
                                              input:(MPSGraphTensor *)input
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                       centerResult:(BOOL)centerResult
                                       alignCorners:(BOOL)alignCorners
                                             layout:(MPSGraphTensorNamedDataLayout)layout
                                               name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient
                                              input:(MPSGraphTensor *)input
                                        scaleTensor:(MPSGraphTensor *)scale
                                       offsetTensor:(MPSGraphTensor *)offset
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                               name:(NSString * _Nullable)name;

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient
                                              input:(MPSGraphTensor *)input
                                  scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                             layout:(MPSGraphTensorNamedDataLayout)layout
                                               name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphResizeOps_h */
