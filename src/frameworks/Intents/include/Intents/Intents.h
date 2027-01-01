/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _INTENTS_H_
#define _INTENTS_H_

#import <Foundation/Foundation.h>
#import <Intents/CLPlacemark+IntentsAdditions.h>

NS_ASSUME_NONNULL_BEGIN

// The model classes of the messaging and calling intents, interactions and shortcuts.

FOUNDATION_EXPORT NSString * const INSendMessageIntentIdentifier;
FOUNDATION_EXPORT NSString * const INSearchForMessagesIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartCallIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartAudioCallIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartVideoCallIntentIdentifier;
FOUNDATION_EXPORT NSString * const INIntentsServiceExtensionPointName;
FOUNDATION_EXPORT NSString * const INIntentsUIServiceExtensionPointName;

typedef NS_ENUM(NSInteger, INPersonHandleType) {
	INPersonHandleTypeUnknown = 0,
	INPersonHandleTypeEmailAddress,
	INPersonHandleTypePhoneNumber,
};

typedef NS_ENUM(NSInteger, INPersonSuggestionType) {
	INPersonSuggestionTypeNone = 0,
	INPersonSuggestionTypeSocialProfile,
	INPersonSuggestionTypeInstantMessageAddress,
};

typedef NS_ENUM(NSInteger, INOutgoingMessageType) {
	INOutgoingMessageTypeUnknown = 0,
	INOutgoingMessageTypeOutgoingMessageText,
	INOutgoingMessageTypeOutgoingMessageAudio,
};

typedef NS_ENUM(NSInteger, INCallRecordType) {
	INCallRecordTypeUnknown = 0,
	INCallRecordTypeOutgoing,
	INCallRecordTypeMissed,
	INCallRecordTypeReceived,
	INCallRecordTypeLatest,
	INCallRecordTypeVoicemail,
	INCallRecordTypeRinging,
	INCallRecordTypeInProgress,
	INCallRecordTypeOnHold,
};

typedef NS_ENUM(NSInteger, INCallCapability) {
	INCallCapabilityUnknown = 0,
	INCallCapabilityAudioCall,
	INCallCapabilityVideoCall,
};

typedef NS_ENUM(NSInteger, INCallAudioRoute) {
	INCallAudioRouteUnknown = 0,
	INCallAudioRouteSpeakerphoneAudioRoute,
	INCallAudioRouteBluetoothAudioRoute,
};

typedef NS_ENUM(NSInteger, INCallDestinationType) {
	INCallDestinationTypeUnknown = 0,
	INCallDestinationTypeNormal,
	INCallDestinationTypeEmergency,
	INCallDestinationTypeVoicemail,
	INCallDestinationTypeRedial,
	INCallDestinationTypeCallBack,
};

typedef NS_ENUM(NSInteger, INInteractionDirection) {
	INInteractionDirectionUnspecified = 0,
	INInteractionDirectionOutgoing,
	INInteractionDirectionIncoming,
};

typedef NS_ENUM(NSInteger, INIntentHandlingStatus) {
	INIntentHandlingStatusUnspecified = 0,
	INIntentHandlingStatusReady,
	INIntentHandlingStatusInProgress,
	INIntentHandlingStatusSuccess,
	INIntentHandlingStatusFailure,
	INIntentHandlingStatusDeferredToApplication,
	INIntentHandlingStatusUserConfirmationRequired,
};

typedef NS_ENUM(NSInteger, INVocabularyStringType) {
	INVocabularyStringTypeContactName = 1,
	INVocabularyStringTypeContactGroupName,
	INVocabularyStringTypePhotoTag = 100,
	INVocabularyStringTypePhotoAlbumName,
	INVocabularyStringTypeWorkoutActivityName = 200,
	INVocabularyStringTypeCarProfileName = 300,
	INVocabularyStringTypeCarName,
	INVocabularyStringTypePaymentsOrganizationName = 400,
	INVocabularyStringTypePaymentsAccountNickname,
	INVocabularyStringTypeNotebookItemTitle = 500,
	INVocabularyStringTypeNotebookItemGroupName,
	INVocabularyStringTypeMediaPlaylistTitle = 700,
	INVocabularyStringTypeMediaMusicArtistName,
	INVocabularyStringTypeMediaAudiobookTitle,
	INVocabularyStringTypeMediaAudiobookAuthorName,
	INVocabularyStringTypeMediaShowTitle,
};

typedef NS_ENUM(NSInteger, INRelevantShortcutRole) {
	INRelevantShortcutRoleAction = 0,
	INRelevantShortcutRoleInformation,
};

// Something that can be spoken: a custom object of an intent, for example.
@protocol INSpeakable <NSObject>
@property (readonly, copy) NSString *spokenPhrase;
@property (readonly, copy, nullable) NSString *pronunciationHint;
@property (readonly, copy, nullable) NSString *vocabularyIdentifier;
@property (readonly, copy, nullable) NSArray<id<INSpeakable>> *alternativeSpeakableMatches;
@optional
@property (readonly, copy, nullable) NSString *identifier;
@end

@interface INSpeakableString : NSObject <INSpeakable, NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSString *vocabularyIdentifier;
@property (readonly, copy) NSString *spokenPhrase;
@property (readonly, copy, nullable) NSString *pronunciationHint;
- (instancetype)initWithVocabularyIdentifier:(NSString *)vocabularyIdentifier spokenPhrase:(NSString *)spokenPhrase pronunciationHint:(nullable NSString *)pronunciationHint NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithSpokenPhrase:(NSString *)spokenPhrase;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INPersonHandle : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSString *value;
@property (readonly) INPersonHandleType type;
@property (readonly, nullable) NSString *label;
- (instancetype)initWithValue:(nullable NSString *)value type:(INPersonHandleType)type;
- (instancetype)initWithValue:(nullable NSString *)value type:(INPersonHandleType)type label:(nullable NSString *)label NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INImage : NSObject <NSCopying, NSSecureCoding>
+ (instancetype)imageNamed:(NSString *)name;
+ (instancetype)systemImageNamed:(NSString *)systemImageName;
+ (instancetype)imageWithImageData:(NSData *)imageData;
+ (nullable instancetype)imageWithURL:(NSURL *)URL;
+ (nullable instancetype)imageWithURL:(NSURL *)URL width:(double)width height:(double)height;
@end

