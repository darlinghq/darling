/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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
#import <AVFAudio/AVAudioSessionTypes.h>

#ifndef NS_TYPED_ENUM
#define NS_TYPED_ENUM
#endif

typedef NSString * AVAudioSessionCategory NS_TYPED_ENUM NS_SWIFT_NAME(AVAudioSession.Category);
typedef NSString * AVAudioSessionMode NS_TYPED_ENUM NS_SWIFT_NAME(AVAudioSession.Mode);
typedef NSString * AVAudioSessionPort NS_TYPED_ENUM NS_SWIFT_NAME(AVAudioSession.Port);

typedef NSString *AVAudioSessionLocation NS_TYPED_ENUM;
typedef NSString *AVAudioSessionOrientation NS_TYPED_ENUM;
typedef NSString *AVAudioSessionSpatialExperienceOption NS_TYPED_ENUM;

@class AVAudioChannelLayout, AVAudioSessionPortExtensionBluetoothMicrophone;

extern AVAudioSessionLocation const AVAudioSessionLocationUpper;
extern AVAudioSessionLocation const AVAudioSessionLocationLower;
extern AVAudioSessionOrientation const AVAudioSessionOrientationLeft;
extern AVAudioSessionOrientation const AVAudioSessionOrientationRight;
extern AVAudioSessionPort const AVAudioSessionPortContinuityMicrophone;
extern AVAudioSessionCategory const AVAudioSessionCategoryAudioProcessing;
extern AVAudioSessionMode const AVAudioSessionModeShortFormVideo;
extern AVAudioSessionMode const AVAudioSessionModeDualRoute;
extern NSNotificationName const AVAudioSessionRenderingModeChangeNotification;
extern NSNotificationName const AVAudioSessionRenderingCapabilitiesChangeNotification;
extern NSNotificationName const AVAudioSessionMicrophoneInjectionCapabilitiesChangeNotification;
extern NSNotificationName const AVAudioSessionOutputMuteStateChangeNotification;
extern NSString *const AVAudioSessionMuteStateKey;
extern NSNotificationName const AVAudioSessionUserIntentToUnmuteOutputNotification;
extern NSString *const AVAudioSessionInterruptionWasSuspendedKey;
extern NSString *const AVAudioSessionRenderingModeNewRenderingModeKey;
extern NSString *const AVAudioSessionMicrophoneInjectionIsAvailableKey;
extern NSNotificationName const AVAudioSessionAvailableInputsChangeNotification;
extern AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionSoundStageSize;
extern AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionAnchoringStrategy;
extern AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionSceneIdentifier;

/* Categories */
extern AVAudioSessionCategory const AVAudioSessionCategoryAmbient;
extern AVAudioSessionCategory const AVAudioSessionCategorySoloAmbient;
extern AVAudioSessionCategory const AVAudioSessionCategoryPlayback;
extern AVAudioSessionCategory const AVAudioSessionCategoryRecord;
extern AVAudioSessionCategory const AVAudioSessionCategoryPlayAndRecord;
extern AVAudioSessionCategory const AVAudioSessionCategoryMultiRoute;

/* Modes */
extern AVAudioSessionMode const AVAudioSessionModeDefault;
extern AVAudioSessionMode const AVAudioSessionModeVoiceChat;
extern AVAudioSessionMode const AVAudioSessionModeGameChat;
extern AVAudioSessionMode const AVAudioSessionModeVideoRecording;
extern AVAudioSessionMode const AVAudioSessionModeMeasurement;
extern AVAudioSessionMode const AVAudioSessionModeMoviePlayback;
extern AVAudioSessionMode const AVAudioSessionModeVideoChat;
extern AVAudioSessionMode const AVAudioSessionModeSpokenAudio;
extern AVAudioSessionMode const AVAudioSessionModeSpatialCapture;
extern AVAudioSessionMode const AVAudioSessionModeVoicePrompt;

