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

#import <AVFAudio/AVAudioApplication.h>
#import <AVFAudio/AVAudioSession.h>
#import "AVFAudioStub.h"
#import "AVAudioSessionInternal.h"
#include <stdatomic.h>

// The values of these constants are those of macOS 27.3, except for the spatial experience options.
AVAudioSessionLocation const AVAudioSessionLocationUpper = @"Upper";
AVAudioSessionLocation const AVAudioSessionLocationLower = @"Lower";
AVAudioSessionOrientation const AVAudioSessionOrientationLeft = @"Left";
AVAudioSessionOrientation const AVAudioSessionOrientationRight = @"Right";
AVAudioSessionPort const AVAudioSessionPortContinuityMicrophone = @"ContinuityMicrophone";
AVAudioSessionCategory const AVAudioSessionCategoryAudioProcessing = @"AVAudioSessionCategoryAudioProcessing";
AVAudioSessionMode const AVAudioSessionModeShortFormVideo = @"AVAudioSessionModeShortFormVideo";
AVAudioSessionMode const AVAudioSessionModeDualRoute = @"AVAudioSessionModeDualRoute";
NSNotificationName const AVAudioSessionRenderingModeChangeNotification = @"AVAudioSessionRenderingModeChangeNotification";
NSNotificationName const AVAudioSessionRenderingCapabilitiesChangeNotification = @"AVAudioSessionRenderingCapabilitiesChangeNotification";
NSNotificationName const AVAudioSessionMicrophoneInjectionCapabilitiesChangeNotification = @"AVAudioSessionMicrophoneInjectionCapabilitiesChangeNotification";
NSNotificationName const AVAudioSessionOutputMuteStateChangeNotification = @"AVAudioSessionOutputMuteStateChangeNotification";
NSString *const AVAudioSessionMuteStateKey = @"AVAudioSessionMuteStateKey";
NSNotificationName const AVAudioSessionUserIntentToUnmuteOutputNotification = @"AVAudioSessionUserIntentToUnmuteOutputNotification";
NSString *const AVAudioSessionInterruptionWasSuspendedKey = @"AVAudioSessionInterruptionWasSuspendedKey";
NSString *const AVAudioSessionRenderingModeNewRenderingModeKey = @"AVAudioSessionRenderingModeNewRenderingModeKey";
NSString *const AVAudioSessionMicrophoneInjectionIsAvailableKey = @"AVAudioSessionMicrophoneInjectionIsAvailableKey";
NSNotificationName const AVAudioSessionAvailableInputsChangeNotification = @"AVAudioSessionAvailableInputsChangeNotification";
// GUESS: macOS does not export these three; they follow the naming of the other constants.
AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionSoundStageSize = @"AVAudioSessionSpatialExperienceOptionSoundStageSize";
AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionAnchoringStrategy = @"AVAudioSessionSpatialExperienceOptionAnchoringStrategy";
AVAudioSessionSpatialExperienceOption AVAudioSessionSpatialExperienceOptionSceneIdentifier = @"AVAudioSessionSpatialExperienceOptionSceneIdentifier";

/* Categories */
NSString *const AVAudioSessionCategoryAmbient = @"AVAudioSessionCategoryAmbient";
NSString *const AVAudioSessionCategorySoloAmbient = @"AVAudioSessionCategorySoloAmbient";
NSString *const AVAudioSessionCategoryPlayback = @"AVAudioSessionCategoryPlayback";
NSString *const AVAudioSessionCategoryRecord = @"AVAudioSessionCategoryRecord";
NSString *const AVAudioSessionCategoryPlayAndRecord = @"AVAudioSessionCategoryPlayAndRecord";
NSString *const AVAudioSessionCategoryMultiRoute = @"AVAudioSessionCategoryMultiRoute";