@interface INObject : NSObject <INSpeakable, NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSString *identifier;
@property (readonly, copy) NSString *displayString;
@property (readonly, copy, nullable) NSString *pronunciationHint;
@property (copy, nullable) NSString *subtitleString;
@property (strong, nullable) INImage *displayImage;
@property (copy, nullable) NSArray<INSpeakableString *> *alternativeSpeakableMatches;
- (instancetype)initWithIdentifier:(nullable NSString *)identifier displayString:(NSString *)displayString;
- (instancetype)initWithIdentifier:(nullable NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(nullable NSString *)pronunciationHint NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithIdentifier:(nullable NSString *)identifier displayString:(NSString *)displayString subtitleString:(nullable NSString *)subtitleString displayImage:(nullable INImage *)displayImage NS_SWIFT_NAME(init(identifier:display:subtitle:image:));
- (instancetype)initWithIdentifier:(nullable NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(nullable NSString *)pronunciationHint subtitleString:(nullable NSString *)subtitleString displayImage:(nullable INImage *)displayImage NS_SWIFT_NAME(init(identifier:display:pronunciationHint:subtitle:image:));
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INFile : NSObject <NSSecureCoding>
@property (readonly, copy) NSData *data;
@property (copy) NSString *filename;
@property (readonly, copy, nullable) NSString *typeIdentifier;
@property (readonly, strong, nullable) NSURL *fileURL;
+ (INFile *)fileWithData:(NSData *)data filename:(NSString *)filename typeIdentifier:(nullable NSString *)typeIdentifier;
+ (INFile *)fileWithFileURL:(NSURL *)fileURL filename:(nullable NSString *)filename typeIdentifier:(nullable NSString *)typeIdentifier;
@end

@interface INPerson : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) INPersonHandle *personHandle;
@property (readonly, copy, nullable) NSPersonNameComponents *nameComponents;
@property (readonly, copy) NSString *displayName;
@property (readonly, copy, nullable) INImage *image;
@property (readonly, copy, nullable) NSString *contactIdentifier;
@property (readonly, copy, nullable) NSString *customIdentifier;
@property (readonly, copy, nullable) NSArray<INPersonHandle *> *aliases;
@property (readonly) INPersonSuggestionType suggestionType;
@property (readonly) BOOL isMe;
- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(nullable NSPersonNameComponents *)nameComponents displayName:(nullable NSString *)displayName image:(nullable INImage *)image contactIdentifier:(nullable NSString *)contactIdentifier customIdentifier:(nullable NSString *)customIdentifier;
- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(nullable NSPersonNameComponents *)nameComponents displayName:(nullable NSString *)displayName image:(nullable INImage *)image contactIdentifier:(nullable NSString *)contactIdentifier customIdentifier:(nullable NSString *)customIdentifier isMe:(BOOL)isMe;
- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(nullable NSPersonNameComponents *)nameComponents displayName:(nullable NSString *)displayName image:(nullable INImage *)image contactIdentifier:(nullable NSString *)contactIdentifier customIdentifier:(nullable NSString *)customIdentifier isMe:(BOOL)isMe suggestionType:(INPersonSuggestionType)suggestionType;
- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(nullable NSPersonNameComponents *)nameComponents displayName:(nullable NSString *)displayName image:(nullable INImage *)image contactIdentifier:(nullable NSString *)contactIdentifier customIdentifier:(nullable NSString *)customIdentifier aliases:(nullable NSArray<INPersonHandle *> *)aliases suggestionType:(INPersonSuggestionType)suggestionType;
- (instancetype)init NS_UNAVAILABLE;
@end

@class INSendMessageIntentDonationMetadata;

@interface INIntentDonationMetadata : NSObject <NSCopying, NSSecureCoding>
@end

@interface INSendMessageIntentDonationMetadata : INIntentDonationMetadata
@property (assign) BOOL mentionsCurrentUser;
@property (assign, getter=isReplyToCurrentUser) BOOL replyToCurrentUser;
@property (assign) BOOL notifyRecipientAnyway;
@property (assign) NSUInteger recipientCount;
@end

@interface INIntent : NSObject <NSCopying, NSSecureCoding>
@property (readonly, nullable) NSString *identifier;
@property (copy, nullable) NSString *suggestedInvocationPhrase;
@property (readonly, nullable) NSString *intentDescription;
@property (copy, nullable) INIntentDonationMetadata *donationMetadata;
- (void)setImage:(nullable INImage *)image forParameterNamed:(NSString *)parameterName;
- (nullable INImage *)imageForParameterNamed:(NSString *)parameterName;
- (nullable INImage *)keyImage;
@end

@interface INSendMessageAttachment : NSObject <NSSecureCoding>
@property (readonly, copy, nullable) INFile *audioMessageFile;
+ (instancetype)attachmentWithAudioMessageFile:(INFile *)audioMessageFile;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INSendMessageIntent : INIntent
@property (readonly, copy, nullable) NSArray<INPerson *> *recipients;
@property (readonly) INOutgoingMessageType outgoingMessageType;
@property (readonly, copy, nullable) NSString *content;
@property (readonly, copy, nullable) INSpeakableString *speakableGroupName;
@property (readonly, copy, nullable) NSString *conversationIdentifier;
@property (readonly, copy, nullable) NSString *serviceName;
@property (readonly, copy, nullable) INPerson *sender;
@property (readonly, copy, nullable) NSArray<INSendMessageAttachment *> *attachments;
- (instancetype)initWithRecipients:(nullable NSArray<INPerson *> *)recipients outgoingMessageType:(INOutgoingMessageType)outgoingMessageType content:(nullable NSString *)content speakableGroupName:(nullable INSpeakableString *)speakableGroupName conversationIdentifier:(nullable NSString *)conversationIdentifier serviceName:(nullable NSString *)serviceName sender:(nullable INPerson *)sender attachments:(nullable NSArray<INSendMessageAttachment *> *)attachments;
@end

@interface INCallRecordFilter : NSObject <NSCopying, NSSecureCoding>
@end

@interface INCallRecord : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy) NSString *identifier;
@property (readonly, copy, nullable) NSDate *dateCreated;
@property (readonly) INCallRecordType callRecordType;
@property (readonly) INCallCapability callCapability;
@property (readonly, copy, nullable) NSNumber *callDuration;
@property (readonly, copy, nullable) NSNumber *unseen;
- (instancetype)initWithIdentifier:(NSString *)identifier dateCreated:(nullable NSDate *)dateCreated callRecordType:(INCallRecordType)callRecordType callCapability:(INCallCapability)callCapability callDuration:(nullable NSNumber *)callDuration unseen:(nullable NSNumber *)unseen;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INStartCallIntent : INIntent
@property (readonly, copy, nullable) INCallRecordFilter *callRecordFilter;
@property (readonly, copy, nullable) INCallRecord *callRecordToCallBack;
@property (readonly) INCallAudioRoute audioRoute;
@property (readonly) INCallDestinationType destinationType;
@property (readonly, copy, nullable) NSArray<INPerson *> *contacts;
@property (readonly) INCallCapability callCapability;
- (instancetype)initWithCallRecordFilter:(nullable INCallRecordFilter *)callRecordFilter callRecordToCallBack:(nullable INCallRecord *)callRecordToCallBack audioRoute:(INCallAudioRoute)audioRoute destinationType:(INCallDestinationType)destinationType contacts:(nullable NSArray<INPerson *> *)contacts callCapability:(INCallCapability)callCapability;
@end

@interface INIntentResponse : NSObject <NSCopying, NSSecureCoding>
@property (strong, nullable) NSUserActivity *userActivity;
@end