/* Notifications */
extern NSNotificationName const AVAudioSessionInterruptionNotification NS_SWIFT_NAME(AVAudioSession.interruptionNotification);
extern NSNotificationName const AVAudioSessionRouteChangeNotification NS_SWIFT_NAME(AVAudioSession.routeChangeNotification);
extern NSNotificationName const AVAudioSessionMediaServicesWereLostNotification NS_SWIFT_NAME(AVAudioSession.mediaServicesWereLostNotification);
extern NSNotificationName const AVAudioSessionMediaServicesWereResetNotification NS_SWIFT_NAME(AVAudioSession.mediaServicesWereResetNotification);
extern NSNotificationName const AVAudioSessionSilenceSecondaryAudioHintNotification NS_SWIFT_NAME(AVAudioSession.silenceSecondaryAudioHintNotification);
extern NSNotificationName const AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification NS_SWIFT_NAME(AVAudioSession.spatialPlaybackCapabilitiesChangedNotification);

/* Notification userInfo Keys */
extern NSString *const AVAudioSessionInterruptionTypeKey;
extern NSString *const AVAudioSessionInterruptionOptionKey;
extern NSString *const AVAudioSessionInterruptionReasonKey;
extern NSString *const AVAudioSessionRouteChangeReasonKey;
extern NSString *const AVAudioSessionRouteChangePreviousRouteKey;
extern NSString *const AVAudioSessionSilenceSecondaryAudioHintTypeKey;
extern NSString *const AVAudioSessionSpatialAudioEnabledKey;

/* Port types */
extern AVAudioSessionPort const AVAudioSessionPortBuiltInMic;
extern AVAudioSessionPort const AVAudioSessionPortBuiltInSpeaker;
extern AVAudioSessionPort const AVAudioSessionPortBuiltInReceiver;
extern AVAudioSessionPort const AVAudioSessionPortHeadphones;
extern AVAudioSessionPort const AVAudioSessionPortBluetoothHFP;
extern AVAudioSessionPort const AVAudioSessionPortBluetoothA2DP;
extern AVAudioSessionPort const AVAudioSessionPortBluetoothLE;
extern AVAudioSessionPort const AVAudioSessionPortCarAudio;
extern AVAudioSessionPort const AVAudioSessionPortAirPlay;
extern AVAudioSessionPort const AVAudioSessionPortLineIn;
extern AVAudioSessionPort const AVAudioSessionPortLineOut;
extern AVAudioSessionPort const AVAudioSessionPortHDMI;
extern AVAudioSessionPort const AVAudioSessionPortDisplayPort;
extern AVAudioSessionPort const AVAudioSessionPortHeadsetMic;
extern AVAudioSessionPort const AVAudioSessionPortUSBAudio;
extern AVAudioSessionPort const AVAudioSessionPortPCI;
extern AVAudioSessionPort const AVAudioSessionPortFireWire;
extern AVAudioSessionPort const AVAudioSessionPortVirtual;
extern AVAudioSessionPort const AVAudioSessionPortAVB;
extern AVAudioSessionPort const AVAudioSessionPortThunderbolt;

/* Orientations */
extern NSString *const AVAudioSessionOrientationBack;
extern NSString *const AVAudioSessionOrientationFront;
extern NSString *const AVAudioSessionOrientationTop;
extern NSString *const AVAudioSessionOrientationBottom;

/* Polar patterns */
extern NSString *const AVAudioSessionPolarPatternStereo;
extern NSString *const AVAudioSessionPolarPatternCardioid;
extern NSString *const AVAudioSessionPolarPatternOmnidirectional;
extern NSString *const AVAudioSessionPolarPatternSubcardioid;

@interface AVAudioSessionDataSourceDescription : NSObject
@property (readonly) NSNumber *dataSourceID;
@property (readonly) NSString *dataSourceName;
@property (readonly, nullable) NSString *location;
@property (readonly, nullable) NSString *orientation;
@property (readonly, nullable) NSArray<NSString *> *supportedPolarPatterns;
@property (readonly, nullable) NSString *selectedPolarPattern;
@property (readonly, nullable) NSString *preferredPolarPattern;
- (BOOL)setPreferredPolarPattern:(nullable NSString *)pattern error:(NSError **)outError;
@end

