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

#ifndef AVFAUDIO_AVAUDIOSESSIONTYPES_H
#define AVFAUDIO_AVAUDIOSESSIONTYPES_H

#import <Foundation/Foundation.h>

typedef NS_ENUM(NSUInteger, AVAudioSessionPortOverride) {
    AVAudioSessionPortOverrideNone = 0,
    AVAudioSessionPortOverrideSpeaker = 'spkr',
} NS_SWIFT_NAME(AVAudioSession.PortOverride);

typedef NS_ENUM(NSUInteger, AVAudioSessionRouteChangeReason) {
    AVAudioSessionRouteChangeReasonUnknown = 0,
    AVAudioSessionRouteChangeReasonNewDeviceAvailable = 1,
    AVAudioSessionRouteChangeReasonOldDeviceUnavailable = 2,
    AVAudioSessionRouteChangeReasonCategoryChange = 3,
    AVAudioSessionRouteChangeReasonOverride = 4,
    AVAudioSessionRouteChangeReasonWakeFromSleep = 6,
    AVAudioSessionRouteChangeReasonNoSuitableRouteForCategory = 7,
    AVAudioSessionRouteChangeReasonRouteConfigurationChange = 8,
} NS_SWIFT_NAME(AVAudioSession.RouteChangeReason);

typedef NS_OPTIONS(NSUInteger, AVAudioSessionCategoryOptions) {
    AVAudioSessionCategoryOptionMixWithOthers = 0x1,
    AVAudioSessionCategoryOptionDuckOthers = 0x2,
    AVAudioSessionCategoryOptionAllowBluetooth = 0x4,
    AVAudioSessionCategoryOptionDefaultToSpeaker = 0x8,
    AVAudioSessionCategoryOptionInterruptSpokenAudioAndMixWithOthers = 0x11,
    AVAudioSessionCategoryOptionAllowBluetoothA2DP = 0x20,
    AVAudioSessionCategoryOptionAllowAirPlay = 0x40,
    AVAudioSessionCategoryOptionOverrideMutedMicrophoneInterruption = 0x80,
} NS_SWIFT_NAME(AVAudioSession.CategoryOptions);

typedef NS_ENUM(NSUInteger, AVAudioSessionInterruptionType) {
    AVAudioSessionInterruptionTypeBegan = 1,
    AVAudioSessionInterruptionTypeEnded = 0,
} NS_SWIFT_NAME(AVAudioSession.InterruptionType);

typedef NS_OPTIONS(NSUInteger, AVAudioSessionInterruptionOptions) {
    AVAudioSessionInterruptionOptionShouldResume = 1,
} NS_SWIFT_NAME(AVAudioSession.InterruptionOptions);

typedef NS_ENUM(NSUInteger, AVAudioSessionInterruptionReason) {
    AVAudioSessionInterruptionReasonDefault = 0,
    AVAudioSessionInterruptionReasonAppWasSuspended = 1,
    AVAudioSessionInterruptionReasonBuiltInMicMuted = 2,
    AVAudioSessionInterruptionReasonRouteDisconnected = 4,
} NS_SWIFT_NAME(AVAudioSession.InterruptionReason);

typedef NS_OPTIONS(NSUInteger, AVAudioSessionSetActiveOptions) {
    AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation = 1,
} NS_SWIFT_NAME(AVAudioSession.SetActiveOptions);

typedef NS_ENUM(NSUInteger, AVAudioSessionSilenceSecondaryAudioHintType) {
    AVAudioSessionSilenceSecondaryAudioHintTypeBegin = 1,
    AVAudioSessionSilenceSecondaryAudioHintTypeEnd = 0,
};

typedef NS_ENUM(NSUInteger, AVAudioSessionIOType) {
    AVAudioSessionIOTypeNotSpecified = 0,
    AVAudioSessionIOTypeAggregated = 1,
};

