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

#ifndef _PUSHKIT_H_
#define _PUSHKIT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *PKPushType NS_TYPED_EXTENSIBLE_ENUM;

FOUNDATION_EXPORT PKPushType const PKPushTypeVoIP;
FOUNDATION_EXPORT PKPushType const PKPushTypeComplication;
FOUNDATION_EXPORT PKPushType const PKPushTypeFileProvider;

/* Clean-room additions (Rung 5 ledger row 5 + Rung 4 guest probe G-batch2-consts).
   Public vs private header placement on macOS is UNKNOWN. Exact typedefs for
   PKPushTypeUserNotifications (GUESS: PKPushType const), PKNonMacTokenName
   (GUESS: NSString *const), and PKPushIncomingCallReportedNotification (GUESS:
   NSNotificationName const) share the same underlying NSString * symbol ABI. */
FOUNDATION_EXPORT PKPushType const PKPushTypeUserNotifications;
FOUNDATION_EXPORT NSString *const PKNonMacTokenName;
FOUNDATION_EXPORT NSNotificationName const PKPushIncomingCallReportedNotification;

@class PKPushRegistry;

@interface PKPushCredentials : NSObject
@property (readonly, copy) PKPushType type;
@property (readonly, copy) NSData *token;
@end

@interface PKPushPayload : NSObject
@property (readonly, copy) PKPushType type;
@property (readonly, copy) NSDictionary *dictionaryPayload;
@end

@protocol PKPushRegistryDelegate <NSObject>
@required
- (void)pushRegistry:(PKPushRegistry *)registry didUpdatePushCredentials:(PKPushCredentials *)pushCredentials forType:(PKPushType)type;
@optional
- (void)pushRegistry:(PKPushRegistry *)registry didReceiveIncomingPushWithPayload:(PKPushPayload *)payload forType:(PKPushType)type;
- (void)pushRegistry:(PKPushRegistry *)registry didReceiveIncomingPushWithPayload:(PKPushPayload *)payload forType:(PKPushType)type withCompletionHandler:(void (^)(void))completion;
- (void)pushRegistry:(PKPushRegistry *)registry didInvalidatePushTokenForType:(PKPushType)type;
@end

@interface PKPushRegistry : NSObject
@property (readwrite, weak, nullable) id<PKPushRegistryDelegate> delegate;
@property (readwrite, copy, nullable) NSSet<PKPushType> *desiredPushTypes;
- (instancetype)initWithQueue:(nullable dispatch_queue_t)queue NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (nullable NSData *)pushTokenForType:(PKPushType)type;
@end

/* Clean-room forwarding stubs (Rung 5 + Rung 4 G-batch2-consts). Superclass
   NSObject verified at Rung 4; public vs private header placement, ivar
   layouts, properties, protocols, and selectors are UNKNOWN (no _reserved
   padding or invented selectors). */
__attribute__((visibility("default")))
@interface PKPublicChannel : NSObject
@end

__attribute__((visibility("default")))
@interface PKUserNotificationsRemoteNotificationServiceConnection : NSObject
@end

__attribute__((visibility("default")))
@interface PKVoIPPushMetadata : NSObject
@end

NS_ASSUME_NONNULL_END

#endif