// An audio input or output of a route.
@interface AVAudioSessionPortDescription : NSObject {
@private
    NSString *_portType;
    NSString *_portName;
    NSString *_UID;
}
@property (readonly) AVAudioSessionPort portType;
@property (readonly) NSString *portName;
@property (readonly) NSString *UID;
@property (readonly) BOOL hasHardwareVoiceCallProcessing;
@property (readonly, getter=isSpatialAudioEnabled) BOOL spatialAudioEnabled;
@property (readonly) NSArray *channels;
@property (readonly) NSArray<AVAudioSessionDataSourceDescription *> *dataSources;
@property (readonly) AVAudioSessionDataSourceDescription *selectedDataSource;
@property (readonly) AVAudioSessionDataSourceDescription *preferredDataSource;
- (BOOL)setPreferredDataSource:(AVAudioSessionDataSourceDescription *)dataSource error:(NSError **)outError;
@property (readonly, nonatomic, nullable) AVAudioSessionPortExtensionBluetoothMicrophone* bluetoothMicrophoneExtension API_AVAILABLE(ios(26.0), watchos(26.0), tvos(26.0), macCatalyst(26.0), visionos(26.0)) API_UNAVAILABLE(macos);

@end

// The inputs and outputs audio currently goes through.
NS_ASSUME_NONNULL_BEGIN
@interface AVAudioSessionRouteDescription : NSObject {
@private
    NSArray *_inputs;
    NSArray *_outputs;
}
@property (readonly) NSArray<AVAudioSessionPortDescription *> *inputs;
@property (readonly) NSArray<AVAudioSessionPortDescription *> *outputs;
@end

@interface AVAudioSession : NSObject

+ (nonnull AVAudioSession *)sharedInstance;

@property (readonly) float outputVolume;

- (BOOL)setActive:(BOOL)active error:(NSError **)outError;
- (BOOL)setActive:(BOOL)active withOptions:(AVAudioSessionSetActiveOptions)options error:(NSError **)outError;

- (BOOL)setCategory:(AVAudioSessionCategory)category error:(NSError **)outError;
- (BOOL)setCategory:(AVAudioSessionCategory)category withOptions:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
- (BOOL)setCategory:(AVAudioSessionCategory)category mode:(AVAudioSessionMode)mode options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
- (BOOL)setCategory:(AVAudioSessionCategory)category mode:(AVAudioSessionMode)mode routeSharingPolicy:(AVAudioSessionRouteSharingPolicy)policy options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
@property (readonly) AVAudioSessionCategory category;
@property (readonly) AVAudioSessionCategoryOptions categoryOptions;
@property (readonly) AVAudioSessionRouteSharingPolicy routeSharingPolicy;

- (BOOL)setMode:(AVAudioSessionMode)mode error:(NSError **)outError;
@property (readonly) AVAudioSessionMode mode;

@property (readonly) double sampleRate;
- (BOOL)setPreferredSampleRate:(double)sampleRate error:(NSError **)outError;
@property (readonly) double preferredSampleRate;
@property (readonly) NSTimeInterval inputLatency;
@property (readonly) NSTimeInterval outputLatency;
@property (readonly) NSTimeInterval IOBufferDuration;
- (BOOL)setPreferredIOBufferDuration:(NSTimeInterval)duration error:(NSError **)outError;
@property (readonly) NSTimeInterval preferredIOBufferDuration;
@property (readonly) NSInteger inputNumberOfChannels;
@property (readonly) NSInteger outputNumberOfChannels;
- (BOOL)overrideOutputAudioPort:(AVAudioSessionPortOverride)portOverride error:(NSError **)outError;
- (BOOL)setAllowHapticsAndSystemSoundsDuringRecording:(BOOL)inValue error:(NSError **)outError;
@property (readonly) BOOL allowHapticsAndSystemSoundsDuringRecording;

- (BOOL)setPreferredInputNumberOfChannels:(NSInteger)count error:(NSError **)outError;
@property (readonly) NSInteger preferredInputNumberOfChannels;
- (BOOL)setPreferredOutputNumberOfChannels:(NSInteger)count error:(NSError **)outError;
@property (readonly) NSInteger preferredOutputNumberOfChannels;
@property (readonly) NSInteger maximumInputNumberOfChannels;
@property (readonly) NSInteger maximumOutputNumberOfChannels;