/* Modes */
NSString *const AVAudioSessionModeDefault = @"AVAudioSessionModeDefault";
NSString *const AVAudioSessionModeVoiceChat = @"AVAudioSessionModeVoiceChat";
NSString *const AVAudioSessionModeGameChat = @"AVAudioSessionModeGameChat";
NSString *const AVAudioSessionModeVideoRecording = @"AVAudioSessionModeVideoRecording";
NSString *const AVAudioSessionModeMeasurement = @"AVAudioSessionModeMeasurement";
NSString *const AVAudioSessionModeMoviePlayback = @"AVAudioSessionModeMoviePlayback";
NSString *const AVAudioSessionModeVideoChat = @"AVAudioSessionModeVideoChat";
NSString *const AVAudioSessionModeSpokenAudio = @"AVAudioSessionModeSpokenAudio";
NSString *const AVAudioSessionModeSpatialCapture = @"AVAudioSessionModeSpatialCapture";
NSString *const AVAudioSessionModeVoicePrompt = @"AVAudioSessionModeVoicePrompt";

/* Notifications */
NSString *const AVAudioSessionInterruptionNotification = @"AVAudioSessionInterruptionNotification";
NSString *const AVAudioSessionRouteChangeNotification = @"AVAudioSessionRouteChangeNotification";
NSString *const AVAudioSessionMediaServicesWereLostNotification = @"AVAudioSessionMediaServicesWereLostNotification";
NSString *const AVAudioSessionMediaServicesWereResetNotification = @"AVAudioSessionMediaServicesWereResetNotification";
NSString *const AVAudioSessionSilenceSecondaryAudioHintNotification = @"AVAudioSessionSilenceSecondaryAudioHintNotification";
NSString *const AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification = @"AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification";

/* Notification userInfo Keys */
NSString *const AVAudioSessionInterruptionTypeKey = @"AVAudioSessionInterruptionTypeKey";
NSString *const AVAudioSessionInterruptionOptionKey = @"AVAudioSessionInterruptionOptionKey";
NSString *const AVAudioSessionInterruptionReasonKey = @"AVAudioSessionInterruptionReasonKey";
NSString *const AVAudioSessionRouteChangeReasonKey = @"AVAudioSessionRouteChangeReasonKey";
NSString *const AVAudioSessionRouteChangePreviousRouteKey = @"AVAudioSessionRouteChangePreviousRouteKey";
NSString *const AVAudioSessionSilenceSecondaryAudioHintTypeKey = @"AVAudioSessionSilenceSecondaryAudioHintTypeKey";
NSString *const AVAudioSessionSpatialAudioEnabledKey = @"AVAudioSessionSpatializationEnabledKey";

/* Port types */
NSString *const AVAudioSessionPortBuiltInMic = @"MicrophoneBuiltIn";
NSString *const AVAudioSessionPortBuiltInSpeaker = @"Speaker";
NSString *const AVAudioSessionPortBuiltInReceiver = @"Receiver";
NSString *const AVAudioSessionPortHeadphones = @"Headphones";
NSString *const AVAudioSessionPortBluetoothHFP = @"BluetoothHFP";
NSString *const AVAudioSessionPortBluetoothA2DP = @"BluetoothA2DPOutput";
NSString *const AVAudioSessionPortBluetoothLE = @"BluetoothLE";
NSString *const AVAudioSessionPortCarAudio = @"CarAudio";
NSString *const AVAudioSessionPortAirPlay = @"AirPlay";
NSString *const AVAudioSessionPortLineIn = @"LineIn";
NSString *const AVAudioSessionPortLineOut = @"LineOut";
NSString *const AVAudioSessionPortHDMI = @"HDMIOutput";
NSString *const AVAudioSessionPortDisplayPort = @"DisplayPort";
// The seven below as reported by macOS 26.7.3 (black-box observation). Test: tests/src/avfaudio-session-route.m
NSString *const AVAudioSessionPortHeadsetMic = @"MicrophoneWired";
NSString *const AVAudioSessionPortUSBAudio = @"USBAudio";
NSString *const AVAudioSessionPortPCI = @"PCI";
NSString *const AVAudioSessionPortFireWire = @"FireWire";
NSString *const AVAudioSessionPortVirtual = @"Virtual";
NSString *const AVAudioSessionPortAVB = @"AVB";
NSString *const AVAudioSessionPortThunderbolt = @"Thunderbolt";

/* Orientations */
NSString *const AVAudioSessionOrientationBack = @"Back";
NSString *const AVAudioSessionOrientationFront = @"Front";
NSString *const AVAudioSessionOrientationTop = @"Top";
NSString *const AVAudioSessionOrientationBottom = @"Bottom";