@interface INInteraction : NSObject <NSSecureCoding, NSCopying>
@property (readonly, copy) INIntent *intent;
@property (readonly, copy, nullable) INIntentResponse *intentResponse;
@property (readonly) INIntentHandlingStatus intentHandlingStatus;
@property (assign) INInteractionDirection direction;
@property (copy, nullable) NSDateInterval *dateInterval;
@property (copy) NSString *identifier;
@property (copy, nullable) NSString *groupIdentifier;
- (instancetype)initWithIntent:(INIntent *)intent response:(nullable INIntentResponse *)response;
- (void)donateInteractionWithCompletion:(void (^ _Nullable)(NSError * _Nullable error))completion;
+ (void)deleteAllInteractionsWithCompletion:(void (^ _Nullable)(NSError * _Nullable error))completion;
+ (void)deleteInteractionsWithIdentifiers:(NSArray<NSString *> *)identifiers completion:(void (^ _Nullable)(NSError * _Nullable error))completion;
+ (void)deleteInteractionsWithGroupIdentifier:(NSString *)groupIdentifier completion:(void (^ _Nullable)(NSError * _Nullable error))completion;
@end

@interface INShortcut : NSObject <NSSecureCoding, NSCopying>
@property (readonly, copy, nullable) INIntent *intent;
@property (readonly, strong, nullable) NSUserActivity *userActivity;
- (nullable instancetype)initWithIntent:(INIntent *)intent;
- (instancetype)initWithUserActivity:(NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INRelevanceProvider : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INDateRelevanceProvider : INRelevanceProvider
@property (readonly, copy) NSDate *startDate;
@property (readonly, copy, nullable) NSDate *endDate;
- (instancetype)initWithStartDate:(NSDate *)startDate endDate:(nullable NSDate *)endDate;
@end

@interface INDefaultCardTemplate : NSObject <NSCopying, NSSecureCoding>
@property (copy) NSString *title;
@property (copy, nullable) NSString *subtitle;
@property (copy, nullable) INImage *image;
- (instancetype)initWithTitle:(NSString *)title;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INRelevantShortcut : NSObject <NSSecureCoding, NSCopying>
@property (copy) NSArray<INRelevanceProvider *> *relevanceProviders;
@property (copy, nullable) INDefaultCardTemplate *watchTemplate;
@property INRelevantShortcutRole shortcutRole;
@property (readonly, copy) INShortcut *shortcut;
@property (nullable, copy) NSString *widgetKind;
- (instancetype)initWithShortcut:(INShortcut *)shortcut;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INRelevantShortcutStore : NSObject
@property (class, readonly, strong) INRelevantShortcutStore *defaultStore;
- (void)setRelevantShortcuts:(NSArray<INRelevantShortcut *> *)shortcuts completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
@end

@interface INVocabulary : NSObject
+ (instancetype)sharedVocabulary;
- (void)setVocabularyStrings:(NSOrderedSet<NSString *> *)vocabulary ofType:(INVocabularyStringType)type;
- (void)setVocabulary:(NSOrderedSet<id> *)vocabulary ofType:(INVocabularyStringType)type;
- (void)removeAllVocabularyStrings;
@end

// Extensions, messages, the calling and messaging intents and their responses, and parameter resolution.

@protocol INIntentHandlerProviding <NSObject>
- (nullable id)handlerForIntent:(INIntent *)intent;
@end

@interface INExtension : NSObject <INIntentHandlerProviding>
@end

typedef NS_ENUM(NSInteger, INMessageType) {
	INMessageTypeUnspecified = 0,
	INMessageTypeText,
	INMessageTypeAudio,
};

@interface INMessage : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy) NSString *identifier;
@property (readonly, copy, nullable) NSString *conversationIdentifier;
@property (readonly, copy, nullable) NSString *content;
@property (readonly, copy, nullable) NSDate *dateSent;
@property (readonly, copy, nullable) INPerson *sender;
@property (readonly, copy, nullable) NSArray<INPerson *> *recipients;
@property (readonly) INMessageType messageType;
- (instancetype)initWithIdentifier:(NSString *)identifier conversationIdentifier:(nullable NSString *)conversationIdentifier content:(nullable NSString *)content dateSent:(nullable NSDate *)dateSent sender:(nullable INPerson *)sender recipients:(nullable NSArray<INPerson *> *)recipients messageType:(INMessageType)messageType;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NSUInteger INMessageAttributeOptions;
typedef NSInteger INMessageAttribute;
@class INDateComponentsRange;

@interface INStartAudioCallIntent : INIntent
@property (readonly) INCallDestinationType destinationType;
@property (readonly, copy, nullable) NSArray<INPerson *> *contacts;
- (instancetype)initWithDestinationType:(INCallDestinationType)destinationType contacts:(nullable NSArray<INPerson *> *)contacts;
@end

@interface INStartVideoCallIntent : INIntent
@property (readonly, copy, nullable) NSArray<INPerson *> *contacts;
- (instancetype)initWithContacts:(nullable NSArray<INPerson *> *)contacts;
@end

@interface INSearchForMessagesIntent : INIntent
@property (readonly, copy, nullable) NSArray<INPerson *> *recipients;
@property (readonly, copy, nullable) NSArray<INPerson *> *senders;
@property (readonly, copy, nullable) NSArray<NSString *> *searchTerms;
@property (readonly) INMessageAttributeOptions attributes;
@property (readonly, copy, nullable) INDateComponentsRange *dateTimeRange;
@property (readonly, copy, nullable) NSArray<NSString *> *identifiers;
@property (readonly, copy, nullable) NSArray<NSString *> *notificationIdentifiers;
@property (readonly, copy, nullable) NSArray<INSpeakableString *> *speakableGroupNames;
@property (readonly, copy, nullable) NSArray<NSString *> *conversationIdentifiers;
- (instancetype)initWithRecipients:(nullable NSArray<INPerson *> *)recipients senders:(nullable NSArray<INPerson *> *)senders searchTerms:(nullable NSArray<NSString *> *)searchTerms attributes:(INMessageAttributeOptions)attributes dateTimeRange:(nullable INDateComponentsRange *)dateTimeRange identifiers:(nullable NSArray<NSString *> *)identifiers notificationIdentifiers:(nullable NSArray<NSString *> *)notificationIdentifiers speakableGroupNames:(nullable NSArray<INSpeakableString *> *)speakableGroupNames conversationIdentifiers:(nullable NSArray<NSString *> *)conversationIdentifiers;
@end

@interface INSetMessageAttributeIntent : INIntent
@property (readonly, copy, nullable) NSArray<NSString *> *identifiers;
@property (readonly) INMessageAttribute attribute;
- (instancetype)initWithIdentifiers:(nullable NSArray<NSString *> *)identifiers attribute:(INMessageAttribute)attribute;
@end

