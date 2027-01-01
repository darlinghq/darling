/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Foundation/Foundation.h>

@class VNRequest;
@class VNObservation;

NS_ASSUME_NONNULL_BEGIN

// Value and availability: macOS SDK, Vision/VNRequest.h.
API_AVAILABLE(macos(10.14), ios(12.0), tvos(12.0))
static const NSUInteger VNRequestRevisionUnspecified = 0;

typedef NSString *VNComputeStage NS_TYPED_ENUM API_AVAILABLE(macos(14.0), ios(17.0), tvos(17.0));

extern VNComputeStage const VNComputeStageMain API_AVAILABLE(macos(14.0), ios(17.0), tvos(17.0));

typedef void (^VNRequestCompletionHandler)(VNRequest *request, NSError * _Nullable error);

// The compute stage and compute device methods are not declared yet.
@interface VNRequest : NSObject <NSCopying> {
    VNRequestCompletionHandler _completionHandler;
    NSUInteger _revision;
    BOOL _preferBackgroundProcessing;
    BOOL _usesCPUOnly;
}

@property (class, nonatomic, assign, readonly) NSUInteger currentRevision;
@property (class, nonatomic, assign, readonly) NSUInteger defaultRevision;
@property (class, nonatomic, copy, readonly) NSIndexSet *supportedRevisions;

- (instancetype)init;
- (instancetype)initWithCompletionHandler:(nullable VNRequestCompletionHandler)completionHandler;

@property (nonatomic, copy, readonly, nullable) VNRequestCompletionHandler completionHandler;
@property (nonatomic, assign, readwrite) BOOL preferBackgroundProcessing;
@property (nonatomic, copy, readonly, nullable) NSArray<__kindof VNObservation *> *results;
@property (nonatomic, assign, readwrite) NSUInteger revision;
@property (nonatomic, readwrite) BOOL usesCPUOnly API_DEPRECATED("", macos(10.13, 14.0));

- (void)cancel;

@end

NS_ASSUME_NONNULL_END
