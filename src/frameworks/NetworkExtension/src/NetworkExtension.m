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

#import <NetworkExtension/NetworkExtension.h>

// The host's Wi-Fi is not managed from inside Darling: there is no current hotspot network to report, and applying a
// configuration fails with NEHotspotConfigurationErrorSystemConfiguration, the documented error for a configuration
// the system could not apply. Completion handlers run on the main queue.

NSErrorDomain const NEHotspotConfigurationErrorDomain = @"NEHotspotConfigurationErrorDomain";

@implementation NEHotspotNetwork

+ (void)fetchCurrentWithCompletionHandler:(void (^)(NEHotspotNetwork *))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{
		completionHandler(nil);
	});
}

@end

@implementation NEHotspotConfiguration

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithSSID:(NSString *)SSID prefix:(NSString *)prefix
{
	if (!(self = [super init]))
		return nil;
	_SSID = [SSID copy];
	_SSIDPrefix = [prefix copy];
	return self;
}

- (instancetype)initWithSSID:(NSString *)SSID
{
	return [self initWithSSID: SSID prefix: nil];
}

- (instancetype)initWithSSID:(NSString *)SSID passphrase:(NSString *)passphrase isWEP:(BOOL)isWEP
{
	return [self initWithSSID: SSID prefix: nil];
}

- (instancetype)initWithSSIDPrefix:(NSString *)SSIDPrefix
{
	return [self initWithSSID: nil prefix: SSIDPrefix];
}

- (instancetype)initWithSSIDPrefix:(NSString *)SSIDPrefix passphrase:(NSString *)passphrase isWEP:(BOOL)isWEP
{
	return [self initWithSSID: nil prefix: SSIDPrefix];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [self initWithSSID: [coder decodeObjectOfClass: [NSString class] forKey: @"SSID"]
		prefix: [coder decodeObjectOfClass: [NSString class] forKey: @"SSIDPrefix"]];
	_joinOnce = [coder decodeBoolForKey: @"joinOnce"];
	_hidden = [coder decodeBoolForKey: @"hidden"];
	_lifeTimeInDays = [coder decodeObjectOfClass: [NSNumber class] forKey: @"lifeTimeInDays"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject: _SSID forKey: @"SSID"];
	[coder encodeObject: _SSIDPrefix forKey: @"SSIDPrefix"];
	[coder encodeBool: _joinOnce forKey: @"joinOnce"];
	[coder encodeBool: _hidden forKey: @"hidden"];
	[coder encodeObject: _lifeTimeInDays forKey: @"lifeTimeInDays"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEHotspotConfiguration *copy = [[NEHotspotConfiguration allocWithZone: zone] initWithSSID: _SSID prefix: _SSIDPrefix];
	copy.joinOnce = _joinOnce;
	copy.hidden = _hidden;
	copy.lifeTimeInDays = _lifeTimeInDays;
	return copy;
}

@end

@implementation NEHotspotConfigurationManager

+ (NEHotspotConfigurationManager *)sharedManager
{
	static NEHotspotConfigurationManager *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [NEHotspotConfigurationManager new];
	});
	return shared;
}

- (void)applyConfiguration:(NEHotspotConfiguration *)configuration completionHandler:(void (^)(NSError *))completionHandler
{
	if (!completionHandler)
		return;
	dispatch_async(dispatch_get_main_queue(), ^{
		completionHandler([NSError errorWithDomain: NEHotspotConfigurationErrorDomain
			code: NEHotspotConfigurationErrorSystemConfiguration userInfo: nil]);
	});
}

- (void)removeConfigurationForSSID:(NSString *)SSID
{
}

- (void)removeConfigurationForHS20DomainName:(NSString *)domainName
{
}

- (void)getConfiguredSSIDsWithCompletionHandler:(void (^)(NSArray<NSString *> *))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{
		completionHandler(@[]);
	});
}

@end