typedef NS_ENUM(NSInteger, INStartAudioCallIntentResponseCode) {
	INStartAudioCallIntentResponseCodeUnspecified = 0,
	INStartAudioCallIntentResponseCodeReady,
	INStartAudioCallIntentResponseCodeContinueInApp,
	INStartAudioCallIntentResponseCodeFailure,
	INStartAudioCallIntentResponseCodeFailureRequiringAppLaunch,
	INStartAudioCallIntentResponseCodeFailureAppConfigurationRequired,
	INStartAudioCallIntentResponseCodeFailureCallingServiceNotAvailable,
	INStartAudioCallIntentResponseCodeFailureContactNotSupportedByApp,
	INStartAudioCallIntentResponseCodeFailureNoValidNumber,
};

@interface INStartAudioCallIntentResponse : INIntentResponse
@property (readonly) INStartAudioCallIntentResponseCode code;
- (instancetype)initWithCode:(INStartAudioCallIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INStartVideoCallIntentResponseCode) {
	INStartVideoCallIntentResponseCodeUnspecified = 0,
	INStartVideoCallIntentResponseCodeReady,
	INStartVideoCallIntentResponseCodeContinueInApp,
	INStartVideoCallIntentResponseCodeFailure,
	INStartVideoCallIntentResponseCodeFailureRequiringAppLaunch,
	INStartVideoCallIntentResponseCodeFailureAppConfigurationRequired,
	INStartVideoCallIntentResponseCodeFailureCallingServiceNotAvailable,
	INStartVideoCallIntentResponseCodeFailureContactNotSupportedByApp,
	INStartVideoCallIntentResponseCodeFailureInvalidNumber,
};

@interface INStartVideoCallIntentResponse : INIntentResponse
@property (readonly) INStartVideoCallIntentResponseCode code;
- (instancetype)initWithCode:(INStartVideoCallIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INStartCallIntentResponseCode) {
	INStartCallIntentResponseCodeUnspecified = 0,
	INStartCallIntentResponseCodeReady,
	INStartCallIntentResponseCodeContinueInApp,
	INStartCallIntentResponseCodeUserConfirmationRequired,
	INStartCallIntentResponseCodeFailure,
	INStartCallIntentResponseCodeFailureRequiringAppLaunch,
	INStartCallIntentResponseCodeFailureCallingServiceNotAvailable,
	INStartCallIntentResponseCodeFailureContactNotSupportedByApp,
	INStartCallIntentResponseCodeFailureAirplaneModeEnabled,
	INStartCallIntentResponseCodeFailureUnableToHandOff,
	INStartCallIntentResponseCodeFailureAppConfigurationRequired,
	INStartCallIntentResponseCodeFailureCallInProgress,
	INStartCallIntentResponseCodeFailureCallRinging,
	INStartCallIntentResponseCodeFailureRequiringInAppAuthentication,
};

@interface INStartCallIntentResponse : INIntentResponse
@property (readonly) INStartCallIntentResponseCode code;
- (instancetype)initWithCode:(INStartCallIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INSearchForMessagesIntentResponseCode) {
	INSearchForMessagesIntentResponseCodeUnspecified = 0,
	INSearchForMessagesIntentResponseCodeReady,
	INSearchForMessagesIntentResponseCodeInProgress,
	INSearchForMessagesIntentResponseCodeSuccess,
	INSearchForMessagesIntentResponseCodeFailure,
	INSearchForMessagesIntentResponseCodeFailureRequiringAppLaunch,
	INSearchForMessagesIntentResponseCodeFailureMessageServiceNotAvailable,
	INSearchForMessagesIntentResponseCodeFailureMessageTooManyResults,
	INSearchForMessagesIntentResponseCodeFailureRequiringInAppAuthentication,
};

@interface INSearchForMessagesIntentResponse : INIntentResponse
@property (readonly) INSearchForMessagesIntentResponseCode code;
@property (copy, nullable) NSArray<INMessage *> *messages;
- (instancetype)initWithCode:(INSearchForMessagesIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INSendMessageIntentResponseCode) {
	INSendMessageIntentResponseCodeUnspecified = 0,
	INSendMessageIntentResponseCodeReady,
	INSendMessageIntentResponseCodeInProgress,
	INSendMessageIntentResponseCodeSuccess,
	INSendMessageIntentResponseCodeFailure,
	INSendMessageIntentResponseCodeFailureRequiringAppLaunch,
	INSendMessageIntentResponseCodeFailureMessageServiceNotAvailable,
	INSendMessageIntentResponseCodeFailureRequiringInAppAuthentication,
};

@interface INSendMessageIntentResponse : INIntentResponse
@property (readonly) INSendMessageIntentResponseCode code;
@property (copy, nullable) NSArray<INMessage *> *sentMessages;
- (instancetype)initWithCode:(INSendMessageIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INSetMessageAttributeIntentResponseCode) {
	INSetMessageAttributeIntentResponseCodeUnspecified = 0,
	INSetMessageAttributeIntentResponseCodeReady,
	INSetMessageAttributeIntentResponseCodeInProgress,
	INSetMessageAttributeIntentResponseCodeSuccess,
	INSetMessageAttributeIntentResponseCodeFailure,
	INSetMessageAttributeIntentResponseCodeFailureRequiringAppLaunch,
	INSetMessageAttributeIntentResponseCodeFailureMessageNotFound,
	INSetMessageAttributeIntentResponseCodeFailureMessageAttributeNotSet,
};

