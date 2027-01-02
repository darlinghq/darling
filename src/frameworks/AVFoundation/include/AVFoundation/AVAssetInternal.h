/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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
#import <CoreMedia/CMTime.h>
#import <CoreGraphics/CGGeometry.h>
#include <pthread.h>

@class AVAsset;
struct AVPECancelToken;

// Private state of the public class of the same name without "Internal".
@interface AVAssetInternal : NSObject {
@public
    __unsafe_unretained AVAsset *owner;
    NSURL *URL;
    NSDictionary *options;
    CMTime duration;
    CGSize naturalSize;
    BOOL playable;
    NSArray *tracks;
    BOOL readable;
    NSArray *userDataItems;

    pthread_mutex_t loadLock;
    pthread_cond_t loadCond;
    int loadState; // 0 = loaded, 1 = pending, 2 = loading, 3 = failed
    NSError *loadError;
    NSMutableArray *loadHandlers;
    struct AVPECancelToken *loadCancelToken;
}

@end
