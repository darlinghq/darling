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

@class AVPlayerItem;
@class AVPlayerInternal;

typedef NS_ENUM(NSInteger, AVPlayerStatus) {
    AVPlayerStatusUnknown = 0,
    AVPlayerStatusReadyToPlay = 1,
    AVPlayerStatusFailed = 2
};

typedef NS_ENUM(NSInteger, AVPlayerActionAtItemEnd) {
    AVPlayerActionAtItemEndAdvance = 0,
    AVPlayerActionAtItemEndPause = 1,
    AVPlayerActionAtItemEndNone = 2
};

typedef NS_ENUM(NSInteger, AVPlayerTimeControlStatus) {
    AVPlayerTimeControlStatusPaused = 0,
    AVPlayerTimeControlStatusWaitingToPlayAtSpecifiedRate = 1,
    AVPlayerTimeControlStatusPlaying = 2
};

typedef NSString *AVPlayerWaitingReason;
extern NSString *const AVPlayerWaitingToMinimizeStallsReason;
extern NSString *const AVPlayerWaitingWhileEvaluatingBufferingRateReason;
extern NSString *const AVPlayerWaitingWithNoItemToPlayReason;

extern NSNotificationName const AVPlayerEligibleForHDRPlaybackDidChangeNotification;

@interface AVPlayer : NSObject {
@private
    AVPlayerInternal *_player;
}

+ (instancetype)playerWithURL:(NSURL *)URL;
+ (instancetype)playerWithPlayerItem:(AVPlayerItem *)item;
- (instancetype)initWithURL:(NSURL *)URL;
- (instancetype)initWithPlayerItem:(AVPlayerItem *)item;

@property (nonatomic, readonly) AVPlayerStatus status;
@property (nonatomic, readonly) NSError *error;
@property (nonatomic, readonly) AVPlayerItem *currentItem;
@property (nonatomic) float rate;
@property (nonatomic) float volume;
@property (nonatomic, getter=isMuted) BOOL muted;
@property (nonatomic) AVPlayerActionAtItemEnd actionAtItemEnd;
@property (nonatomic, readonly) AVPlayerTimeControlStatus timeControlStatus;
@property (nonatomic, readonly, copy) AVPlayerWaitingReason reasonForWaitingToPlay;
@property (nonatomic) uint64_t preferredVideoDecoderGPURegistryID;
@property (nonatomic) BOOL automaticallyWaitsToMinimizeStalling;

- (void)replaceCurrentItemWithPlayerItem:(AVPlayerItem *)item;
- (void)play;
- (void)pause;
- (void)setRate:(float)rate time:(CMTime)itemTime atHostTime:(CMTime)hostClockTime;
- (CMTime)currentTime;
- (void)seekToTime:(CMTime)time;
- (void)seekToTime:(CMTime)time completionHandler:(void (^)(BOOL finished))completionHandler;
- (void)seekToTime:(CMTime)time toleranceBefore:(CMTime)toleranceBefore toleranceAfter:(CMTime)toleranceAfter;
- (void)seekToTime:(CMTime)time toleranceBefore:(CMTime)toleranceBefore toleranceAfter:(CMTime)toleranceAfter completionHandler:(void (^)(BOOL finished))completionHandler;

- (id)addPeriodicTimeObserverForInterval:(CMTime)interval queue:(dispatch_queue_t)queue usingBlock:(void (^)(CMTime time))block;
- (void)removeTimeObserver:(id)observer;

@end

typedef NSString * AVCoordinatedPlaybackSuspensionReason;
typedef NSString * AVPlayerInterstitialEventCue;
typedef NSString * AVPlayerRateDidChangeReason;

extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonAudioSessionInterrupted API_AVAILABLE(macos(12.0));
extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonCoordinatedPlaybackNotPossible API_AVAILABLE(macos(12.0));
extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonPlayingInterstitial API_AVAILABLE(macos(12.0));
extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonStallRecovery API_AVAILABLE(macos(12.0));
extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonUserActionRequired API_AVAILABLE(macos(12.0));
extern AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime API_AVAILABLE(macos(12.0));
extern NSNotificationName const AVPlaybackCoordinatorOtherParticipantsDidChangeNotification API_AVAILABLE(macos(12.0));
extern NSNotificationName const AVPlaybackCoordinatorSuspensionReasonsDidChangeNotification API_AVAILABLE(macos(12.0));
extern AVPlayerInterstitialEventCue const AVPlayerInterstitialEventJoinCue API_AVAILABLE(macos(13.0));
extern AVPlayerInterstitialEventCue const AVPlayerInterstitialEventLeaveCue API_AVAILABLE(macos(13.0));
extern NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey API_AVAILABLE(macos(13.3));
extern NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey API_AVAILABLE(macos(13.3));
extern NSNotificationName const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification API_AVAILABLE(macos(13.3));
extern NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey API_AVAILABLE(macos(13.3));
extern NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventDidChangeNotification API_AVAILABLE(macos(12.0));
extern NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeEventKey API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeNotification API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeSkipControlLabelKey API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeStateKey API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippedEventKey API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventSkippedNotification API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorEventsDidChangeNotification API_AVAILABLE(macos(12.0));
extern NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishDidPlayEntireEventKey API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishEventKey API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishNotification API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishPlayoutTimeKey API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledErrorKey API_AVAILABLE(macos(26.0));
extern NSString * const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledEventKey API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledNotification API_AVAILABLE(macos(26.0));
extern NSNotificationName const AVPlayerInterstitialEventMonitorScheduleRequestCompletedNotification API_AVAILABLE(macos(26.4));
extern NSString * const AVPlayerInterstitialEventMonitorScheduleRequestErrorKey API_AVAILABLE(macos(26.4));
extern NSString * const AVPlayerInterstitialEventMonitorScheduleRequestIdentifierKey API_AVAILABLE(macos(26.4));
extern NSString * const AVPlayerInterstitialEventMonitorScheduleRequestResponseKey API_AVAILABLE(macos(26.4));
extern AVPlayerInterstitialEventCue const AVPlayerInterstitialEventNoCue API_AVAILABLE(macos(13.0));
extern NSNotificationName const AVPlayerRateDidChangeNotification API_AVAILABLE(macos(12.0));
extern NSString * const AVPlayerRateDidChangeOriginatingParticipantKey API_AVAILABLE(macos(12.0));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonAppBackgrounded API_AVAILABLE(macos(12.0));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonAudioSessionInterrupted API_AVAILABLE(macos(12.0));
extern NSString * const AVPlayerRateDidChangeReasonKey API_AVAILABLE(macos(12.0));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonPlayheadReachedLiveEdge API_AVAILABLE(macos(26.4));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonReversePlaybackReachedStartOfSeekableRange API_AVAILABLE(macos(26.4));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonSetRateCalled API_AVAILABLE(macos(12.0));
extern AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonSetRateFailed API_AVAILABLE(macos(12.0));
extern AVPlayerWaitingReason const AVPlayerWaitingDuringInterstitialEventReason API_AVAILABLE(macos(12.0));
extern AVPlayerWaitingReason const AVPlayerWaitingForCoordinatedPlaybackReason API_AVAILABLE(macos(12.0));
extern NSString *const AVPlayerMultichannelAudioStrategyMatchMultichannelTrackPreferenceToAudioDevice;
extern NSString *const AVPlayerMultichannelAudioStrategyPreferExclusivePassthrough;