@interface INSetMessageAttributeIntentResponse : INIntentResponse
@property (readonly) INSetMessageAttributeIntentResponseCode code;
- (instancetype)initWithCode:(INSetMessageAttributeIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INIntentResolutionResult : NSObject
+ (instancetype)needsValue;
+ (instancetype)notRequired;
+ (instancetype)unsupported;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INPersonResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedPerson:(INPerson *)resolvedPerson;
+ (instancetype)disambiguationWithPeopleToDisambiguate:(NSArray<INPerson *> *)people;
+ (instancetype)confirmationRequiredWithPersonToConfirm:(nullable INPerson *)person;
@end

@interface INStringResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedString:(NSString *)resolvedString;
+ (instancetype)disambiguationWithStringsToDisambiguate:(NSArray<NSString *> *)strings;
+ (instancetype)confirmationRequiredWithStringToConfirm:(nullable NSString *)string;
@end

@interface INObjectResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedObject:(INObject *)resolvedObject NS_SWIFT_NAME(success(with:));
+ (instancetype)disambiguationWithObjectsToDisambiguate:(NSArray<INObject *> *)objects NS_SWIFT_NAME(disambiguation(with:));
+ (instancetype)confirmationRequiredWithObjectToConfirm:(nullable INObject *)object NS_SWIFT_NAME(confirmationRequired(with:));
@end

@interface INDateComponentsRangeResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedDateComponentsRange:(INDateComponentsRange *)range;
+ (instancetype)disambiguationWithDateComponentsRangesToDisambiguate:(NSArray<INDateComponentsRange *> *)ranges;
+ (instancetype)confirmationRequiredWithDateComponentsRangeToConfirm:(nullable INDateComponentsRange *)range;
@end

@interface INCallCapabilityResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedCallCapability:(INCallCapability)callCapability;
+ (instancetype)confirmationRequiredWithCallCapabilityToConfirm:(INCallCapability)callCapability;
@end

@interface INEnumResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedValue:(NSInteger)resolvedValue;
+ (instancetype)confirmationRequiredWithValueToConfirm:(NSInteger)valueToConfirm;
@end

typedef NSInteger INSendMessageRecipientUnsupportedReason;

@interface INSendMessageRecipientResolutionResult : INPersonResolutionResult
+ (instancetype)unsupportedForReason:(INSendMessageRecipientUnsupportedReason)reason;
- (instancetype)initWithPersonResolutionResult:(INPersonResolutionResult *)personResolutionResult;
@end

typedef NSInteger INStartCallContactUnsupportedReason;

@interface INStartCallContactResolutionResult : INPersonResolutionResult
+ (instancetype)unsupportedForReason:(INStartCallContactUnsupportedReason)reason;
- (instancetype)initWithPersonResolutionResult:(INPersonResolutionResult *)personResolutionResult;
@end

typedef NSInteger INStartCallCallCapabilityUnsupportedReason;

@interface INStartCallCallCapabilityResolutionResult : INCallCapabilityResolutionResult
+ (instancetype)unsupportedForReason:(INStartCallCallCapabilityUnsupportedReason)reason;
- (instancetype)initWithCallCapabilityResolutionResult:(INCallCapabilityResolutionResult *)callCapabilityResolutionResult;
@end

@interface INConfigureHomeIntent : INIntent
@end

@interface INShowHomeIntent : INIntent
@end

@interface INCreateTimerIntent : INIntent
@end

@interface INShowPersonInteractionsIntent : INIntent
@end

typedef NS_ENUM(NSInteger, INMediaItemType) {
	INMediaItemTypeUnknown = 0,
	INMediaItemTypeSong,
	INMediaItemTypeAlbum,
	INMediaItemTypeArtist,
	INMediaItemTypeGenre,
	INMediaItemTypePlaylist,
	INMediaItemTypePodcastShow,
	INMediaItemTypePodcastEpisode,
	INMediaItemTypePodcastPlaylist,
	INMediaItemTypeMusicStation,
	INMediaItemTypeAudioBook,
	INMediaItemTypeMovie,
	INMediaItemTypeTVShow,
	INMediaItemTypeTVShowEpisode,
	INMediaItemTypeMusicVideo,
	INMediaItemTypePodcastStation,
	INMediaItemTypeRadioStation,
	INMediaItemTypeStation,
	INMediaItemTypeMusic,
	INMediaItemTypeAlgorithmicRadioStation,
	INMediaItemTypeNews,
};

typedef NS_ENUM(NSInteger, INPlaybackRepeatMode) {
	INPlaybackRepeatModeUnknown = 0,
	INPlaybackRepeatModeNone,
	INPlaybackRepeatModeAll,
	INPlaybackRepeatModeOne,
};

typedef NS_ENUM(NSInteger, INPlaybackQueueLocation) {
	INPlaybackQueueLocationUnknown = 0,
	INPlaybackQueueLocationNow,
	INPlaybackQueueLocationNext,
	INPlaybackQueueLocationLater,
};

typedef NS_ENUM(NSInteger, INPlayMediaIntentResponseCode) {
	INPlayMediaIntentResponseCodeUnspecified = 0,
	INPlayMediaIntentResponseCodeReady,
	INPlayMediaIntentResponseCodeContinueInApp,
	INPlayMediaIntentResponseCodeInProgress,
	INPlayMediaIntentResponseCodeSuccess,
	INPlayMediaIntentResponseCodeHandleInApp,
	INPlayMediaIntentResponseCodeFailure,
	INPlayMediaIntentResponseCodeFailureRequiringAppLaunch,
	INPlayMediaIntentResponseCodeFailureUnknownMediaType,
	INPlayMediaIntentResponseCodeFailureNoUnplayedContent,
	INPlayMediaIntentResponseCodeFailureRestrictedContent,
	INPlayMediaIntentResponseCodeFailureMaxStreamLimitReached,
};

typedef NS_ENUM(NSInteger, INSiriAuthorizationStatus) {
	INSiriAuthorizationStatusNotDetermined = 0,
	INSiriAuthorizationStatusRestricted,
	INSiriAuthorizationStatusDenied,
	INSiriAuthorizationStatusAuthorized,
};

typedef NS_ENUM(NSInteger, INUpcomingMediaPredictionMode) {
	INUpcomingMediaPredictionModeDefault = 0,
	INUpcomingMediaPredictionModeOnlyPredictSuggestedIntents,
};

@interface INCurrencyAmount : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSDecimalNumber *amount;
@property (readonly, copy, nullable) NSString *currencyCode;
- (instancetype)initWithAmount:(NSDecimalNumber *)amount currencyCode:(NSString *)currencyCode;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INPriceRange : NSObject <NSCopying, NSSecureCoding>
@property (readonly, nullable) NSDecimalNumber *minimumPrice;
@property (readonly, nullable) NSDecimalNumber *maximumPrice;
@property (readonly, copy) NSString *currencyCode;
- (instancetype)initWithRangeBetweenPrice:(NSDecimalNumber *)firstPrice andPrice:(NSDecimalNumber *)secondPrice currencyCode:(NSString *)currencyCode;
- (instancetype)initWithMaximumPrice:(NSDecimalNumber *)maximumPrice currencyCode:(NSString *)currencyCode;
- (instancetype)initWithMinimumPrice:(NSDecimalNumber *)minimumPrice currencyCode:(NSString *)currencyCode;
- (instancetype)initWithPrice:(NSDecimalNumber *)price currencyCode:(NSString *)currencyCode;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INMediaItem : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSString *identifier;
@property (readonly, copy, nullable) NSString *title;
@property (readonly) INMediaItemType type;
@property (readonly, copy, nullable) INImage *artwork;
@property (readonly, copy, nullable) NSString *artist;
- (instancetype)initWithIdentifier:(nullable NSString *)identifier title:(nullable NSString *)title type:(INMediaItemType)type artwork:(nullable INImage *)artwork artist:(nullable NSString *)artist;
- (instancetype)initWithIdentifier:(nullable NSString *)identifier title:(nullable NSString *)title type:(INMediaItemType)type artwork:(nullable INImage *)artwork;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, INMediaReference) {
	INMediaReferenceUnknown = 0,
	INMediaReferenceCurrentlyPlaying,
	INMediaReferenceMy,
};

@interface INMediaSearch : NSObject <NSCopying, NSSecureCoding>
@property (readonly) INMediaItemType mediaType;
@property (readonly) INMediaReference reference;
@property (readonly, copy, nullable) NSString *mediaName;
@property (readonly, copy, nullable) NSString *artistName;
@property (readonly, copy, nullable) NSString *albumName;
@property (readonly, copy, nullable) NSArray<NSString *> *genreNames;
@property (readonly, copy, nullable) NSArray<NSString *> *moodNames;
@property (readonly, copy, nullable) NSString *mediaIdentifier;
@end

