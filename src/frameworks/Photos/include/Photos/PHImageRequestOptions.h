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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, PHImageRequestOptionsVersion) {
    PHImageRequestOptionsVersionCurrent = 0,
    PHImageRequestOptionsVersionUnadjusted = 1,
    PHImageRequestOptionsVersionOriginal = 2
};

typedef NS_ENUM(NSInteger, PHImageRequestOptionsDeliveryMode) {
    PHImageRequestOptionsDeliveryModeOpportunistic = 0,
    PHImageRequestOptionsDeliveryModeHighQualityFormat = 1,
    PHImageRequestOptionsDeliveryModeFastFormat = 2
};

typedef NS_ENUM(NSInteger, PHImageRequestOptionsResizeMode) {
    PHImageRequestOptionsResizeModeNone = 0,
    PHImageRequestOptionsResizeModeFast = 1,
    PHImageRequestOptionsResizeModeExact = 2
};

typedef void (^PHAssetImageProgressHandler)(double progress, NSError *error, BOOL *stop, NSDictionary *info);

@interface PHImageRequestOptions : NSObject <NSCopying> {
    // The 32-bit runtime needs the instance variables declared here.
    PHImageRequestOptionsVersion _version;
    PHImageRequestOptionsDeliveryMode _deliveryMode;
    PHImageRequestOptionsResizeMode _resizeMode;
    CGRect _normalizedCropRect;
    BOOL _networkAccessAllowed;
    BOOL _synchronous;
    PHAssetImageProgressHandler _progressHandler;
}

@property (nonatomic, assign) PHImageRequestOptionsVersion version;
@property (nonatomic, assign) PHImageRequestOptionsDeliveryMode deliveryMode;
@property (nonatomic, assign) PHImageRequestOptionsResizeMode resizeMode;
@property (nonatomic, assign) CGRect normalizedCropRect;
@property (nonatomic, assign, getter=isNetworkAccessAllowed) BOOL networkAccessAllowed;
@property (nonatomic, assign, getter=isSynchronous) BOOL synchronous;
@property (nonatomic, copy) PHAssetImageProgressHandler progressHandler;

@end