/* Polar patterns */
NSString *const AVAudioSessionPolarPatternStereo = @"Stereo";
NSString *const AVAudioSessionPolarPatternCardioid = @"Cardioid";
NSString *const AVAudioSessionPolarPatternOmnidirectional = @"Omnidirectional";
NSString *const AVAudioSessionPolarPatternSubcardioid = @"Subcardioid";

/*
 * Singleton session state.
 * Note: Access is kept simple and static here; on modern macOS AVAudioSession
 * is thread-safe. Audio playback is single-threaded in Darling's current stubs.
 */
static NSString *g_category = nil;
static NSString *g_mode = nil;
static atomic_bool g_active;
static AVAudioSessionCategoryOptions g_categoryOptions = 0;
static AVAudioSessionRouteSharingPolicy g_routeSharingPolicy = AVAudioSessionRouteSharingPolicyDefault;
static BOOL g_supportsMultichannelContent = NO;
static double g_preferredSampleRate = 44100.0;
static NSTimeInterval g_preferredIOBufferDuration = 0.0232;

static atomic_bool g_prefersNoAlertInterruptions;
static atomic_bool g_prefersRouteDisconnectInterruption = true;
static atomic_bool g_prefersEchoCancelledInput;
static _Atomic(AVAudioStereoOrientation) g_preferredInputOrientation;

// GUESS: unavailable host capabilities use ResourceNotAvailable.
static BOOL sessionResult(NSError **error, AVAudioSessionErrorCode code)
{
    if (error)
        *error = code == AVAudioSessionErrorCodeNone ? nil :
            [NSError errorWithDomain: NSOSStatusErrorDomain code: code userInfo: nil];
    return code == AVAudioSessionErrorCodeNone;
}

static const AudioObjectPropertyAddress inputGainAddress = {
    kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMain
};

static BOOL inputGainSettable(AudioObjectID device)
{
    Boolean settable = 0;
    return device != kAudioObjectUnknown &&
        AudioObjectIsPropertySettable(device, &inputGainAddress, &settable) == noErr && settable;
}

@implementation AVAudioSession

+ (AVAudioSession *)sharedInstance
{
    static AVAudioSession *instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        instance = [[self alloc] init];
        g_category = [AVAudioSessionCategorySoloAmbient copy];
        g_mode = [AVAudioSessionModeDefault copy];
        g_active = NO;
    });
    return instance;
}

- (BOOL)setActive:(BOOL)active error:(NSError **)outError
{
    g_active = active;
    if (outError) *outError = nil;
    return YES;
}

- (BOOL)setActive:(BOOL)active withOptions:(AVAudioSessionSetActiveOptions)options error:(NSError **)outError
{
    (void)options;
    return [self setActive:active error:outError];
}

// The answers of AVAudioApplication: Darling asks no permission for audio input, the host decides what a
// program can record.
- (AVAudioSessionRecordPermission)recordPermission
{
    return AVAudioSessionRecordPermissionGranted;
}

- (void)requestRecordPermission:(void (^)(BOOL))response
{
    [AVAudioApplication requestRecordPermissionWithCompletionHandler:response];
}

- (BOOL)setCategory:(NSString *)category error:(NSError **)outError
{
    if (g_category != category) {
        [g_category release];
        g_category = [category copy];
    }
    if (outError) *outError = nil;
    return YES;
}

/* iOS's: the options (mixing with others, ducking, the speaker) change nothing here. */
- (BOOL)setCategory:(NSString *)category withOptions:(AVAudioSessionCategoryOptions)options error:(NSError **)outError
{
    g_categoryOptions = options;
    return [self setCategory:category error:outError];
}

- (BOOL)setCategory:(NSString *)category mode:(NSString *)mode options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError
{
    g_categoryOptions = options;
    return [self setCategory:category error:outError] && [self setMode:mode error:outError];
}

/* The policy is recorded and reported back; there is no AirPlay to route long-form audio to. */
- (BOOL)setCategory:(NSString *)category mode:(NSString *)mode routeSharingPolicy:(AVAudioSessionRouteSharingPolicy)policy options:(AVAudioSessionCategoryOptions)options error:(NSError **)outError
{
    g_routeSharingPolicy = policy;
    return [self setCategory:category mode:mode options:options error:outError];
}

- (AVAudioSessionCategoryOptions)categoryOptions
{
    return g_categoryOptions;
}

