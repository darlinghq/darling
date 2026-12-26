/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ToneLibrary/ToneLibrary.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "ToneLibrary.m must be compiled with MRC (-fno-objc-arc)"
#endif

TONELIBRARY_EXPORT NSString * const TLAlertErrorDomain = @"TLAlertErrorDomain";
TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityFriendsGoalAttained = @"TLAlertTopicActivityFriendsGoalAttained";
TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityGoalAttained = @"TLAlertTopicActivityGoalAttained";
TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityGoalBehind = @"TLAlertTopicActivityGoalBehind";
TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmGoToSleep = @"TLAlertTopicAlarmGoToSleep";
TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmNightstand = @"TLAlertTopicAlarmNightstand";
TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmWakeUp = @"TLAlertTopicAlarmWakeUp";
TONELIBRARY_EXPORT NSString * const TLAlertTopicAppNotificationCriticalAlert = @"TLAlertTopicAppNotificationCriticalAlert";
TONELIBRARY_EXPORT NSString * const TLAlertTopicAppNotificationFirstParty = @"TLAlertTopicAppNotificationFirstParty";
TONELIBRARY_EXPORT NSString * const TLAlertTopicEmergencyNonInterrupting = @"TLAlertTopicEmergencyNonInterrupting";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingReminder = @"TLAlertTopicHandwashingReminder";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionEnd = @"TLAlertTopicHandwashingSessionEnd";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionProgressTapHaptics = @"TLAlertTopicHandwashingSessionProgressTapHaptics";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionProgressVibeHaptics = @"TLAlertTopicHandwashingSessionProgressVibeHaptics";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionStart = @"TLAlertTopicHandwashingSessionStart";
TONELIBRARY_EXPORT NSString * const TLAlertTopicHealthUrgent = @"TLAlertTopicHealthUrgent";
TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallAppNotification = @"TLAlertTopicIncomingCallAppNotification";
TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallFaceTimeGroupInvitation = @"TLAlertTopicIncomingCallFaceTimeGroupInvitation";
TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallFaceTimeParticipantJoined = @"TLAlertTopicIncomingCallFaceTimeParticipantJoined";
TONELIBRARY_EXPORT NSString * const TLAlertTopicNewMailThreaded = @"com.apple.mobilemail.bulletin-subsection.ThreadNotify";
TONELIBRARY_EXPORT NSString * const TLAlertTopicNewMailVIP = @"com.apple.mobilemail.bulletin-subsection.VIP";
TONELIBRARY_EXPORT NSString * const TLAlertTopicPassbookGeofence = @"TLAlertTopicPassbookGeofence";
TONELIBRARY_EXPORT NSString * const TLAlertTopicPassbookNFCScanComplete = @"TLAlertTopicPassbookNFCScanComplete";
TONELIBRARY_EXPORT NSString * const TLAlertTopicPhotosNotificationMemory = @"TLAlertTopicPhotosNotificationMemory";
TONELIBRARY_EXPORT NSString * const TLAlertTopicPhotosNotificationSharingPost = @"TLAlertTopicPhotosNotificationSharingPost";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSButtonChordingTimeout = @"TLAlertTopicSOSButtonChordingTimeout";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSCountdownPreannounce = @"TLAlertTopicSOSCountdownPreannounce";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSCountdownTick = @"TLAlertTopicSOSCountdownTick";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSDialStart = @"TLAlertTopicSOSDialStart";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSleepWakeDetection = @"TLAlertTopicSleepWakeDetection";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionApplianceNoise = @"TLAlertTopicSoundRecognitionApplianceNoise";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionBabyCrying = @"TLAlertTopicSoundRecognitionBabyCrying";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCarHorn = @"TLAlertTopicSoundRecognitionCarHorn";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCatMeow = @"TLAlertTopicSoundRecognitionCatMeow";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCough = @"TLAlertTopicSoundRecognitionCough";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDogBark = @"TLAlertTopicSoundRecognitionDogBark";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDoorBell = @"TLAlertTopicSoundRecognitionDoorBell";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDoorKnock = @"TLAlertTopicSoundRecognitionDoorKnock";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionFireAlarm = @"TLAlertTopicSoundRecognitionFireAlarm";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionPersonShouting = @"TLAlertTopicSoundRecognitionPersonShouting";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionSirenAlarm = @"TLAlertTopicSoundRecognitionSirenAlarm";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionSmokeAlarm = @"TLAlertTopicSoundRecognitionSmokeAlarm";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionWaterRunning = @"TLAlertTopicSoundRecognitionWaterRunning";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationBackgroundMicUsage = @"TLAlertTopicSystemNotificationBackgroundMicUsage";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationDoorbell = @"TLAlertTopicSystemNotificationDoorbell";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationElevationAlert = @"TLAlertTopicSystemNotificationElevationAlert";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationFindMyDevice = @"TLAlertTopicSystemNotificationFindMyDevice";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationGeneric = @"TLAlertTopicSystemNotificationGeneric";
TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationHeadphoneAudioExposure = @"TLAlertTopicSystemNotificationHeadphoneAudioExposure";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentExclamation = @"TLAlertTopicTextMessageAcknowledgmentExclamation";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentHaHa = @"TLAlertTopicTextMessageAcknowledgmentHaHa";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentHeart = @"TLAlertTopicTextMessageAcknowledgmentHeart";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentQuestionMark = @"TLAlertTopicTextMessageAcknowledgmentQuestionMark";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentThumbsDown = @"TLAlertTopicTextMessageAcknowledgmentThumbsDown";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentThumbsUp = @"TLAlertTopicTextMessageAcknowledgmentThumbsUp";
TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageInConversation = @"TLAlertTopicTextMessageInConversation";
TONELIBRARY_EXPORT NSString * const TLAlertTopicWalkieTalkieActiveEnd = @"TLAlertTopicWalkieTalkieActiveEnd";
TONELIBRARY_EXPORT NSString * const TLAlertTopicWalkieTalkieActiveStart = @"TLAlertTopicWalkieTalkieActiveStart";
TONELIBRARY_EXPORT NSString * const TLServiceAgentIdentifier = @"com.apple.tonelibraryd";
TONELIBRARY_EXPORT NSString * const TLServiceAgentPreferencesDomain = @"com.apple.ToneLibrary";
TONELIBRARY_EXPORT NSString * const TLServiceCommunicationErrorDomain = @"TLServiceCommunicationErrorDomain";
TONELIBRARY_EXPORT NSString * const TLServicePersistenceErrorDomain = @"TLServicePersistenceErrorDomain";
TONELIBRARY_EXPORT NSString * const TLServiceValidationErrorDomain = @"TLServiceValidationErrorDomain";
TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindAlarmWakeUp = @"alarmWakeUp";
TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindOther = @"otherTone";
TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindSystemRingtone = @"system";
TONELIBRARY_EXPORT NSString * const TLToneIdentifierNone = @"<none>";
TONELIBRARY_EXPORT NSString * const TLToneImportErrorDomain = @"TLToneImportErrorDomain";
TONELIBRARY_EXPORT NSString * const TLTonePreferencesDidChangeNotification = @"TLTonePreferencesDidChangeNotification";
TONELIBRARY_EXPORT NSString * const _TLAlertOverridePolicyDidChangeNotification = @"_TLAlertOverridePolicyDidChangeNotification";
TONELIBRARY_EXPORT NSString * const _TLAlertTopicClassroomDeemphasized = @"_TLAlertTopicClassroomDeemphasized";
TONELIBRARY_EXPORT NSString * const _TLAlertTopicIncomingCallDeemphasized = @"_TLAlertTopicIncomingCallDeemphasized";
TONELIBRARY_EXPORT NSString * const _TLToneManagerContentsChangedNotification = @"_TLToneManagerContentsChangedNotification";
TONELIBRARY_EXPORT NSString * const kToneAlbumKey = @"Album";
TONELIBRARY_EXPORT NSString * const kToneArtistKey = @"Artist";
TONELIBRARY_EXPORT NSString * const kToneArtworkFileKey = @"Artwork File";
TONELIBRARY_EXPORT NSString * const kToneDurationKey = @"Total Time";
TONELIBRARY_EXPORT NSString * const kToneFileExtensionKey = @"File Extension";
TONELIBRARY_EXPORT NSString * const kToneGenreKey = @"Genre";
TONELIBRARY_EXPORT NSString * const kToneGloballyUniqueIdentifierKey = @"GUID";
TONELIBRARY_EXPORT NSString * const kToneMediaKindAlertTone = @"tone";
TONELIBRARY_EXPORT NSString * const kToneMediaKindKey = @"Media Kind";
TONELIBRARY_EXPORT NSString * const kToneMediaKindRingtone = @"ringtone";
TONELIBRARY_EXPORT NSString * const kTonePrivateKey = @"Private";
TONELIBRARY_EXPORT NSString * const kToneProtectedContentKey = @"Protected Content";
TONELIBRARY_EXPORT NSString * const kTonePurchasedKey = @"Purchased";
TONELIBRARY_EXPORT NSString * const kToneStoreFrontIdentifierKey = @"Store Front ID";
TONELIBRARY_EXPORT NSString * const kToneStoreItemIdentifierKey = @"Store Item ID";
TONELIBRARY_EXPORT NSString * const kToneSyncIdentifierKey = @"PID";
TONELIBRARY_EXPORT NSString * const kToneTitleKey = @"Name";