typedef NS_ENUM(NSUInteger, AVAudioSessionRouteSharingPolicy) {
    AVAudioSessionRouteSharingPolicyDefault = 0,
    AVAudioSessionRouteSharingPolicyLongFormAudio = 1,
    AVAudioSessionRouteSharingPolicyLongForm = AVAudioSessionRouteSharingPolicyLongFormAudio,
    AVAudioSessionRouteSharingPolicyIndependent = 2,
    AVAudioSessionRouteSharingPolicyLongFormVideo = 3,
};

typedef NS_ENUM(NSInteger, AVAudioSessionPromptStyle) {
    AVAudioSessionPromptStyleNone = 'none',
    AVAudioSessionPromptStyleShort = 'shrt',
    AVAudioSessionPromptStyleNormal = 'nrml',
};

typedef NS_ENUM(NSInteger, AVAudioStereoOrientation) {
    AVAudioStereoOrientationNone = 0,
    AVAudioStereoOrientationPortrait = 1,
    AVAudioStereoOrientationPortraitUpsideDown = 2,
    AVAudioStereoOrientationLandscapeRight = 3,
    AVAudioStereoOrientationLandscapeLeft = 4,
};

typedef NS_OPTIONS(NSUInteger, AVAudioSessionActivationOptions) {
    AVAudioSessionActivationOptionNone = 0,
};

typedef NS_ENUM(NSInteger, AVAudioSessionRenderingMode) {
    AVAudioSessionRenderingModeNotApplicable = 0,
    AVAudioSessionRenderingModeMonoStereo = 1,
    AVAudioSessionRenderingModeSurround = 2,
    AVAudioSessionRenderingModeSpatialAudio = 3,
    AVAudioSessionRenderingModeDolbyAudio = 4,
    AVAudioSessionRenderingModeDolbyAtmos = 5,
};

typedef NS_ENUM(NSInteger, AVAudioSessionMicrophoneInjectionMode) {
    AVAudioSessionMicrophoneInjectionModeNone = 0,
    AVAudioSessionMicrophoneInjectionModeSpokenAudio = 1,
};

typedef NS_ENUM(NSInteger, AVAudioSessionSoundStageSize) {
    AVAudioSessionSoundStageSizeAutomatic = 0,
    AVAudioSessionSoundStageSizeSmall = 1,
    AVAudioSessionSoundStageSizeMedium = 2,
    AVAudioSessionSoundStageSizeLarge = 3,
};

typedef NS_ENUM(NSInteger, AVAudioSessionAnchoringStrategy) {
    AVAudioSessionAnchoringStrategyAutomatic = 0,
    AVAudioSessionAnchoringStrategyScene = 1,
    AVAudioSessionAnchoringStrategyFront = 2,
};

typedef NS_ENUM(NSInteger, AVAudioSessionSpatialExperience) {
    AVAudioSessionSpatialExperienceHeadTracked = 0,
    AVAudioSessionSpatialExperienceFixed = 1,
    AVAudioSessionSpatialExperienceBypassed = 2,
};

typedef NS_ENUM(NSInteger, AVAudioSessionErrorCode) {
    AVAudioSessionErrorCodeNone = 0,
    AVAudioSessionErrorCodeMediaServicesFailed = 'msrv',
    AVAudioSessionErrorCodeIsBusy = '!act',
    AVAudioSessionErrorCodeIncompatibleCategory = '!cat',
    AVAudioSessionErrorCodeCannotInterruptOthers = '!int',
    AVAudioSessionErrorCodeMissingEntitlement = 'ent?',
    AVAudioSessionErrorCodeSiriIsRecording = 'siri',
    AVAudioSessionErrorCodeCannotStartPlaying = '!pla',
    AVAudioSessionErrorCodeCannotStartRecording = '!rec',
    AVAudioSessionErrorCodeBadParam = -50,
    AVAudioSessionErrorCodeInsufficientPriority = '!pri',
    AVAudioSessionErrorCodeResourceNotAvailable = '!res',
    AVAudioSessionErrorCodeUnspecified = 'what',
    AVAudioSessionErrorCodeExpiredSession = '!ses',
    AVAudioSessionErrorCodeSessionNotActive = 'inac',
};

#endif