- (AVAudioSessionRouteSharingPolicy)routeSharingPolicy
{
    return g_routeSharingPolicy;
}

- (NSString *)category
{
    return g_category ?: AVAudioSessionCategorySoloAmbient;
}

- (BOOL)setMode:(NSString *)mode error:(NSError **)outError
{
    if (g_mode != mode) {
        [g_mode release];
        g_mode = [mode copy];
    }
    if (outError) *outError = nil;
    return YES;
}

- (NSString *)mode
{
    return g_mode ?: AVAudioSessionModeDefault;
}

- (double)sampleRate
{
    return 44100.0;
}

- (BOOL)setPreferredSampleRate:(double)sampleRate error:(NSError **)outError
{
    g_preferredSampleRate = sampleRate;
    if (outError) *outError = nil;
    return YES;
}

- (double)preferredSampleRate
{
    return g_preferredSampleRate;
}

- (NSTimeInterval)inputLatency
{
    return 0.0;
}

- (NSTimeInterval)outputLatency
{
    return 0.0;
}

- (NSTimeInterval)IOBufferDuration
{
    return g_preferredIOBufferDuration;
}

- (BOOL)setPreferredIOBufferDuration:(NSTimeInterval)duration error:(NSError **)outError
{
    g_preferredIOBufferDuration = duration;
    if (outError) *outError = nil;
    return YES;
}

- (NSTimeInterval)preferredIOBufferDuration
{
    return g_preferredIOBufferDuration;
}

- (NSInteger)inputNumberOfChannels
{
    return 1;
}

- (NSInteger)outputNumberOfChannels
{
    return 2;
}

/* The built-in route is a mono microphone and a stereo speaker. Like iOS, a preference beyond
   what the route has succeeds but leaves the channel count as it is. */
- (BOOL)setPreferredInputNumberOfChannels:(NSInteger)count error:(NSError **)outError
{
    if (outError) *outError = nil;
    return YES;
}

- (NSInteger)preferredInputNumberOfChannels { return 1; }

- (BOOL)setPreferredOutputNumberOfChannels:(NSInteger)count error:(NSError **)outError
{
    if (outError) *outError = nil;
    return YES;
}

- (NSInteger)preferredOutputNumberOfChannels { return 2; }
- (NSInteger)maximumInputNumberOfChannels { return 1; }
- (NSInteger)maximumOutputNumberOfChannels { return 2; }

- (BOOL)setSupportsMultichannelContent:(BOOL)inValue error:(NSError **)outError
{
    g_supportsMultichannelContent = inValue;
    if (outError) *outError = nil;
    return YES;
}

- (BOOL)supportsMultichannelContent
{
    return g_supportsMultichannelContent;
}

- (NSArray<AVAudioSessionCategory> *)availableCategories
{
    return @[AVAudioSessionCategoryAmbient, AVAudioSessionCategorySoloAmbient,
        AVAudioSessionCategoryPlayback, AVAudioSessionCategoryRecord,
        AVAudioSessionCategoryPlayAndRecord, AVAudioSessionCategoryMultiRoute,
        AVAudioSessionCategoryAudioProcessing];
}

- (NSArray<AVAudioSessionMode> *)availableModes
{
    return @[AVAudioSessionModeDefault, AVAudioSessionModeVoiceChat,
        AVAudioSessionModeGameChat, AVAudioSessionModeVideoRecording,
        AVAudioSessionModeMeasurement, AVAudioSessionModeMoviePlayback,
        AVAudioSessionModeVideoChat, AVAudioSessionModeSpokenAudio,
        AVAudioSessionModeSpatialCapture, AVAudioSessionModeVoicePrompt,
        AVAudioSessionModeShortFormVideo, AVAudioSessionModeDualRoute];
}

- (BOOL)setPrefersNoInterruptionsFromSystemAlerts:(BOOL)inValue error:(NSError **)outError
{
    [self willChangeValueForKey: @"prefersNoInterruptionsFromSystemAlerts"];
    atomic_store(&g_prefersNoAlertInterruptions, inValue);
    [self didChangeValueForKey: @"prefersNoInterruptionsFromSystemAlerts"];
    return sessionResult(outError, AVAudioSessionErrorCodeNone);
}

- (BOOL)prefersNoInterruptionsFromSystemAlerts
{
    return atomic_load(&g_prefersNoAlertInterruptions);
}

