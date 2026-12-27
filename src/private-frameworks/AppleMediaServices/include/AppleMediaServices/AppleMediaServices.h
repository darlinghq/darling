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

@end

// Settings that Apple's servers have for an app. Darling doesn't download them, so every value is unavailable.
@interface AMSBag : NSObject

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
