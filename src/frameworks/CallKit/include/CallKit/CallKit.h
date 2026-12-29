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

#ifndef _CALLKIT_H_
#define _CALLKIT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSErrorDomain const CXErrorDomain;
FOUNDATION_EXPORT NSErrorDomain const CXErrorDomainIncomingCall;
FOUNDATION_EXPORT NSErrorDomain const CXErrorDomainRequestTransaction;

typedef NS_ERROR_ENUM(CXErrorDomain, CXErrorCode) {
	CXErrorCodeUnknownError = 0,
	CXErrorCodeUnentitled = 1,
	CXErrorCodeInvalidArgument = 2,
	CXErrorCodeMissingVoIPBackgroundMode = 3,
};

typedef NS_ERROR_ENUM(CXErrorDomainIncomingCall, CXErrorCodeIncomingCallError) {
	CXErrorCodeIncomingCallErrorUnknown = 0,
	CXErrorCodeIncomingCallErrorUnentitled = 1,
	CXErrorCodeIncomingCallErrorCallUUIDAlreadyExists = 2,
	CXErrorCodeIncomingCallErrorFilteredByDoNotDisturb = 3,
	CXErrorCodeIncomingCallErrorFilteredByBlockList = 4,
	CXErrorCodeIncomingCallErrorFilteredDuringRestrictedSharingMode = 5,
	CXErrorCodeIncomingCallErrorCallIsProtected = 6,
	CXErrorCodeIncomingCallErrorFilteredBySensitiveParticipants = 7,
};

typedef NS_ERROR_ENUM(CXErrorDomainRequestTransaction, CXErrorCodeRequestTransactionError) {
	CXErrorCodeRequestTransactionErrorUnknown = 0,
	CXErrorCodeRequestTransactionErrorUnentitled = 1,
	CXErrorCodeRequestTransactionErrorUnknownCallProvider = 2,
	CXErrorCodeRequestTransactionErrorEmptyTransaction = 3,
	CXErrorCodeRequestTransactionErrorUnknownCallUUID = 4,
	CXErrorCodeRequestTransactionErrorCallUUIDAlreadyExists = 5,
	CXErrorCodeRequestTransactionErrorInvalidAction = 6,
	CXErrorCodeRequestTransactionErrorMaximumCallGroupsReached = 7,
};

typedef NS_ENUM(NSInteger, CXHandleType) {
	CXHandleTypeGeneric = 1,
	CXHandleTypePhoneNumber = 2,
	CXHandleTypeEmailAddress = 3,
};

typedef NS_ENUM(NSInteger, CXCallEndedReason) {
	CXCallEndedReasonFailed = 1,
	CXCallEndedReasonRemoteEnded = 2,
	CXCallEndedReasonUnanswered = 3,
	CXCallEndedReasonAnsweredElsewhere = 4,
	CXCallEndedReasonDeclinedElsewhere = 5,
};

@interface CXHandle : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly) CXHandleType type;
@property (nonatomic, readonly, copy) NSString *value;
- (instancetype)initWithType:(CXHandleType)type value:(NSString *)value NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (BOOL)isEqualToHandle:(CXHandle *)handle;
@end

@interface CXCallUpdate : NSObject <NSCopying>
@property (nonatomic, copy, nullable) CXHandle *remoteHandle;
@property (nonatomic, copy, nullable) NSString *localizedCallerName;
@property (nonatomic) BOOL supportsHolding;
@property (nonatomic) BOOL supportsGrouping;
@property (nonatomic) BOOL supportsUngrouping;
@property (nonatomic) BOOL supportsDTMF;
@property (nonatomic) BOOL hasVideo;
@end

@interface CXAction : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly, copy) NSUUID *UUID;
@property (nonatomic, readonly, getter=isComplete) BOOL complete;
@property (nonatomic, readonly, strong) NSDate *timeoutDate;
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (void)fulfill;
- (void)fail;
@end

@interface CXCallAction : CXAction
@property (nonatomic, readonly, copy) NSUUID *callUUID;
- (instancetype)initWithCallUUID:(NSUUID *)callUUID NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface CXStartCallAction : CXCallAction
@property (nonatomic, copy) CXHandle *handle;
@property (nonatomic, copy, nullable) NSString *contactIdentifier;
@property (nonatomic, getter=isVideo) BOOL video;
- (instancetype)initWithCallUUID:(NSUUID *)callUUID handle:(CXHandle *)handle;
- (void)fulfillWithDateStarted:(NSDate *)dateStarted;
@end

@interface CXAnswerCallAction : CXCallAction
- (void)fulfillWithDateConnected:(NSDate *)dateConnected;
@end

@interface CXEndCallAction : CXCallAction
- (void)fulfillWithDateEnded:(NSDate *)dateEnded;
@end

@interface CXSetHeldCallAction : CXCallAction
@property (nonatomic, getter=isOnHold) BOOL onHold;
- (instancetype)initWithCallUUID:(NSUUID *)callUUID onHold:(BOOL)onHold;
@end

