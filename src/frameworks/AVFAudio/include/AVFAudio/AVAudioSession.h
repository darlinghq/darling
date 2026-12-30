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

typedef NSString * AVAudioSessionCategory NS_TYPED_ENUM;
typedef NSString * AVAudioSessionMode NS_TYPED_ENUM;
typedef NSString * AVAudioSessionPort NS_TYPED_ENUM;

/* Categories */
extern NSString *const AVAudioSessionCategoryAmbient;
extern NSString *const AVAudioSessionCategorySoloAmbient;
extern NSString *const AVAudioSessionCategoryPlayback;
extern NSString *const AVAudioSessionCategoryRecord;
extern NSString *const AVAudioSessionCategoryPlayAndRecord;
extern NSString *const AVAudioSessionCategoryMultiRoute;

/* Modes */
extern NSString *const AVAudioSessionModeDefault;
extern NSString *const AVAudioSessionModeVoiceChat;
extern NSString *const AVAudioSessionModeGameChat;
extern NSString *const AVAudioSessionModeVideoRecording;
extern NSString *const AVAudioSessionModeMeasurement;
extern NSString *const AVAudioSessionModeMoviePlayback;
extern NSString *const AVAudioSessionModeVideoChat;
extern NSString *const AVAudioSessionModeSpokenAudio;
extern NSString *const AVAudioSessionModeSpatialCapture;
extern NSString *const AVAudioSessionModeVoicePrompt;

/* Notifications */
extern NSString *const AVAudioSessionInterruptionNotification;
extern NSString *const AVAudioSessionRouteChangeNotification;
extern NSString *const AVAudioSessionMediaServicesWereLostNotification;
extern NSString *const AVAudioSessionMediaServicesWereResetNotification;
extern NSString *const AVAudioSessionSilenceSecondaryAudioHintNotification;
extern NSString *const AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification;

/* Notification userInfo Keys */
extern NSString *const AVAudioSessionInterruptionTypeKey;
extern NSString *const AVAudioSessionInterruptionOptionKey;
extern NSString *const AVAudioSessionInterruptionReasonKey;
extern NSString *const AVAudioSessionRouteChangeReasonKey;
extern NSString *const AVAudioSessionRouteChangePreviousRouteKey;
extern NSString *const AVAudioSessionSilenceSecondaryAudioHintTypeKey;
extern NSString *const AVAudioSessionSpatialAudioEnabledKey;

/* Port types */
extern NSString *const AVAudioSessionPortBuiltInMic;
extern NSString *const AVAudioSessionPortBuiltInSpeaker;
extern NSString *const AVAudioSessionPortBuiltInReceiver;
extern NSString *const AVAudioSessionPortHeadphones;
extern NSString *const AVAudioSessionPortBluetoothHFP;
extern NSString *const AVAudioSessionPortBluetoothA2DP;
extern NSString *const AVAudioSessionPortBluetoothLE;
extern NSString *const AVAudioSessionPortCarAudio;
extern NSString *const AVAudioSessionPortAirPlay;
extern NSString *const AVAudioSessionPortLineIn;
extern NSString *const AVAudioSessionPortLineOut;
extern NSString *const AVAudioSessionPortHDMI;
extern NSString *const AVAudioSessionPortDisplayPort;
extern NSString *const AVAudioSessionPortHeadsetMic;
extern NSString *const AVAudioSessionPortUSBAudio;
extern NSString *const AVAudioSessionPortPCI;
extern NSString *const AVAudioSessionPortFireWire;
extern NSString *const AVAudioSessionPortVirtual;
extern NSString *const AVAudioSessionPortAVB;
extern NSString *const AVAudioSessionPortThunderbolt;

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

@class AVAudioSessionDataSourceDescription;

// An audio input or output of a route.
@interface AVAudioSessionPortDescription : NSObject {
@private
    NSString *_portType;
    NSString *_portName;
    NSString *_UID;
}
@property (readonly) NSString *portType;
@property (readonly) NSString *portName;
@property (readonly) NSString *UID;
@property (readonly) BOOL hasHardwareVoiceCallProcessing;
@property (readonly, getter=isSpatialAudioEnabled) BOOL spatialAudioEnabled;
@property (readonly) NSArray *channels;
@property (readonly) NSArray<AVAudioSessionDataSourceDescription *> *dataSources;
@property (readonly) AVAudioSessionDataSourceDescription *selectedDataSource;
@property (readonly) AVAudioSessionDataSourceDescription *preferredDataSource;
- (BOOL)setPreferredDataSource:(AVAudioSessionDataSourceDescription *)dataSource error:(NSError **)outError;
@end

// The inputs and outputs audio currently goes through.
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

- (BOOL)setCategory:(NSString *)category error:(NSError **)outError;
- (BOOL)setCategory:(NSString *)category withOptions:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
- (BOOL)setCategory:(NSString *)category mode:(NSString *)mode options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
- (BOOL)setCategory:(NSString *)category mode:(NSString *)mode routeSharingPolicy:(AVAudioSessionRouteSharingPolicy)policy options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError;
- (NSString *)category;
@property (readonly) AVAudioSessionCategoryOptions categoryOptions;
@property (readonly) AVAudioSessionRouteSharingPolicy routeSharingPolicy;

- (BOOL)setMode:(NSString *)mode error:(NSError **)outError;
- (NSString *)mode;

- (double)sampleRate;
- (BOOL)setPreferredSampleRate:(double)sampleRate error:(NSError **)outError;
@property (readonly) double preferredSampleRate;
@property (readonly) NSTimeInterval inputLatency;
@property (readonly) NSTimeInterval outputLatency;
@property (readonly) NSTimeInterval IOBufferDuration;
- (BOOL)setPreferredIOBufferDuration:(NSTimeInterval)duration error:(NSError **)outError;
@property (readonly) NSTimeInterval preferredIOBufferDuration;
- (NSInteger)inputNumberOfChannels;
- (NSInteger)outputNumberOfChannels;

- (BOOL)setPreferredInputNumberOfChannels:(NSInteger)count error:(NSError **)outError;
@property (readonly) NSInteger preferredInputNumberOfChannels;
- (BOOL)setPreferredOutputNumberOfChannels:(NSInteger)count error:(NSError **)outError;
@property (readonly) NSInteger preferredOutputNumberOfChannels;
@property (readonly) NSInteger maximumInputNumberOfChannels;
@property (readonly) NSInteger maximumOutputNumberOfChannels;

- (BOOL)setSupportsMultichannelContent:(BOOL)inValue error:(NSError **)outError;
@property (readonly) BOOL supportsMultichannelContent;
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
@property (readonly) NSArray<AVAudioSessionPortDescription *> *availableInputs;
@property (readonly) AVAudioSessionPortDescription *preferredInput;
- (BOOL)setPreferredInput:(AVAudioSessionPortDescription *)inPort error:(NSError **)outError;
@end