@interface INMediaItemResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedMediaItem:(INMediaItem *)resolvedMediaItem NS_SWIFT_NAME(success(with:));
+ (NSArray<INMediaItemResolutionResult *> *)successesWithResolvedMediaItems:(NSArray<INMediaItem *> *)resolvedMediaItems;
+ (instancetype)disambiguationWithMediaItemsToDisambiguate:(NSArray<INMediaItem *> *)mediaItemsToDisambiguate;
+ (instancetype)confirmationRequiredWithMediaItemToConfirm:(nullable INMediaItem *)mediaItemToConfirm;
@end

@interface INPlayMediaMediaItemResolutionResult : INMediaItemResolutionResult
- (instancetype)initWithMediaItemResolutionResult:(INMediaItemResolutionResult *)mediaItemResolutionResult;
+ (NSArray<INPlayMediaMediaItemResolutionResult *> *)successesWithResolvedMediaItems:(NSArray<INMediaItem *> *)resolvedMediaItems;
@end

@class INPlayMediaIntent, INPlayMediaIntentResponse;
@protocol INPlayMediaIntentHandling <NSObject>
- (void)handlePlayMedia:(INPlayMediaIntent *)intent completion:(void (^)(INPlayMediaIntentResponse *response))completion NS_SWIFT_ASYNC_NAME(handle(intent:));
@optional
- (void)resolveMediaItemsForPlayMedia:(INPlayMediaIntent *)intent withCompletion:(void (^)(NSArray<INPlayMediaMediaItemResolutionResult *> *resolutionResults))completion NS_SWIFT_ASYNC_NAME(resolveMediaItems(for:));
@end

@interface INMediaDestination : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable) NSString *playlistName;
@end

typedef NS_ENUM(NSInteger, INAddMediaIntentResponseCode) {
	INAddMediaIntentResponseCodeUnspecified = 0,
	INAddMediaIntentResponseCodeReady,
	INAddMediaIntentResponseCodeInProgress,
	INAddMediaIntentResponseCodeSuccess,
	INAddMediaIntentResponseCodeHandleInApp,
	INAddMediaIntentResponseCodeFailure,
	INAddMediaIntentResponseCodeFailureRequiringAppLaunch,
};

@interface INAddMediaIntent : INIntent
@property (readonly, copy, nullable) NSArray<INMediaItem *> *mediaItems;
@property (readonly, copy, nullable) INMediaSearch *mediaSearch;
@property (readonly, copy, nullable) INMediaDestination *mediaDestination;
@end

