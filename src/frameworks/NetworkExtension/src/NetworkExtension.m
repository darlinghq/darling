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

// Personal VPN preferences are kept in memory per process; starting a tunnel fails with NEVPNErrorDomain
// because Darling does not manage host network tunnels.

NSErrorDomain const NEVPNErrorDomain = @"NEVPNErrorDomain";
NSNotificationName const NEVPNStatusDidChangeNotification = @"com.apple.networkextension.statuschanged";
NSNotificationName const NEVPNConfigurationChangeNotification = @"com.apple.networkextension.app-configuration-changed";

@implementation NEProxyServer

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithAddress:(NSString *)address port:(NSInteger)port
{
	if (!(self = [super init]))
		return nil;
	_address = [address copy];
	_port = port;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *addr = [coder decodeObjectOfClass:[NSString class] forKey:@"address"] ?: @"";
	if (!(self = [self initWithAddress:addr port:[coder decodeIntegerForKey:@"port"]]))
		return nil;
	_authenticationRequired = [coder decodeBoolForKey:@"authenticationRequired"];
	_username = [[coder decodeObjectOfClass:[NSString class] forKey:@"username"] copy];
	_password = [[coder decodeObjectOfClass:[NSString class] forKey:@"password"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_address forKey:@"address"];
	[coder encodeInteger:_port forKey:@"port"];
	[coder encodeBool:_authenticationRequired forKey:@"authenticationRequired"];
	[coder encodeObject:_username forKey:@"username"];
	[coder encodeObject:_password forKey:@"password"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEProxyServer *copy = [[NEProxyServer allocWithZone:zone] initWithAddress:_address port:_port];
	copy.authenticationRequired = _authenticationRequired;
	copy.username = _username;
	copy.password = _password;
	return copy;
}

@end

@implementation NEProxySettings

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super init]))
		return nil;
	NSSet *strArray = [NSSet setWithObjects:[NSArray class], [NSString class], nil];
	_autoProxyConfigurationEnabled = [coder decodeBoolForKey:@"autoProxyConfigurationEnabled"];
	_proxyAutoConfigurationURL = [[coder decodeObjectOfClass:[NSURL class] forKey:@"proxyAutoConfigurationURL"] copy];
	_proxyAutoConfigurationJavaScript = [[coder decodeObjectOfClass:[NSString class] forKey:@"proxyAutoConfigurationJavaScript"] copy];
	_HTTPEnabled = [coder decodeBoolForKey:@"HTTPEnabled"];
	_HTTPServer = [[coder decodeObjectOfClass:[NEProxyServer class] forKey:@"HTTPServer"] copy];
	_HTTPSEnabled = [coder decodeBoolForKey:@"HTTPSEnabled"];
	_HTTPSServer = [[coder decodeObjectOfClass:[NEProxyServer class] forKey:@"HTTPSServer"] copy];
	_excludeSimpleHostnames = [coder decodeBoolForKey:@"excludeSimpleHostnames"];
	_exceptionList = [[coder decodeObjectOfClasses:strArray forKey:@"exceptionList"] copy];
	_matchDomains = [[coder decodeObjectOfClasses:strArray forKey:@"matchDomains"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeBool:_autoProxyConfigurationEnabled forKey:@"autoProxyConfigurationEnabled"];
	[coder encodeObject:_proxyAutoConfigurationURL forKey:@"proxyAutoConfigurationURL"];
	[coder encodeObject:_proxyAutoConfigurationJavaScript forKey:@"proxyAutoConfigurationJavaScript"];
	[coder encodeBool:_HTTPEnabled forKey:@"HTTPEnabled"];
	[coder encodeObject:_HTTPServer forKey:@"HTTPServer"];
	[coder encodeBool:_HTTPSEnabled forKey:@"HTTPSEnabled"];
	[coder encodeObject:_HTTPSServer forKey:@"HTTPSServer"];
	[coder encodeBool:_excludeSimpleHostnames forKey:@"excludeSimpleHostnames"];
	[coder encodeObject:_exceptionList forKey:@"exceptionList"];
	[coder encodeObject:_matchDomains forKey:@"matchDomains"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEProxySettings *copy = [[NEProxySettings allocWithZone:zone] init];
	copy.autoProxyConfigurationEnabled = _autoProxyConfigurationEnabled;
	copy.proxyAutoConfigurationURL = _proxyAutoConfigurationURL;
	copy.proxyAutoConfigurationJavaScript = _proxyAutoConfigurationJavaScript;
	copy.HTTPEnabled = _HTTPEnabled;
	copy.HTTPServer = _HTTPServer;
	copy.HTTPSEnabled = _HTTPSEnabled;
	copy.HTTPSServer = _HTTPSServer;
	copy.excludeSimpleHostnames = _excludeSimpleHostnames;
	copy.exceptionList = _exceptionList;
	copy.matchDomains = _matchDomains;
	return copy;
}

@end

@implementation NEOnDemandRule {
@protected
	NEOnDemandRuleAction _action;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (NEOnDemandRuleAction)action { return _action; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [self init]))
		return nil;
	NSSet *strArray = [NSSet setWithObjects:[NSArray class], [NSString class], nil];
	if ([coder containsValueForKey:@"action"]) {
		NSInteger decoded = [coder decodeIntegerForKey:@"action"];
		if (decoded != 0)
			_action = decoded;
	}
	_DNSSearchDomainMatch = [[coder decodeObjectOfClasses:strArray forKey:@"DNSSearchDomainMatch"] copy];
	_DNSServerAddressMatch = [[coder decodeObjectOfClasses:strArray forKey:@"DNSServerAddressMatch"] copy];
	_interfaceTypeMatch = [coder decodeIntegerForKey:@"interfaceTypeMatch"];
	_SSIDMatch = [[coder decodeObjectOfClasses:strArray forKey:@"SSIDMatch"] copy];
	_probeURL = [[coder decodeObjectOfClass:[NSURL class] forKey:@"probeURL"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_action forKey:@"action"];
	[coder encodeObject:_DNSSearchDomainMatch forKey:@"DNSSearchDomainMatch"];
	[coder encodeObject:_DNSServerAddressMatch forKey:@"DNSServerAddressMatch"];
	[coder encodeInteger:_interfaceTypeMatch forKey:@"interfaceTypeMatch"];
	[coder encodeObject:_SSIDMatch forKey:@"SSIDMatch"];
	[coder encodeObject:_probeURL forKey:@"probeURL"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEOnDemandRule *copy = [[[self class] allocWithZone:zone] init];
	copy->_action = _action;
	copy.DNSSearchDomainMatch = _DNSSearchDomainMatch;
	copy.DNSServerAddressMatch = _DNSServerAddressMatch;
	copy.interfaceTypeMatch = _interfaceTypeMatch;
	copy.SSIDMatch = _SSIDMatch;
	copy.probeURL = _probeURL;
	return copy;
}

@end

@implementation NEOnDemandRuleConnect
- (instancetype)init
{
	if ((self = [super init]))
		_action = NEOnDemandRuleActionConnect;
	return self;
}
@end

@implementation NEOnDemandRuleDisconnect
- (instancetype)init
{
	if ((self = [super init]))
		_action = NEOnDemandRuleActionDisconnect;
	return self;
}
@end

@implementation NEOnDemandRuleIgnore
- (instancetype)init
{
	if ((self = [super init]))
		_action = NEOnDemandRuleActionIgnore;
	return self;
}
@end

@implementation NEOnDemandRuleEvaluateConnection

- (instancetype)init
{
	if ((self = [super init]))
		_action = NEOnDemandRuleActionEvaluateConnection;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder:coder]))
		return nil;
	NSSet *classes = [NSSet setWithObjects:[NSArray class], [NSString class], [NSURL class], [NSDictionary class], nil];
	_connectionRules = [[coder decodeObjectOfClasses:classes forKey:@"connectionRules"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeObject:_connectionRules forKey:@"connectionRules"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEOnDemandRuleEvaluateConnection *copy = [super copyWithZone:zone];
	copy.connectionRules = _connectionRules;
	return copy;
}

@end
