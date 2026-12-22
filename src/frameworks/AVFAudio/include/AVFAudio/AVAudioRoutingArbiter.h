/*
 This file is part of Darling.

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

#ifndef AVFAUDIO_AVAUDIOROUTINGARBITER_H
#define AVFAUDIO_AVAUDIOROUTINGARBITER_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class AVAudioRoutingArbiter;

// GUESS: the documentation gives no numbers; these follow its order of the cases.
// Not to be merged before they are confirmed on macOS.
typedef NS_ENUM(NSInteger, AVAudioRoutingArbitrationCategory)
{
	AVAudioRoutingArbitrationCategoryPlayback = 0,
	AVAudioRoutingArbitrationCategoryPlayAndRecord = 1,
	AVAudioRoutingArbitrationCategoryPlayAndRecordVoice = 2,
} NS_SWIFT_NAME(AVAudioRoutingArbiter.Category);

// Takes part in AirPods Automatic Switching. Darling has no such switching and never moves a headset here.
@interface AVAudioRoutingArbiter : NSObject

@property (class, nonatomic, readonly) AVAudioRoutingArbiter *sharedRoutingArbiter;

// The handler is called once, later, on a global queue, with NO and an NSOSStatusErrorDomain error
// (kAudio_UnimplementedError): no arbitration took place. Use audio as normal afterwards.
// GUESS: what a Mac without AirPods answers is not documented; to be settled before merging.
- (void)beginArbitrationWithCategory:(AVAudioRoutingArbitrationCategory)category
                   completionHandler:(void (^)(BOOL defaultDeviceChanged, NSError * _Nullable error))handler
    NS_SWIFT_NAME(begin(category:completionHandler:));

// There is no arbitration to leave.
- (void)leaveArbitration NS_SWIFT_NAME(leave());

@end

NS_ASSUME_NONNULL_END

#endif