@interface INAddMediaIntentResponse : INIntentResponse
@property (readonly) INAddMediaIntentResponseCode code;
- (instancetype)initWithCode:(INAddMediaIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
@end

@interface INAddMediaMediaItemResolutionResult : INMediaItemResolutionResult
- (instancetype)initWithMediaItemResolutionResult:(INMediaItemResolutionResult *)mediaItemResolutionResult;
@end

@protocol INAddMediaIntentHandling <NSObject>
- (void)handleAddMedia:(INAddMediaIntent *)intent completion:(void (^)(INAddMediaIntentResponse *response))completion NS_SWIFT_ASYNC_NAME(handle(intent:));
@optional
- (void)resolveMediaItemsForAddMedia:(INAddMediaIntent *)intent withCompletion:(void (^)(NSArray<INAddMediaMediaItemResolutionResult *> *resolutionResults))completion NS_SWIFT_ASYNC_NAME(resolveMediaItems(for:));
@end

typedef NS_ENUM(NSInteger, INSearchForMediaIntentResponseCode) {
	INSearchForMediaIntentResponseCodeUnspecified = 0,
	INSearchForMediaIntentResponseCodeReady,
	INSearchForMediaIntentResponseCodeContinueInApp,
	INSearchForMediaIntentResponseCodeInProgress,
	INSearchForMediaIntentResponseCodeSuccess,
	INSearchForMediaIntentResponseCodeFailure,
	INSearchForMediaIntentResponseCodeFailureRequiringAppLaunch,
};

@interface INSearchForMediaIntent : INIntent
@property (readonly, copy, nullable) NSArray<INMediaItem *> *mediaItems;
@property (readonly, copy, nullable) INMediaSearch *mediaSearch;
@end

@interface INSearchForMediaIntentResponse : INIntentResponse
@property (readonly) INSearchForMediaIntentResponseCode code;
@property (copy, nullable) NSArray<INMediaItem *> *mediaItems;
- (instancetype)initWithCode:(INSearchForMediaIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
@end

@protocol INSearchForMediaIntentHandling <NSObject>
- (void)handleSearchForMedia:(INSearchForMediaIntent *)intent completion:(void (^)(INSearchForMediaIntentResponse *response))completion NS_SWIFT_ASYNC_NAME(handle(intent:));
@end

@interface INPlayMediaIntent : INIntent
@property (readonly, copy, nullable) NSArray<INMediaItem *> *mediaItems;
@property (readonly, copy, nullable) INMediaItem *mediaContainer;
@property (readonly, copy, nullable) NSNumber *playShuffled NS_REFINED_FOR_SWIFT;
@property (readonly) INPlaybackRepeatMode playbackRepeatMode;
@property (readonly, copy, nullable) NSNumber *resumePlayback NS_REFINED_FOR_SWIFT;
@property (readonly) INPlaybackQueueLocation playbackQueueLocation;
@property (readonly, copy, nullable) NSNumber *playbackSpeed NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable) INMediaSearch *mediaSearch;
- (instancetype)initWithMediaItems:(nullable NSArray<INMediaItem *> *)mediaItems mediaContainer:(nullable INMediaItem *)mediaContainer playShuffled:(nullable NSNumber *)playShuffled playbackRepeatMode:(INPlaybackRepeatMode)playbackRepeatMode resumePlayback:(nullable NSNumber *)resumePlayback playbackQueueLocation:(INPlaybackQueueLocation)playbackQueueLocation playbackSpeed:(nullable NSNumber *)playbackSpeed mediaSearch:(nullable INMediaSearch *)mediaSearch;
- (instancetype)initWithMediaItems:(nullable NSArray<INMediaItem *> *)mediaItems mediaContainer:(nullable INMediaItem *)mediaContainer playShuffled:(nullable NSNumber *)playShuffled playbackRepeatMode:(INPlaybackRepeatMode)playbackRepeatMode resumePlayback:(nullable NSNumber *)resumePlayback;
@end

@interface INPlayMediaIntentResponse : INIntentResponse
@property (readonly) INPlayMediaIntentResponseCode code;
@property (copy, nullable) NSDictionary<NSString *, id> *nowPlayingInfo;
- (instancetype)initWithCode:(INPlayMediaIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INPreferences : NSObject
+ (INSiriAuthorizationStatus)siriAuthorizationStatus;
+ (void)requestSiriAuthorization:(void (^)(INSiriAuthorizationStatus status))handler;
+ (NSString *)siriLanguageCode;
@end

@interface INUpcomingMediaManager : NSObject
@property (class, readonly) INUpcomingMediaManager *sharedManager;
- (void)setSuggestedMediaIntents:(NSOrderedSet<INPlayMediaIntent *> *)intents;
- (void)setPredictionMode:(INUpcomingMediaPredictionMode)mode forType:(INMediaItemType)type;
@end

// Restaurants, reservations and the card of a relevant shortcut.

@class CLLocation, INTermsAndConditions;

typedef NS_ENUM(NSInteger, INRestaurantReservationUserBookingStatus) {
	INRestaurantReservationUserBookingStatusPending = 0,
	INRestaurantReservationUserBookingStatusConfirmed,
	INRestaurantReservationUserBookingStatusDenied,
};

typedef NS_ENUM(NSInteger, INBookRestaurantReservationIntentCode) {
	INBookRestaurantReservationIntentCodeSuccess = 0,
	INBookRestaurantReservationIntentCodeDenied,
	INBookRestaurantReservationIntentCodeFailure,
	INBookRestaurantReservationIntentCodeFailureRequiringAppLaunch,
	INBookRestaurantReservationIntentCodeFailureRequiringAppLaunchMustVerifyCredentials,
	INBookRestaurantReservationIntentCodeFailureRequiringAppLaunchServiceTemporarilyUnavailable,
};

typedef NS_ENUM(NSInteger, INGetAvailableRestaurantReservationBookingsIntentCode) {
	INGetAvailableRestaurantReservationBookingsIntentCodeSuccess = 0,
	INGetAvailableRestaurantReservationBookingsIntentCodeFailure,
	INGetAvailableRestaurantReservationBookingsIntentCodeFailureRequestUnsatisfiable,
	INGetAvailableRestaurantReservationBookingsIntentCodeFailureRequestUnspecified,
};

typedef NS_ENUM(NSInteger, INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCode) {
	INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCodeSuccess = 0,
	INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCodeFailure,
	INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCodeUnspecified,
};

typedef NS_ENUM(NSInteger, INGetUserCurrentRestaurantReservationBookingsIntentResponseCode) {
	INGetUserCurrentRestaurantReservationBookingsIntentResponseCodeSuccess = 0,
	INGetUserCurrentRestaurantReservationBookingsIntentResponseCodeFailure,
	INGetUserCurrentRestaurantReservationBookingsIntentResponseCodeFailureRequestUnsatisfiable,
	INGetUserCurrentRestaurantReservationBookingsIntentResponseCodeUnspecified,
};

typedef NS_ENUM(NSInteger, INGetRestaurantGuestIntentResponseCode) {
	INGetRestaurantGuestIntentResponseCodeSuccess = 0,
	INGetRestaurantGuestIntentResponseCodeFailure,
};

@interface INRestaurant : NSObject <NSCopying, NSSecureCoding>
@property (copy) CLLocation *location;
@property (copy) NSString *name;
@property (copy) NSString *vendorIdentifier;
@property (copy) NSString *restaurantIdentifier;
- (instancetype)initWithLocation:(CLLocation *)location name:(NSString *)name vendorIdentifier:(NSString *)vendorIdentifier restaurantIdentifier:(NSString *)restaurantIdentifier;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INRestaurantGuest : INPerson
@property (copy, nullable) NSString *phoneNumber;
@property (copy, nullable) NSString *emailAddress;
- (instancetype)initWithNameComponents:(nullable NSPersonNameComponents *)nameComponents phoneNumber:(nullable NSString *)phoneNumber emailAddress:(nullable NSString *)emailAddress;
@end

@interface INRestaurantGuestDisplayPreferences : NSObject <NSCopying, NSSecureCoding>
@property BOOL nameFieldFirstNameOptional;
@property BOOL nameFieldLastNameOptional;
@property BOOL nameFieldShouldBeDisplayed;
@property BOOL emailAddressFieldShouldBeDisplayed;
@property BOOL phoneNumberFieldShouldBeDisplayed;
@property BOOL nameEditable;
@property BOOL emailAddressEditable;
@property BOOL phoneNumberEditable;
@end

@interface INRestaurantOffer : NSObject <NSCopying, NSSecureCoding>
@property (copy) NSString *offerTitleText;
@property (copy) NSString *offerDetailText;
@property (copy) NSString *offerIdentifier;
@end

@interface INRestaurantReservationBooking : NSObject <NSCopying, NSSecureCoding>
@property (copy) INRestaurant *restaurant;
@property (copy, nullable) NSString *bookingDescription;
@property (copy) NSDate *bookingDate;
@property NSUInteger partySize;
@property (copy) NSString *bookingIdentifier;
@property (getter=isBookingAvailable) BOOL bookingAvailable;
@property (copy, nullable) NSArray<INRestaurantOffer *> *offers;
@property BOOL requiresManualRequest;
@property BOOL requiresEmailAddress;
@property BOOL requiresName;
@property BOOL requiresPhoneNumber;
- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDate:(NSDate *)bookingDate partySize:(NSUInteger)partySize bookingIdentifier:(NSString *)bookingIdentifier;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INRestaurantReservationUserBooking : INRestaurantReservationBooking
@property (copy) INRestaurantGuest *guest;
@property (copy, nullable) NSString *advisementText;
@property (copy, nullable) INRestaurantOffer *selectedOffer;
@property (copy, nullable) NSString *guestProvidedSpecialRequestText;
@property INRestaurantReservationUserBookingStatus status;
@property (copy) NSDate *dateStatusModified;
- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDate:(NSDate *)bookingDate partySize:(NSUInteger)partySize bookingIdentifier:(NSString *)bookingIdentifier guest:(INRestaurantGuest *)guest status:(INRestaurantReservationUserBookingStatus)status dateStatusModified:(NSDate *)dateStatusModified;
@end

@interface INBookRestaurantReservationIntent : INIntent
@property (copy) INRestaurant *restaurant;
@property (copy) NSDateComponents *bookingDateComponents;
@property NSUInteger partySize;
@property (copy, nullable) NSString *bookingIdentifier;
@property (copy, nullable) INRestaurantGuest *guest;
@property (copy, nullable) INRestaurantOffer *selectedOffer;
@property (copy, nullable) NSString *guestProvidedSpecialRequestText;
- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDateComponents:(NSDateComponents *)bookingDateComponents partySize:(NSUInteger)partySize bookingIdentifier:(nullable NSString *)bookingIdentifier guest:(nullable INRestaurantGuest *)guest selectedOffer:(nullable INRestaurantOffer *)selectedOffer guestProvidedSpecialRequestText:(nullable NSString *)guestProvidedSpecialRequestText;
@end

@interface INGetAvailableRestaurantReservationBookingsIntent : INIntent
@property (copy) INRestaurant *restaurant;
@property NSUInteger partySize;
@property (copy, nullable) NSDateComponents *preferredBookingDateComponents;
@property (copy, nullable) NSNumber *maximumNumberOfResults;
@property (copy, nullable) NSDate *earliestBookingDateForResults;
@property (copy, nullable) NSDate *latestBookingDateForResults;
- (instancetype)initWithRestaurant:(INRestaurant *)restaurant partySize:(NSUInteger)partySize preferredBookingDateComponents:(nullable NSDateComponents *)preferredBookingDateComponents maximumNumberOfResults:(nullable NSNumber *)maximumNumberOfResults earliestBookingDateForResults:(nullable NSDate *)earliestBookingDateForResults latestBookingDateForResults:(nullable NSDate *)latestBookingDateForResults;
@end

@interface INGetAvailableRestaurantReservationBookingDefaultsIntent : INIntent
@property (copy, nullable) INRestaurant *restaurant;
- (instancetype)initWithRestaurant:(nullable INRestaurant *)restaurant;
@end

@interface INGetUserCurrentRestaurantReservationBookingsIntent : INIntent
@property (copy, nullable) INRestaurant *restaurant;
@property (copy, nullable) NSString *reservationIdentifier;
@property (copy, nullable) NSNumber *maximumNumberOfResults;
@property (copy, nullable) NSDate *earliestBookingDateForResults;
- (instancetype)initWithRestaurant:(nullable INRestaurant *)restaurant reservationIdentifier:(nullable NSString *)reservationIdentifier maximumNumberOfResults:(nullable NSNumber *)maximumNumberOfResults earliestBookingDateForResults:(nullable NSDate *)earliestBookingDateForResults;
@end

@interface INGetRestaurantGuestIntent : INIntent
@end

@interface INBookRestaurantReservationIntentResponse : INIntentResponse
@property (readonly) INBookRestaurantReservationIntentCode code;
@property (copy, nullable) INRestaurantReservationUserBooking *userBooking;
- (instancetype)initWithCode:(INBookRestaurantReservationIntentCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INGetAvailableRestaurantReservationBookingsIntentResponse : INIntentResponse
@property (readonly) INGetAvailableRestaurantReservationBookingsIntentCode code;
@property (readonly, copy) NSArray<INRestaurantReservationBooking *> *availableBookings;
@property (copy, nullable) NSString *localizedRestaurantDescriptionText;
@property (copy, nullable) NSString *localizedBookingAdvisementText;
@property (copy, nullable) INTermsAndConditions *termsAndConditions;
- (instancetype)initWithAvailableBookings:(NSArray<INRestaurantReservationBooking *> *)availableBookings code:(INGetAvailableRestaurantReservationBookingsIntentCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INGetAvailableRestaurantReservationBookingDefaultsIntentResponse : INIntentResponse
@property (readonly) INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCode code;
@property (readonly) NSUInteger defaultPartySize;
@property (readonly, copy) NSDate *defaultBookingDate;
@property (copy, nullable) NSNumber *maximumPartySize;
@property (copy, nullable) NSNumber *minimumPartySize;
@property (copy) INImage *providerImage;
- (instancetype)initWithDefaultPartySize:(NSUInteger)defaultPartySize defaultBookingDate:(NSDate *)defaultBookingDate code:(INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INGetUserCurrentRestaurantReservationBookingsIntentResponse : INIntentResponse
@property (readonly) INGetUserCurrentRestaurantReservationBookingsIntentResponseCode code;
@property (copy) NSArray<INRestaurantReservationUserBooking *> *userCurrentBookings;
- (instancetype)initWithUserCurrentBookings:(NSArray<INRestaurantReservationUserBooking *> *)userCurrentBookings code:(INGetUserCurrentRestaurantReservationBookingsIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INGetRestaurantGuestIntentResponse : INIntentResponse
@property (readonly) INGetRestaurantGuestIntentResponseCode code;
@property (copy, nullable) INRestaurantGuest *guest;
@property (copy, nullable) INRestaurantGuestDisplayPreferences *guestDisplayPreferences;
- (instancetype)initWithCode:(INGetRestaurantGuestIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

// Rides. Darling has no INPaymentMethod, INDateComponentsRange or INRideStatus yet, so the properties of these types
// can only be nil.

@class CLPlacemark, INPaymentMethod, INRideStatus;

typedef NS_ENUM(NSInteger, INGetRideStatusIntentResponseCode) {
	INGetRideStatusIntentResponseCodeUnspecified = 0,
	INGetRideStatusIntentResponseCodeReady,
	INGetRideStatusIntentResponseCodeInProgress,
	INGetRideStatusIntentResponseCodeSuccess,
	INGetRideStatusIntentResponseCodeFailure,
	INGetRideStatusIntentResponseCodeFailureRequiringAppLaunch,
	INGetRideStatusIntentResponseCodeFailureRequiringAppLaunchMustVerifyCredentials,
	INGetRideStatusIntentResponseCodeFailureRequiringAppLaunchServiceTemporarilyUnavailable,
};

@interface INRequestRideIntent : INIntent
@property (readonly, copy, nullable) CLPlacemark *pickupLocation;
@property (readonly, copy, nullable) CLPlacemark *dropOffLocation;
@property (readonly, copy, nullable) INSpeakableString *rideOptionName;
@property (readonly, copy, nullable) NSNumber *partySize;
@property (readonly, copy, nullable) INPaymentMethod *paymentMethod;
@property (readonly, copy, nullable) INDateComponentsRange *scheduledPickupTime;
- (instancetype)initWithPickupLocation:(nullable CLPlacemark *)pickupLocation dropOffLocation:(nullable CLPlacemark *)dropOffLocation rideOptionName:(nullable INSpeakableString *)rideOptionName partySize:(nullable NSNumber *)partySize paymentMethod:(nullable INPaymentMethod *)paymentMethod scheduledPickupTime:(nullable INDateComponentsRange *)scheduledPickupTime;
@end

@interface INListRideOptionsIntent : INIntent
@property (readonly, copy, nullable) CLPlacemark *pickupLocation;
@property (readonly, copy, nullable) CLPlacemark *dropOffLocation;
- (instancetype)initWithPickupLocation:(nullable CLPlacemark *)pickupLocation dropOffLocation:(nullable CLPlacemark *)dropOffLocation;
@end

@interface INGetRideStatusIntent : INIntent
@end

@interface INCancelRideIntent : INIntent
@property (readonly, copy) NSString *rideIdentifier;
- (instancetype)initWithRideIdentifier:(NSString *)rideIdentifier;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface INSendRideFeedbackIntent : INIntent
@property (readonly, copy) NSString *rideIdentifier;
@property (copy, nullable) NSNumber *rating;
@property (copy, nullable) INCurrencyAmount *tip;
- (instancetype)initWithRideIdentifier:(NSString *)rideIdentifier;
- (instancetype)init NS_UNAVAILABLE;
@end

// Not in the public headers, so nothing is known about its own properties.
@interface INReportIncidentIntent : INIntent
@end

@interface INGetRideStatusIntentResponse : INIntentResponse
@property (readonly) INGetRideStatusIntentResponseCode code;
@property (copy, nullable) INRideStatus *rideStatus;
- (instancetype)initWithCode:(INGetRideStatusIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END

#endif
