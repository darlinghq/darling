/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef MPSGraphTensor_h
#define MPSGraphTensor_h

#import <MetalPerformanceShadersGraph/MPSGraphCore.h>

@class MPSGraphOperation;

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphTensor : MPSGraphObject <NSCopying>
{
@private
    MPSShape *_shape;
    MPSDataType _dataType;
    MPSGraphOperation *_operation;
}

@property (nullable, readonly, copy, nonatomic) MPSShape *shape;
@property (readonly, nonatomic) MPSDataType dataType;
// Non-owning reference: MPSGraphOperation retains its output tensors.
@property (readonly, assign, nonnull, nonatomic) MPSGraphOperation *operation;

- (instancetype)init NS_UNAVAILABLE;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphTensor_h */
