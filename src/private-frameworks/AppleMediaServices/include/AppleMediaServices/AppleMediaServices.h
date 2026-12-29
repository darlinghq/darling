/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef APPLE_MEDIA_SERVICES_H
#define APPLE_MEDIA_SERVICES_H

#import <Accounts/ACAccountStore.h>
#import <Foundation/Foundation.h>

extern NSErrorDomain const AMSErrorDomain;

typedef NS_ENUM(NSUInteger, AMSBagValueType) {
	AMSBagValueTypeArray = 0,
	AMSBagValueTypeBool = 1,
	AMSBagValueTypeDouble = 2,
	AMSBagValueTypeInteger = 3,
	AMSBagValueTypeString = 4,
	AMSBagValueTypeURL = 5,
	AMSBagValueTypeDictionary = 6,
};

// nil for a value that is not one of the types above.
extern NSString *NSStringFromBagValueType(AMSBagValueType type);

// Imported by Books. macOS 26 has the same value.
extern const NSInteger AMSLookupMaximumBatchSize;

// A result or an error that comes later. Only the first one counts. The blocks run on the thread that finishes the
// promise, or at once if it is finished already.
@interface AMSPromise<ResultType> : NSObject

@property (readonly, getter=isFinished) BOOL finished;
@property (readonly, getter=isCancelled) BOOL cancelled;

+ (instancetype)promiseWithResult:(ResultType)result;
+ (instancetype)promiseWithError:(NSError *)error;

// Fails after the given number of seconds. 0 means never.
- (instancetype)initWithTimeout:(NSTimeInterval)timeout;
- (AMSPromise *)promiseWithTimeout:(NSTimeInterval)timeout;

- (BOOL)finishWithResult:(ResultType)result;
- (BOOL)finishWithError:(NSError *)error;
- (BOOL)finishWithResult:(ResultType)result error:(NSError *)error;
- (BOOL)finishWithPromise:(AMSPromise *)promise;
- (BOOL)cancel;
- (void (^)(ResultType result, NSError *error))completionHandlerAdapter;

- (ResultType)resultWithError:(NSError **)error;
- (ResultType)resultWithTimeout:(NSTimeInterval)timeout error:(NSError **)error;
- (ResultType)resultBeforeDate:(NSDate *)date error:(NSError **)error;
- (void)waitUntilFinished;
- (void)waitUntilFinishedWithTimeout:(NSTimeInterval)timeout;
- (void)resultWithCompletion:(void (^)(ResultType result, NSError *error))completion;

- (void)addFinishBlock:(void (^)(ResultType result, NSError *error))block;
- (void)addSuccessBlock:(void (^)(ResultType result))block;
- (void)addErrorBlock:(void (^)(NSError *error))block;

- (AMSPromise *)thenWithBlock:(AMSPromise *(^)(ResultType result))block;
- (AMSPromise *)catchWithBlock:(AMSPromise *(^)(NSError *error))block;
- (AMSPromise *)continueWithBlock:(AMSPromise *(^)(ResultType result, NSError *error))block;

@end

@interface AMSMutablePromise<ResultType> : AMSPromise<ResultType>
@end

@interface ACAccountStore (AppleMediaServices)

// One store for each media type, and one for nil.
+ (ACAccountStore *)ams_sharedAccountStore;
+ (ACAccountStore *)ams_sharedAccountStoreForMediaType:(NSString *)mediaType;

@end

@interface AMSBagValue : NSObject

@property (nonatomic, readonly, copy) NSString *key;
@property (nonatomic, readonly) AMSBagValueType valueType;
@property (nonatomic, readonly, getter=isLoaded) BOOL loaded;

- (id)valueWithError:(NSError **)error;
- (void)valueWithCompletion:(void (^)(id value, BOOL flag, NSError *error))completion;
- (AMSPromise *)valuePromise;

@end

// What the Swift API takes as a bag.
@protocol AMSBagProtocol
@end

// Settings that Apple's servers have for an app. Darling doesn't download them, so every value is unavailable.
@interface AMSBag : NSObject <AMSBagProtocol>

@property (nonatomic, readonly, copy) NSString *profile;
@property (nonatomic, readonly, copy) NSString *profileVersion;
@property (nonatomic, readonly, getter=isLoaded) BOOL loaded;
@property (nonatomic, readonly, getter=isExpired) BOOL expired;
@property (nonatomic, readonly) NSDate *expirationDate;

+ (instancetype)bagForProfile:(NSString *)profile profileVersion:(NSString *)profileVersion;

- (AMSBagValue *)arrayForKey:(NSString *)key;
- (AMSBagValue *)boolForKey:(NSString *)key;
- (AMSBagValue *)doubleForKey:(NSString *)key;
- (AMSBagValue *)integerForKey:(NSString *)key;
- (AMSBagValue *)stringForKey:(NSString *)key;
- (AMSBagValue *)URLForKey:(NSString *)key;
- (AMSBagValue *)dictionaryForKey:(NSString *)key;

@end

@interface AMSPushConfiguration : NSObject

@property (weak) id delegate;
@property (strong) NSSet *enabledActionTypes;
@property (strong) NSString *engagementPushTopic;
@property (strong) NSString *userNotificationExtensionId;

- (instancetype)initWithEnabledActionTypes:(NSSet *)actionTypes;

@end

// Handles the notifications that Apple's servers send to an app. Darling doesn't receive any.
@interface AMSPushHandler : NSObject

@property (readonly) AMSPushConfiguration *configuration;
@property (readonly) AMSBag *bag;
@property (weak) id delegate;

- (instancetype)initWithConfiguration:(AMSPushConfiguration *)configuration bag:(AMSBag *)bag;
- (BOOL)shouldHandleNotification:(NSDictionary *)notification;

@end

#endif