- (BOOL)setPrefersInterruptionOnRouteDisconnect:(BOOL)inValue error:(NSError **)outError
{
    [self willChangeValueForKey: @"prefersInterruptionOnRouteDisconnect"];
    atomic_store(&g_prefersRouteDisconnectInterruption, inValue);
    [self didChangeValueForKey: @"prefersInterruptionOnRouteDisconnect"];
    return sessionResult(outError, AVAudioSessionErrorCodeNone);
}

- (BOOL)prefersInterruptionOnRouteDisconnect
{
    return atomic_load(&g_prefersRouteDisconnectInterruption);
}

- (BOOL)setPrefersEchoCancelledInput:(BOOL)value error:(NSError **)error
{
    if (value && (![[self category] isEqualToString: AVAudioSessionCategoryPlayAndRecord] ||
                  ![[self mode] isEqualToString: AVAudioSessionModeDefault]))
        return sessionResult(error, AVAudioSessionErrorCodeIncompatibleCategory);
    // GUESS: keep a valid preference even if the current route cannot satisfy it.
    [self willChangeValueForKey: @"prefersEchoCancelledInput"];
    atomic_store(&g_prefersEchoCancelledInput, value);
    [self didChangeValueForKey: @"prefersEchoCancelledInput"];
    return sessionResult(error, AVAudioSessionErrorCodeNone);
}

- (BOOL)prefersEchoCancelledInput
{
    return atomic_load(&g_prefersEchoCancelledInput);
}

- (BOOL)isEchoCancelledInputEnabled
{
    return NO;
}

- (BOOL)isEchoCancelledInputAvailable
{
    return NO;
}

- (BOOL)setOutputMuted:(BOOL)muted error:(NSError **)outError
{
    // The session does not control the process's output streams.
    return sessionResult(outError, muted ? AVAudioSessionErrorCodeResourceNotAvailable : AVAudioSessionErrorCodeNone);
}

- (BOOL)isOutputMuted
{
    return NO;
}

- (void)activateWithOptions:(AVAudioSessionActivationOptions)options completionHandler:(void (^)(BOOL activated, NSError * _Nullable error))handler
{
    // Complete asynchronously on the main dispatch queue.
    dispatch_async(dispatch_get_main_queue(), ^{
        NSError *error = nil;
        BOOL activated = options == AVAudioSessionActivationOptionNone
            ? [self setActive: YES error: &error] : sessionResult(&error, AVAudioSessionErrorCodeBadParam);
        if (handler)
            handler(activated, error);
    });
}

- (BOOL)setPreferredInputOrientation:(AVAudioStereoOrientation)orientation error:(NSError **)outError
{
    if (orientation < AVAudioStereoOrientationNone || orientation > AVAudioStereoOrientationLandscapeLeft)
        return sessionResult(outError, AVAudioSessionErrorCodeBadParam);
    [self willChangeValueForKey: @"preferredInputOrientation"];
    atomic_store(&g_preferredInputOrientation, orientation);
    [self didChangeValueForKey: @"preferredInputOrientation"];
    return sessionResult(outError, AVAudioSessionErrorCodeNone);
}

- (AVAudioStereoOrientation)preferredInputOrientation
{
    return atomic_load(&g_preferredInputOrientation);
}

- (AVAudioStereoOrientation)inputOrientation
{
    // The input path has no orientation-dependent stereo capture.
    return AVAudioStereoOrientationNone;
}

// GUESS: use unity gain when a route has no readable gain control.
- (float)inputGain
{
    AudioObjectID device = DarlingAudioSessionDefaultDevice(YES);
    Float32 gain = 1.0f;
    UInt32 size = sizeof(gain);
    if (device != kAudioObjectUnknown &&
        AudioObjectGetPropertyData(device, &inputGainAddress, 0, NULL, &size, &gain) == noErr)
        return gain < 0.0f ? 0.0f : gain > 1.0f ? 1.0f : gain;
    return 1.0f;
}

- (BOOL)isInputGainSettable
{
    return inputGainSettable(DarlingAudioSessionDefaultDevice(YES));
}

