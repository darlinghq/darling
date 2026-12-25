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

NS_ASSUME_NONNULL_BEGIN

// The model classes of the messaging and calling intents, interactions and shortcuts.

FOUNDATION_EXPORT NSString * const INSendMessageIntentIdentifier;
FOUNDATION_EXPORT NSString * const INSearchForMessagesIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartCallIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartAudioCallIntentIdentifier;
FOUNDATION_EXPORT NSString * const INStartVideoCallIntentIdentifier;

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

@interface INSpeakableString : NSObject <NSCopying, NSSecureCoding>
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

@interface INRelevantShortcut : NSObject <NSSecureCoding, NSCopying>
@property (copy) NSArray<INRelevanceProvider *> *relevanceProviders;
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

NS_ASSUME_NONNULL_END

#endif
