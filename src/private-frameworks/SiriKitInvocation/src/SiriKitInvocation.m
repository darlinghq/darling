/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SiriKitInvocation/SiriKitInvocation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "SiriKitInvocation.m must be compiled with MRC (-fno-objc-arc)"
#endif

SIRIKITINVOCATION_EXPORT NSString * const RunVoiceShortcutDirectInvocationIdentifier = @"com.apple.siri.directInvocation.RunVoiceShortcut";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyAnnouncementPlatform = @"announcementPlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyIsBobbleCapableAnnouncement = @"isBobbleCapableAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyIsMediaPlaying = @"isMediaPlaying";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyNotification = @"notification";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeySummaries = @"summaries";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIAnnounceNotificationDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationIdentifierAnnounceWorkoutReminder = @"com.apple.siri.directInvocation.fitness.announceWorkoutReminder";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationIdentifierAnnounceWorkoutVoiceFeedback = @"com.apple.siri.directInvocation.fitness.announceWorkoutVoiceFeedback";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyAnnouncePayload = @"announcePayload";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyPredictionIdentifier = @"predictionIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyVoiceFeedbackData = @"voiceFeedbackData";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyWorkoutActivityType = @"workoutActivityType";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyWorkoutLocationType = @"workoutLocationType";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyWorkoutPredictionType = @"predictionType";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyWorkoutSwimmingLocationType = @"workoutSwimmingLocationType";
SIRIKITINVOCATION_EXPORT NSString * const SKIFitnessDirectInvocationPayloadKeyWorkoutType = @"workoutType";
SIRIKITINVOCATION_EXPORT NSString * const SKIFoundationalAnnounceInvocationIdentifierAnnounceBinaryOutcome = @"com.apple.siri.directInvocation.foundationalAnnounce.binaryOutcome";
SIRIKITINVOCATION_EXPORT NSString * const SKIFoundationalAnnounceInvocationPayloadKeyAnnouncePayload = @"announcePayload";
SIRIKITINVOCATION_EXPORT NSString * const SKIFoundationalAnnounceInvocationPayloadKeyBinaryOutcomeRequest = @"binaryOutcomeRequest";
SIRIKITINVOCATION_EXPORT NSString * const SKIHomeAutomationInvocationIdentifierAsyncResponse = @"com.apple.siri.directInvocation.homeAutomation.async";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierAnnounceMessage = @"com.apple.siri.DirectInvocation.Messages.AnnounceMessage";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierNewMessage = @"com.apple.siri.DirectInvocation.Messages.NewMessage";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierNewMessageToContact = @"com.apple.siri.DirectInvocation.Messages.NewMessageToContact";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierNewMessageToConversation = @"com.apple.siri.DirectInvocation.Messages.NewMessageToConversation";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierNewMessageToHandles = @"com.apple.siri.DirectInvocation.Messages.NewMessageToHandles";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierReadFromConversation = @"com.apple.siri.DirectInvocation.Messages.ReadFromConversation";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationIdentifierReadFromNotification = @"com.apple.siri.DirectInvocation.Messages.ReadFromNotification";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyAnnouncePayload = @"announcePayload";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyContactEmailAddress = @"contactEmailAddress";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyContactName = @"contactName";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyContactPhoneNumber = @"contactPhoneNumber";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyConversationIdentifier = @"conversationIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyHandles = @"handles";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyIsMediaPlaying = @"isMediaPlaying";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeyNotificationIdentifier = @"notificationIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesGatekeeperAppBundleIdKey = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIMessagesInvocationIdentifierGatekeeperFlow = @"com.apple.siri.DirectInvocation.Messages.TriggerGatekeeper";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationIdentifierAnnounceReminder = @"com.apple.siri.directInvocation.notebook.announceReminder";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyNotificationIdentifier = @"notificationIdentifer";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeySynchronousBurstIndex = @"burstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKINotebookDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationIdentifierAnnounceNotification = @"com.apple.siri.directInvocation.notifications.announceNotification";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyAnnouncePayload = @"announcePayload";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyInterruptionLevel = @"interruptionLevel";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyIsMediaPlaying = @"isMediaPlaying";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationBody = @"notificationBody";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationDate = @"notificationDate";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationId = @"notificationId";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationSubtitle = @"notificationSubtitle";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationThreadId = @"notificationThreadId";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeyNotificationTitle = @"notificationTitle";
SIRIKITINVOCATION_EXPORT NSString * const SKINotificationsDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyActiveParticipantHandles = @"activeParticipantHandles";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyGroupFaceTimeURL = @"defaultActionURL";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyIdentifier = @"identifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyRemoteParticipantHandles = @"remoteParticipantHandles";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeySubtitle = @"subtitle";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceGroupFaceTimeInviteDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyNotification = @"notification";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallNotificationDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyCallProviderBundleId = @"callProviderBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyCallProviderIdentifier = @"callProviderIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyCallUUID = @"callUUID";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyCallerContactIdentifiers = @"callerContactIdentifiers";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyCallers = @"callers";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyHandle = @"handle";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyHandleType = @"handleType";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyHandleValue = @"handleValue";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyIsBobbleCapableAnnouncement = @"isBobbleCapableAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyIsCallerIdBlocked = @"isCallerIDBlocked";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingCallerDirectInvocationPayloadKeyIsVideo = @"isVideo";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingIntercomDirectInvocationPayloadKeyAnnouncementId = @"announcementId";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingIntercomDirectInvocationPayloadKeyAppBundleId = @"appBundleId";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingIntercomDirectInvocationPayloadKeyNotificationType = @"notificationType";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceIncomingIntercomDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyAnnouncePlatform = @"announcePlatform";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyAppBundleIdOfLastAnnouncement = @"appBundleIdOfLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyContactInfo = @"contactInfo";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyIsSameTypeAsLastAnnouncement = @"isSameTypeAsLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyMessageIdentifier = @"MessageIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeySynchronousBurstIndex = @"synchronousBurstIndex";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyTimeSinceLastAnnouncement = @"timeSinceLastAnnouncement";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneAnnounceVoicemailDirectInvocationPayloadKeyVoicemailIdentifier = @"VMVoicemailIdentifier";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierAnnounceGroupFaceTimeInvite = @"com.apple.siri.directInvocation.phone.announceGroupFaceTimeInvite";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierAnnounceIncomingCallNotification = @"com.apple.siri.directInvocation.phone.announceIncomingCallNotification";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierAnnounceIntercom = @"com.apple.siri.directInvocation.homeCommunication.announce";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierAnnounceIntercomNotification = @"com.apple.siri.directInvocation.homeCommunication.announce.notification";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierAnnounceVoicemail = @"com.apple.siri.directInvocation.phone.announceVoicemail";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierIdentifyIncomingCaller = @"com.apple.siri.directInvocation.phone.identifyIncomingCaller";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierReadIntercom = @"com.apple.siri.directInvocation.homeCommunication.read";
SIRIKITINVOCATION_EXPORT NSString * const SKIPhoneDirectInvocationIdentifierStartPhoneCall = @"com.apple.siri.directInvocation.phone.startPhoneCall";
SIRIKITINVOCATION_EXPORT NSString * const SKIPlaybackControlsDirectInvocationIdentifierQuickStop = @"com.apple.siri.DirectInvocation.PlaybackControls.QuickStop";
SIRIKITINVOCATION_EXPORT NSString * const SKIPlaybackControlsDirectInvocationIdentifierStopMedia = @"com.apple.siri.DirectInvocation.PlaybackControls.StopMedia";
SIRIKITINVOCATION_EXPORT NSString * const kMessageContentChangedViaSnippetDirectInvocationContentKey = @"content";
SIRIKITINVOCATION_EXPORT NSString * const kMessageContentChangedViaSnippetDirectInvocationIdentifier = @"com.apple.siri.directInvocation.messages.MessageContentChangedViaSnippet";
SIRIKITINVOCATION_EXPORT NSString * const kMessageSendViaSnippetDirectInvocationContentKey = @"content";
SIRIKITINVOCATION_EXPORT NSString * const kMessageSendViaSnippetDirectInvocationIdentifier = @"com.apple.siri.directInvocation.messages.MessageSendViaSnippet";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define SIRIKITINVOCATION_STUB_FN(fn) SIRIKITINVOCATION_EXPORT void *fn(void) { return NULL; }
SIRIKITINVOCATION_STUB_FN(SKIDefaultLog)
#undef SIRIKITINVOCATION_STUB_FN

