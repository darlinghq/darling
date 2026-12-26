/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef TONELIBRARY_H
#define TONELIBRARY_H

#import <Foundation/Foundation.h>
#include <stdint.h>

#ifndef TONELIBRARY_EXPORT
#define TONELIBRARY_EXPORT __attribute__((visibility("default")))
#endif

extern TONELIBRARY_EXPORT NSString * const TLAlertErrorDomain;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityFriendsGoalAttained;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityGoalAttained;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicActivityGoalBehind;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmGoToSleep;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmNightstand;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicAlarmWakeUp;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicAppNotificationCriticalAlert;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicAppNotificationFirstParty;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicEmergencyNonInterrupting;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingReminder;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionEnd;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionProgressTapHaptics;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionProgressVibeHaptics;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHandwashingSessionStart;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicHealthUrgent;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallAppNotification;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallFaceTimeGroupInvitation;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicIncomingCallFaceTimeParticipantJoined;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicNewMailThreaded;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicNewMailVIP;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicPassbookGeofence;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicPassbookNFCScanComplete;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicPhotosNotificationMemory;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicPhotosNotificationSharingPost;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSButtonChordingTimeout;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSCountdownPreannounce;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSCountdownTick;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSOSDialStart;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSleepWakeDetection;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionApplianceNoise;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionBabyCrying;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCarHorn;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCatMeow;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionCough;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDogBark;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDoorBell;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionDoorKnock;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionFireAlarm;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionPersonShouting;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionSirenAlarm;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionSmokeAlarm;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSoundRecognitionWaterRunning;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationBackgroundMicUsage;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationDoorbell;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationElevationAlert;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationFindMyDevice;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationGeneric;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicSystemNotificationHeadphoneAudioExposure;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentExclamation;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentHaHa;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentHeart;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentQuestionMark;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentThumbsDown;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageAcknowledgmentThumbsUp;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicTextMessageInConversation;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicWalkieTalkieActiveEnd;
extern TONELIBRARY_EXPORT NSString * const TLAlertTopicWalkieTalkieActiveStart;
extern TONELIBRARY_EXPORT NSString * const TLServiceAgentIdentifier;
extern TONELIBRARY_EXPORT NSString * const TLServiceAgentPreferencesDomain;
extern TONELIBRARY_EXPORT NSString * const TLServiceCommunicationErrorDomain;
extern TONELIBRARY_EXPORT NSString * const TLServicePersistenceErrorDomain;
extern TONELIBRARY_EXPORT NSString * const TLServiceValidationErrorDomain;
extern TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindAlarmWakeUp;
extern TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindOther;
extern TONELIBRARY_EXPORT NSString * const TLToneAnalyticsKindSystemRingtone;
extern TONELIBRARY_EXPORT NSString * const TLToneIdentifierNone;
extern TONELIBRARY_EXPORT NSString * const TLToneImportErrorDomain;
extern TONELIBRARY_EXPORT NSString * const TLTonePreferencesDidChangeNotification;
extern TONELIBRARY_EXPORT NSString * const _TLAlertOverridePolicyDidChangeNotification;
extern TONELIBRARY_EXPORT NSString * const _TLAlertTopicClassroomDeemphasized;
extern TONELIBRARY_EXPORT NSString * const _TLAlertTopicIncomingCallDeemphasized;
extern TONELIBRARY_EXPORT NSString * const _TLToneManagerContentsChangedNotification;
extern TONELIBRARY_EXPORT NSString * const kToneAlbumKey;
extern TONELIBRARY_EXPORT NSString * const kToneArtistKey;
extern TONELIBRARY_EXPORT NSString * const kToneArtworkFileKey;
extern TONELIBRARY_EXPORT NSString * const kToneDurationKey;
extern TONELIBRARY_EXPORT NSString * const kToneFileExtensionKey;
extern TONELIBRARY_EXPORT NSString * const kToneGenreKey;
extern TONELIBRARY_EXPORT NSString * const kToneGloballyUniqueIdentifierKey;
extern TONELIBRARY_EXPORT NSString * const kToneMediaKindAlertTone;
extern TONELIBRARY_EXPORT NSString * const kToneMediaKindKey;
extern TONELIBRARY_EXPORT NSString * const kToneMediaKindRingtone;
extern TONELIBRARY_EXPORT NSString * const kTonePrivateKey;
extern TONELIBRARY_EXPORT NSString * const kToneProtectedContentKey;
extern TONELIBRARY_EXPORT NSString * const kTonePurchasedKey;
extern TONELIBRARY_EXPORT NSString * const kToneStoreFrontIdentifierKey;
extern TONELIBRARY_EXPORT NSString * const kToneStoreItemIdentifierKey;
extern TONELIBRARY_EXPORT NSString * const kToneSyncIdentifierKey;
extern TONELIBRARY_EXPORT NSString * const kToneTitleKey;

