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

#ifndef _WATCHCONNECTIVITY_H_
#define _WATCHCONNECTIVITY_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, WCSessionActivationState) {
	WCSessionActivationStateNotActivated = 0,
	WCSessionActivationStateInactive = 1,
	WCSessionActivationStateActivated = 2,
};

@class WCSession;

@protocol WCSessionDelegate <NSObject>
- (void)session:(WCSession *)session activationDidCompleteWithState:(WCSessionActivationState)activationState error:(nullable NSError *)error;
@optional
- (void)sessionDidBecomeInactive:(WCSession *)session;
- (void)sessionDidDeactivate:(WCSession *)session;
@end

@interface WCSession : NSObject
+ (BOOL)isSupported;
@property (class, readonly, strong) WCSession *defaultSession;
@property (nonatomic, weak, nullable) id<WCSessionDelegate> delegate;
@property (nonatomic, readonly) WCSessionActivationState activationState;
@property (nonatomic, readonly, getter=isPaired) BOOL paired;
@property (nonatomic, readonly, getter=isWatchAppInstalled) BOOL watchAppInstalled;
@property (nonatomic, readonly, getter=isReachable) BOOL reachable;
- (void)activateSession;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END

#endif