@interface CXSetMutedCallAction : CXCallAction
@property (nonatomic, getter=isMuted) BOOL muted;
- (instancetype)initWithCallUUID:(NSUUID *)callUUID muted:(BOOL)muted;
@end

@interface CXTransaction : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly, copy) NSUUID *UUID;
@property (nonatomic, readonly, getter=isComplete) BOOL complete;
@property (nonatomic, readonly, copy) NSArray<__kindof CXAction *> *actions;
- (instancetype)initWithActions:(NSArray<CXAction *> *)actions NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithAction:(CXAction *)action;
- (void)addAction:(CXAction *)action;
@end

@interface CXCall : NSObject
@property (nonatomic, readonly, copy) NSUUID *UUID;
@property (nonatomic, readonly, getter=isOutgoing) BOOL outgoing;
@property (nonatomic, readonly, getter=isOnHold) BOOL onHold;
@property (nonatomic, readonly) BOOL hasConnected;
@property (nonatomic, readonly) BOOL hasEnded;
- (instancetype)init NS_UNAVAILABLE;
- (BOOL)isEqualToCall:(CXCall *)call;
@end

@class CXCallObserver;

@protocol CXCallObserverDelegate <NSObject>
- (void)callObserver:(CXCallObserver *)callObserver callChanged:(CXCall *)call;
@end

@interface CXCallObserver : NSObject
@property (nonatomic, readonly, copy) NSArray<CXCall *> *calls;
- (void)setDelegate:(nullable id<CXCallObserverDelegate>)delegate queue:(nullable dispatch_queue_t)queue;
@end

@interface CXProviderConfiguration : NSObject <NSCopying>
@property (nonatomic, readonly, copy) NSString *localizedName;
@property (nonatomic, strong, nullable) NSString *ringtoneSound;
@property (nonatomic, copy, nullable) NSData *iconTemplateImageData;
@property (nonatomic) NSUInteger maximumCallGroups;
@property (nonatomic) NSUInteger maximumCallsPerCallGroup;
@property (nonatomic) BOOL includesCallsInRecents;
@property (nonatomic) BOOL supportsVideo;
@property (nonatomic, copy) NSSet<NSNumber *> *supportedHandleTypes;
- (instancetype)init;
- (instancetype)initWithLocalizedName:(NSString *)localizedName;
@end

@class CXProvider;

@protocol CXProviderDelegate <NSObject>
- (void)providerDidReset:(CXProvider *)provider;
@optional
- (void)providerDidBegin:(CXProvider *)provider;
- (BOOL)provider:(CXProvider *)provider executeTransaction:(CXTransaction *)transaction;
- (void)provider:(CXProvider *)provider performStartCallAction:(CXStartCallAction *)action;
- (void)provider:(CXProvider *)provider performAnswerCallAction:(CXAnswerCallAction *)action;
- (void)provider:(CXProvider *)provider performEndCallAction:(CXEndCallAction *)action;
- (void)provider:(CXProvider *)provider performSetHeldCallAction:(CXSetHeldCallAction *)action;
- (void)provider:(CXProvider *)provider performSetMutedCallAction:(CXSetMutedCallAction *)action;
- (void)provider:(CXProvider *)provider timedOutPerformingAction:(CXAction *)action;
@end

@interface CXProvider : NSObject
@property (nonatomic, readwrite, copy) CXProviderConfiguration *configuration;
@property (nonatomic, readonly, copy) NSArray<CXTransaction *> *pendingTransactions;
- (instancetype)initWithConfiguration:(CXProviderConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (void)setDelegate:(nullable id<CXProviderDelegate>)delegate queue:(nullable dispatch_queue_t)queue;
- (void)reportNewIncomingCallWithUUID:(NSUUID *)UUID update:(CXCallUpdate *)update completion:(void (^)(NSError * _Nullable error))completion;
- (void)reportCallWithUUID:(NSUUID *)UUID updated:(CXCallUpdate *)update;
- (void)reportCallWithUUID:(NSUUID *)UUID endedAtDate:(nullable NSDate *)dateEnded reason:(CXCallEndedReason)endedReason;
- (void)reportOutgoingCallWithUUID:(NSUUID *)UUID startedConnectingAtDate:(nullable NSDate *)dateStartedConnecting;
- (void)reportOutgoingCallWithUUID:(NSUUID *)UUID connectedAtDate:(nullable NSDate *)dateConnected;
- (void)invalidate;
@end

@interface CXCallController : NSObject
@property (nonatomic, readonly, strong) CXCallObserver *callObserver;
- (instancetype)init;
- (instancetype)initWithQueue:(dispatch_queue_t)queue NS_DESIGNATED_INITIALIZER;
- (void)requestTransaction:(CXTransaction *)transaction completion:(void (^)(NSError * _Nullable error))completion;
- (void)requestTransactionWithActions:(NSArray<CXAction *> *)actions completion:(void (^)(NSError * _Nullable error))completion;
- (void)requestTransactionWithAction:(CXAction *)action completion:(void (^)(NSError * _Nullable error))completion;
@end

NS_ASSUME_NONNULL_END

#endif