#ifdef __cplusplus
extern "C" {
#endif

/* 32-bit values observed via Darling guest probe (Rung 4). GUESS: exact C type, width, and signedness. */
extern TONELIBRARY_EXPORT const uint32_t kSystemSoundID_InvalidTone;
extern TONELIBRARY_EXPORT const uint32_t kSystemSoundID_NoneTone;

/* GUESS: symbol kinds (TLLog* may be data globals), parameter lists, and return types unknown. */
extern TONELIBRARY_EXPORT void *NSStringFromTLAlertPlaybackCompletionType(void);
extern TONELIBRARY_EXPORT void *NSStringFromTLAlertTargetDevice(void);
extern TONELIBRARY_EXPORT void *NSStringFromTLAlertType(void);
extern TONELIBRARY_EXPORT void *TLAlertPlaybackCompletionTypeFromString(void);
extern TONELIBRARY_EXPORT void *TLAlertTargetDeviceFromString(void);
extern TONELIBRARY_EXPORT void *TLAlertTypeFromString(void);
extern TONELIBRARY_EXPORT void *TLLocalizedFormatString(void);
extern TONELIBRARY_EXPORT void *TLLocalizedString(void);
extern TONELIBRARY_EXPORT void *TLLogGeneral(void);
extern TONELIBRARY_EXPORT void *TLLogPlayback(void);
extern TONELIBRARY_EXPORT void *TLLogToneManagement(void);
extern TONELIBRARY_EXPORT void *TLLogVibrationManagement(void);
extern TONELIBRARY_EXPORT void *_TLAlertTargetDeviceGetHumanReadableDescription(void);
extern TONELIBRARY_EXPORT void *_TLAlertTypeGetHumanReadableDescription(void);
extern TONELIBRARY_EXPORT void *_TLAlertTypeValidateConsistencyOfEnumeration(void);

#ifdef __cplusplus
}
#endif

TONELIBRARY_EXPORT @interface TLAccessQueue : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlert : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertActivationAssertion : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertConfiguration : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertContext : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertController : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertPlaybackBeginEvent : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertPlaybackCompletionContext : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertPlaybackPolicy : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertQueuePlayerAnalytics : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertQueuePlayerController : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertQueuePlayerStateDescriptor : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertStoppingOptions : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertSystemSoundContext : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertSystemSoundController : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertSystemSoundPlayTaskDescriptor : NSObject
@end
TONELIBRARY_EXPORT @interface TLAlertSystemSoundStopTasksDescriptor : NSObject
@end
TONELIBRARY_EXPORT @interface TLAudioQueue : NSObject
@end
TONELIBRARY_EXPORT @interface TLBacklight : NSObject
@end
TONELIBRARY_EXPORT @interface TLCapabilitiesManager : NSObject
@end
TONELIBRARY_EXPORT @interface TLContentProtectionStateObserver : NSObject
@end
TONELIBRARY_EXPORT @interface TLDeemphasizableAlertSystemSoundBeginPlayingContext : NSObject
@end
TONELIBRARY_EXPORT @interface TLITunesTone : NSObject
@end
TONELIBRARY_EXPORT @interface TLPreferencesUtilities : NSObject
@end
TONELIBRARY_EXPORT @interface TLSystemApplication : NSObject
@end
TONELIBRARY_EXPORT @interface TLSystemSound : NSObject
@end
TONELIBRARY_EXPORT @interface TLSystemTone : NSObject
@end
TONELIBRARY_EXPORT @interface TLToneManager : NSObject
@end
TONELIBRARY_EXPORT @interface TLToneStoreDownload : NSObject
@end

#endif