- (BOOL)setInputGain:(float)gain error:(NSError **)outError
{
    AVAudioSessionErrorCode code = AVAudioSessionErrorCodeBadParam;
    if (gain >= 0.0f && gain <= 1.0f) {
        AudioObjectID device = DarlingAudioSessionDefaultDevice(YES);
        code = AVAudioSessionErrorCodeResourceNotAvailable;
        if (inputGainSettable(device) &&
            AudioObjectSetPropertyData(device, &inputGainAddress, 0, NULL, sizeof(gain), &gain) == noErr)
            code = AVAudioSessionErrorCodeNone;
    }
    return sessionResult(outError, code);
}

// GUESS: the session does not select a rendering mode for ordinary streams.
- (AVAudioSessionRenderingMode)renderingMode
{
    return AVAudioSessionRenderingModeNotApplicable;
}

- (NSArray<AVAudioChannelLayout *> *)supportedOutputChannelLayouts
{
    return @[];
}

- (BOOL)isOtherAudioPlaying
{
    // Core Audio does not provide playback state for other applications.
    return NO;
}

- (BOOL)secondaryAudioShouldBeSilencedHint
{
    return NO;
}

// What macOS 27.3 answers for a session that is not active.
- (AVAudioSessionPromptStyle)promptStyle
{
    return AVAudioSessionPromptStyleNone;
}

- (BOOL)setAggregatedIOPreference:(AVAudioSessionIOType)inIOType error:(NSError **)outError
{
    switch (inIOType) {
    case AVAudioSessionIOTypeNotSpecified:
        // The default uses the separate host input and output routes.
        return sessionResult(outError, AVAudioSessionErrorCodeNone);
    case AVAudioSessionIOTypeAggregated:
        if (![[self category] isEqualToString: AVAudioSessionCategoryPlayAndRecord])
            return sessionResult(outError, AVAudioSessionErrorCodeIncompatibleCategory);
        return sessionResult(outError, AVAudioSessionErrorCodeResourceNotAvailable);
    default:
        return sessionResult(outError, AVAudioSessionErrorCodeBadParam);
    }
}

- (BOOL)setPreferredMicrophoneInjectionMode:(AVAudioSessionMicrophoneInjectionMode)inValue error:(NSError **)outError
{
    switch (inValue) {
    case AVAudioSessionMicrophoneInjectionModeNone:
        return sessionResult(outError, AVAudioSessionErrorCodeNone);
    case AVAudioSessionMicrophoneInjectionModeSpokenAudio:
        return sessionResult(outError, AVAudioSessionErrorCodeResourceNotAvailable);
    default:
        return sessionResult(outError, AVAudioSessionErrorCodeBadParam);
    }
}

- (AVAudioSessionMicrophoneInjectionMode)preferredMicrophoneInjectionMode
{
    return AVAudioSessionMicrophoneInjectionModeNone;
}

- (BOOL)isMicrophoneInjectionAvailable
{
    return NO;
}

- (BOOL)setIntendedSpatialExperience:(AVAudioSessionSpatialExperience)intendedSpatialExperience options:(NSDictionary<AVAudioSessionSpatialExperienceOption, id> *)options error:(NSError **)error
{
    if (intendedSpatialExperience < AVAudioSessionSpatialExperienceHeadTracked ||
        intendedSpatialExperience > AVAudioSessionSpatialExperienceBypassed)
        return sessionResult(error, AVAudioSessionErrorCodeBadParam);
    if (intendedSpatialExperience == AVAudioSessionSpatialExperienceBypassed && ![options count])
        return sessionResult(error, AVAudioSessionErrorCodeNone);
    return sessionResult(error, AVAudioSessionErrorCodeResourceNotAvailable);
}

// GUESS: report bypassed spatial processing on an ordinary route.
- (AVAudioSessionSpatialExperience)intendedSpatialExperience
{
    return AVAudioSessionSpatialExperienceBypassed;
}

- (NSDictionary<AVAudioSessionSpatialExperienceOption, id> *)intendedSpatialExperienceOptions
{
    return nil;
}

- (BOOL)isNowPlayingCandidate
{
    return NO;
}

- (BOOL)setIsNowPlayingCandidate:(BOOL)inValue error:(NSError **)outError
{
    return sessionResult(outError, inValue ? AVAudioSessionErrorCodeResourceNotAvailable : AVAudioSessionErrorCodeNone);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    // Methods that are not implemented are accepted and ignored.
}

@end
