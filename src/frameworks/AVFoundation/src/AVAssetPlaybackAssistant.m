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

#import <AVFoundation/AVAssetPlaybackAssistant.h>
#import <AVFoundation/AVURLAsset.h>
#import "AVPlaybackEngine.h"
#import "AVPlaybackPrivate.h"

AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionStereoVideo =
    @"AVAssetPlaybackConfigurationOptionStereoVideo";
AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionStereoMultiviewVideo =
    @"AVAssetPlaybackConfigurationOptionStereoMultiviewVideo";
AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionSpatialVideo =
    @"AVAssetPlaybackConfigurationOptionSpatialVideo";
AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionNonRectilinearProjection =
    @"AVAssetPlaybackConfigurationOptionNonRectilinearProjection";
AVAssetPlaybackConfigurationOption const AVAssetPlaybackConfigurationOptionAppleImmersiveVideo =
    @"AVAssetPlaybackConfigurationOptionAppleImmersiveVideo";

@implementation AVAssetPlaybackAssistant

- (instancetype)_initWithAsset:(AVAsset *)asset
{
    if ((self = [super init]))
        _asset = [asset retain];
    return self;
}

+ (instancetype)assetPlaybackAssistantWithAsset:(AVAsset *)asset
{
    return [[[self alloc] _initWithAsset:asset] autorelease];
}

- (void)dealloc
{
    [_asset release];
    [super dealloc];
}

- (void)loadPlaybackConfigurationOptionsWithCompletionHandler:
        (void (^)(NSArray<AVAssetPlaybackConfigurationOption> *options))completionHandler
{
    if (!completionHandler)
        return;

    if (![_asset isKindOfClass:[AVURLAsset class]]) {
        completionHandler(@[]);
        return;
    }

    NSURL *url = [(AVURLAsset *)_asset URL];
    AVPlaybackLoadKeys(nil, ^{
        @autoreleasepool {
            unsigned configuration = 0;
            if ([url isFileURL]) {
                AVPEMedia *media = AVPEMediaOpenForInspection([[url path] fileSystemRepresentation]);
                if (media) {
                    configuration = AVPEMediaPlaybackConfiguration(media);
                    AVPEMediaClose(media);
                }
            }

            NSMutableArray *options = [NSMutableArray array];
            if (configuration & AVPEPlaybackStereo)
                [options addObject:AVAssetPlaybackConfigurationOptionStereoVideo];
            if (configuration & AVPEPlaybackStereoMultiview)
                [options addObject:AVAssetPlaybackConfigurationOptionStereoMultiviewVideo];
            if (configuration & AVPEPlaybackSpatial)
                [options addObject:AVAssetPlaybackConfigurationOptionSpatialVideo];
            if (configuration & AVPEPlaybackNonRectilinear)
                [options addObject:AVAssetPlaybackConfigurationOptionNonRectilinearProjection];
            completionHandler(options);
        }
    });
}

@end
