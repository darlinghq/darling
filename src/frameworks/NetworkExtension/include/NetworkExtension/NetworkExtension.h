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

#ifndef _NETWORKEXTENSION_H_
#define _NETWORKEXTENSION_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Only the Wi-Fi hotspot configuration API.

FOUNDATION_EXPORT NSErrorDomain const NEHotspotConfigurationErrorDomain;

typedef NS_ERROR_ENUM(NEHotspotConfigurationErrorDomain, NEHotspotConfigurationError) {
	NEHotspotConfigurationErrorInvalid = 0,
	NEHotspotConfigurationErrorInvalidSSID = 1,
	NEHotspotConfigurationErrorInvalidWPAPassphrase = 2,
	NEHotspotConfigurationErrorInvalidWEPPassphrase = 3,
	NEHotspotConfigurationErrorInvalidEAPSettings = 4,
	NEHotspotConfigurationErrorInvalidHS20Settings = 5,
	NEHotspotConfigurationErrorInvalidHS20DomainName = 6,
	NEHotspotConfigurationErrorUserDenied = 7,
	NEHotspotConfigurationErrorInternal = 8,
	NEHotspotConfigurationErrorPending = 9,
	NEHotspotConfigurationErrorSystemConfiguration = 10,
	NEHotspotConfigurationErrorUnknown = 11,
	NEHotspotConfigurationErrorJoinOnceNotSupported = 12,
	NEHotspotConfigurationErrorAlreadyAssociated = 13,
	NEHotspotConfigurationErrorApplicationIsNotInForeground = 14,
	NEHotspotConfigurationErrorInvalidSSIDPrefix = 15,
	NEHotspotConfigurationErrorUserUnauthorized = 16,
	NEHotspotConfigurationErrorSystemDenied = 17,
};

@interface NEHotspotNetwork : NSObject
@property (readonly) NSString *SSID;
@property (readonly) NSString *BSSID;
@property (readonly) double signalStrength;
@property (readonly, getter=isSecure) BOOL secure;
+ (void)fetchCurrentWithCompletionHandler:(void (^)(NEHotspotNetwork * _Nullable currentNetwork))completionHandler;
@end

@interface NEHotspotConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (readonly) NSString *SSID;
@property (readonly) NSString *SSIDPrefix;
@property BOOL joinOnce;
@property (copy) NSNumber *lifeTimeInDays;
@property BOOL hidden;
- (instancetype)initWithSSID:(NSString *)SSID;
- (instancetype)initWithSSID:(NSString *)SSID passphrase:(NSString *)passphrase isWEP:(BOOL)isWEP;
- (instancetype)initWithSSIDPrefix:(NSString *)SSIDPrefix;
- (instancetype)initWithSSIDPrefix:(NSString *)SSIDPrefix passphrase:(NSString *)passphrase isWEP:(BOOL)isWEP;
@end

@interface NEHotspotConfigurationManager : NSObject
@property (class, readonly, strong) NEHotspotConfigurationManager *sharedManager;
- (void)applyConfiguration:(NEHotspotConfiguration *)configuration completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
- (void)removeConfigurationForSSID:(NSString *)SSID;
- (void)removeConfigurationForHS20DomainName:(NSString *)domainName;
- (void)getConfiguredSSIDsWithCompletionHandler:(void (^)(NSArray<NSString *> *))completionHandler;
@end

NS_ASSUME_NONNULL_END

#endif