- (BOOL)setSupportsMultichannelContent:(BOOL)inValue error:(NSError **)outError;
@property (readonly) BOOL supportsMultichannelContent;
@property (readonly, nonatomic) NSArray<AVAudioSessionCategory> *availableCategories API_AVAILABLE(ios(9.0), watchos(2.0), tvos(9.0)) API_UNAVAILABLE(macos);
@property (readonly) NSArray<AVAudioSessionMode> *availableModes API_AVAILABLE(ios(9.0), watchos(2.0), tvos(9.0)) API_UNAVAILABLE(macos);
- (BOOL)setPrefersNoInterruptionsFromSystemAlerts:(BOOL)inValue error:(NSError**)outError API_AVAILABLE(ios(14.5), watchos(7.3), tvos(14.5)) API_UNAVAILABLE(macos);
@property (readonly, nonatomic) BOOL prefersNoInterruptionsFromSystemAlerts API_AVAILABLE(ios(14.5), watchos(7.3), tvos(14.5)) API_UNAVAILABLE(macos);
@property(readonly) AVAudioSessionRenderingMode renderingMode API_AVAILABLE(ios(17.2), tvos(17.2)) API_UNAVAILABLE(watchos, macos, visionos);
- (BOOL)setPrefersEchoCancelledInput:(BOOL)value error:(NSError **)error API_AVAILABLE(ios(18.2)) API_UNAVAILABLE(tvos, watchos, macos, visionos);
@property (readonly, nonatomic) BOOL prefersEchoCancelledInput API_AVAILABLE(ios(18.2)) API_UNAVAILABLE(tvos, watchos, macos, visionos);
@property (readonly, nonatomic) BOOL isEchoCancelledInputEnabled API_AVAILABLE(ios(18.2)) API_UNAVAILABLE(tvos, watchos, macos, visionos);
@property(readonly, nonatomic) BOOL isEchoCancelledInputAvailable API_AVAILABLE(ios(18.2)) API_UNAVAILABLE(watchos, tvos) API_UNAVAILABLE(macos);
- (BOOL)setOutputMuted:(BOOL)muted error:(NSError **)outError API_AVAILABLE(ios(26.0)) API_UNAVAILABLE(watchos, tvos, visionos, macos);
@property(readonly, getter=isOutputMuted) BOOL outputMuted API_AVAILABLE(ios(26.0)) API_UNAVAILABLE(watchos, tvos, visionos, macos);
- (void)activateWithOptions:(AVAudioSessionActivationOptions)options completionHandler:(void (^)(BOOL activated, NSError * _Nullable error))handler API_AVAILABLE(watchos(5.0)) API_UNAVAILABLE(ios, tvos) API_UNAVAILABLE(macos, macCatalyst);
- (BOOL)setPreferredInputOrientation:(AVAudioStereoOrientation)orientation error:(NSError **)outError API_AVAILABLE(ios(14.0)) API_UNAVAILABLE(watchos, tvos, macos);
@property (readonly) AVAudioStereoOrientation preferredInputOrientation API_AVAILABLE(ios(14.0)) API_UNAVAILABLE(watchos, tvos, macos);
@property (readonly) AVAudioStereoOrientation inputOrientation API_AVAILABLE(ios(14.0)) API_UNAVAILABLE(watchos, tvos, macos);
- (BOOL)setInputGain:(float)gain error:(NSError **)outError API_AVAILABLE(ios(6.0), tvos(9.0)) API_UNAVAILABLE(watchos, macos);
@property (readonly) float inputGain API_AVAILABLE(ios(6.0), tvos(9.0)) API_UNAVAILABLE(watchos, macos);
@property (readonly, getter=isInputGainSettable) BOOL inputGainSettable API_AVAILABLE(ios(6.0), tvos(9.0)) API_UNAVAILABLE(watchos, macos);
@property(readonly) NSArray<AVAudioChannelLayout*>* supportedOutputChannelLayouts API_AVAILABLE(ios(17.2), tvos(17.2)) API_UNAVAILABLE(watchos, macos, visionos);
@property (readonly, getter=isOtherAudioPlaying) BOOL otherAudioPlaying API_AVAILABLE(ios(6.0), watchos(2.0), tvos(9.0)) API_UNAVAILABLE(macos);
@property (readonly) BOOL secondaryAudioShouldBeSilencedHint API_AVAILABLE(ios(8.0), watchos(2.0), tvos(9.0)) API_UNAVAILABLE(macos);
@property(readonly) AVAudioSessionPromptStyle promptStyle API_AVAILABLE(ios(13.0), watchos(6.0), tvos(13.0)) API_UNAVAILABLE(macos);
- (BOOL)setAggregatedIOPreference:(AVAudioSessionIOType)inIOType error:(NSError **)outError API_AVAILABLE(ios(10.0)) API_UNAVAILABLE(tvos, watchos, macos);
- (BOOL) setPrefersInterruptionOnRouteDisconnect:(BOOL)inValue error:(NSError **)outError API_AVAILABLE(ios(17.0), watchos(10.0), tvos(17.0)) API_UNAVAILABLE(macos);
@property(readonly) BOOL prefersInterruptionOnRouteDisconnect API_AVAILABLE(ios(17.0), watchos(10.0), tvos(17.0)) API_UNAVAILABLE(macos);
- (BOOL)setPreferredMicrophoneInjectionMode:(AVAudioSessionMicrophoneInjectionMode)inValue error:(NSError**)outError API_AVAILABLE(ios(18.2), visionos(2.2)) API_UNAVAILABLE(tvos, watchos, macos);
@property(readonly) AVAudioSessionMicrophoneInjectionMode preferredMicrophoneInjectionMode API_AVAILABLE(ios(18.2), visionos(2.2)) API_UNAVAILABLE(tvos, watchos, macos);
@property(readonly) BOOL isMicrophoneInjectionAvailable API_AVAILABLE(ios(18.2), visionos(2.2)) API_UNAVAILABLE(tvos, watchos, macos);
- (BOOL)setIntendedSpatialExperience:(AVAudioSessionSpatialExperience)intendedSpatialExperience options:(nullable NSDictionary<AVAudioSessionSpatialExperienceOption, id>*)options error:(NSError**)error API_AVAILABLE(visionos(1.0)) API_UNAVAILABLE(ios, watchos, tvos, macos);
@property (readonly, nonatomic) AVAudioSessionSpatialExperience intendedSpatialExperience API_AVAILABLE(visionos(1.0)) API_UNAVAILABLE(ios, watchos, tvos, macos);
@property (readonly, nonatomic, nullable) NSDictionary<AVAudioSessionSpatialExperienceOption, id>* intendedSpatialExperienceOptions API_AVAILABLE(visionos(1.0)) API_UNAVAILABLE(ios, watchos, tvos, macos);
@property(readonly) BOOL isNowPlayingCandidate API_AVAILABLE(visionos(1.0)) API_UNAVAILABLE(ios, watchos, tvos, macos);
- (BOOL)setIsNowPlayingCandidate:(BOOL)inValue error:(NSError **)outError API_AVAILABLE(visionos(1.0)) API_UNAVAILABLE(ios, watchos, tvos, macos);

