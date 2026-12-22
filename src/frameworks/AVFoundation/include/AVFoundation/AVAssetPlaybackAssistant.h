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

#import <Foundation/Foundation.h>

@class AVAsset;

NS_ASSUME_NONNULL_BEGIN

typedef NSString *AVAssetPlaybackConfigurationOption NS_TYPED_ENUM;

extern AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionStereoVideo;
extern AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionStereoMultiviewVideo;
extern AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionSpatialVideo;
extern AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionNonRectilinearProjection;
extern AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionAppleImmersiveVideo;

@interface AVAssetPlaybackAssistant : NSObject {
@private
    AVAsset *_asset;
}

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
+ (instancetype)assetPlaybackAssistantWithAsset:(AVAsset *)asset;
- (void)loadPlaybackConfigurationOptionsWithCompletionHandler:
        (void (^)(NSArray<AVAssetPlaybackConfigurationOption> *options))completionHandler;

@end

NS_ASSUME_NONNULL_END