/* Values observed via Darling guest runtime probe (Rung 4). */
TONELIBRARY_EXPORT const uint32_t kSystemSoundID_InvalidTone = 0xffffffffU;
TONELIBRARY_EXPORT const uint32_t kSystemSoundID_NoneTone = 0U;

static void *tl_stub_log(const char *sym)
{
	int saved_errno = errno;
	fprintf(stderr, "Stub called: %s (ToneLibrary)\n", sym);
	fflush(stderr);
	errno = saved_errno;
	return NULL;
}

/* GUESS: symbol kinds (TLLog* may be data globals), parameter lists, and return types unknown. */
#define TL_STUB_FN(name) \
	TONELIBRARY_EXPORT void *name(void) { return tl_stub_log(#name); }

TL_STUB_FN(NSStringFromTLAlertPlaybackCompletionType)
TL_STUB_FN(NSStringFromTLAlertTargetDevice)
TL_STUB_FN(NSStringFromTLAlertType)
TL_STUB_FN(TLAlertPlaybackCompletionTypeFromString)
TL_STUB_FN(TLAlertTargetDeviceFromString)
TL_STUB_FN(TLAlertTypeFromString)
TL_STUB_FN(TLLocalizedFormatString)
TL_STUB_FN(TLLocalizedString)
TL_STUB_FN(TLLogGeneral)
TL_STUB_FN(TLLogPlayback)
TL_STUB_FN(TLLogToneManagement)
TL_STUB_FN(TLLogVibrationManagement)
TL_STUB_FN(_TLAlertTargetDeviceGetHumanReadableDescription)
TL_STUB_FN(_TLAlertTypeGetHumanReadableDescription)
TL_STUB_FN(_TLAlertTypeValidateConsistencyOfEnumeration)

#define TL_FWD_CLASS(Cls) \
	TONELIBRARY_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

TL_FWD_CLASS(TLAccessQueue)
TL_FWD_CLASS(TLAlert)
TL_FWD_CLASS(TLAlertActivationAssertion)
TL_FWD_CLASS(TLAlertConfiguration)
TL_FWD_CLASS(TLAlertContext)
TL_FWD_CLASS(TLAlertController)
TL_FWD_CLASS(TLAlertPlaybackBeginEvent)
TL_FWD_CLASS(TLAlertPlaybackCompletionContext)
TL_FWD_CLASS(TLAlertPlaybackPolicy)
TL_FWD_CLASS(TLAlertQueuePlayerAnalytics)
TL_FWD_CLASS(TLAlertQueuePlayerController)
TL_FWD_CLASS(TLAlertQueuePlayerStateDescriptor)
TL_FWD_CLASS(TLAlertStoppingOptions)
TL_FWD_CLASS(TLAlertSystemSoundContext)
TL_FWD_CLASS(TLAlertSystemSoundController)
TL_FWD_CLASS(TLAlertSystemSoundPlayTaskDescriptor)
TL_FWD_CLASS(TLAlertSystemSoundStopTasksDescriptor)
TL_FWD_CLASS(TLAudioQueue)
TL_FWD_CLASS(TLBacklight)
TL_FWD_CLASS(TLCapabilitiesManager)
TL_FWD_CLASS(TLContentProtectionStateObserver)
TL_FWD_CLASS(TLDeemphasizableAlertSystemSoundBeginPlayingContext)
TL_FWD_CLASS(TLITunesTone)
TL_FWD_CLASS(TLPreferencesUtilities)
TL_FWD_CLASS(TLSystemApplication)
TL_FWD_CLASS(TLSystemSound)
TL_FWD_CLASS(TLSystemTone)
TL_FWD_CLASS(TLToneManager)
TL_FWD_CLASS(TLToneStoreDownload)