@end

typedef NS_ENUM(NSUInteger, AVAudioSessionRecordPermission) {
    AVAudioSessionRecordPermissionUndetermined = 'undt',
    AVAudioSessionRecordPermissionDenied = 'deny',
    AVAudioSessionRecordPermissionGranted = 'grnt',
};

@interface AVAudioSession (AVAudioSessionRecordPermission)
@property (readonly) AVAudioSessionRecordPermission recordPermission;
- (void)requestRecordPermission:(void (^)(BOOL granted))response;
@end

@interface AVAudioSession (AVAudioSessionRoute)
@property (readonly) AVAudioSessionRouteDescription *currentRoute;
@property (readonly, nullable) NSArray<AVAudioSessionPortDescription *> *availableInputs;
@property (readonly, getter=isInputAvailable) BOOL inputAvailable;
@property (readonly, nullable) AVAudioSessionPortDescription *preferredInput;
- (BOOL)setPreferredInput:(nullable AVAudioSessionPortDescription *)inPort error:(NSError **)outError;
@property (readonly, nullable) NSArray<AVAudioSessionDataSourceDescription *> *inputDataSources;
@property (readonly, nullable) AVAudioSessionDataSourceDescription *inputDataSource;
- (BOOL)setInputDataSource:(nullable AVAudioSessionDataSourceDescription *)dataSource error:(NSError **)outError;
@property (readonly, nullable) NSArray<AVAudioSessionDataSourceDescription *> *outputDataSources;
@property (readonly, nullable) AVAudioSessionDataSourceDescription *outputDataSource;
- (BOOL)setOutputDataSource:(nullable AVAudioSessionDataSourceDescription *)dataSource error:(NSError **)outError;
@end

NS_ASSUME_NONNULL_END