/* Data by the Rung 4 probe. GUESS: type and value. */
SIRIKITINVOCATION_EXPORT const void *SKILogSubsystem = NULL;

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
SIRIKITINVOCATION_EXPORT const double SiriKitInvocationVersionNumber = 1.0;
SIRIKITINVOCATION_EXPORT const unsigned char SiriKitInvocationVersionString[] = "1.0.0";

static inline void SiriKitInvocationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define SIRIKITINVOCATION_FWD_CLASS(Cls) \
	SIRIKITINVOCATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { SiriKitInvocationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { SiriKitInvocationForwardInvocation(self, inv); } \
	@end

SIRIKITINVOCATION_FWD_CLASS(SKIAnnounceDirectInvocationUtilities)
SIRIKITINVOCATION_FWD_CLASS(SKIAnnounceNotificationDirectInvocationPayload)
SIRIKITINVOCATION_FWD_CLASS(SKIDirectInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIDirectInvocationContext)
SIRIKITINVOCATION_FWD_CLASS(SKIDirectInvocationPayload)
SIRIKITINVOCATION_FWD_CLASS(SKIFitnessInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIFoundationalAnnounceInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIHomeAutomationInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIMapsInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIMediaControlsInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIMessagesGatekeeperPayload)
SIRIKITINVOCATION_FWD_CLASS(SKIMessagesInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIMusicInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKINotebookInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKINotificationsInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIPhoneInvocation)
SIRIKITINVOCATION_FWD_CLASS(SKIVoiceShortcutsInvocation)

#undef SIRIKITINVOCATION_FWD_CLASS
