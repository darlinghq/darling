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

+ (BOOL)supportsSecureCoding { return YES; }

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

@implementation NEVPNProtocol

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super init]))
		return nil;
	_serverAddress = [[coder decodeObjectOfClass:[NSString class] forKey:@"serverAddress"] copy];
	_username = [[coder decodeObjectOfClass:[NSString class] forKey:@"username"] copy];
	_passwordReference = [[coder decodeObjectOfClass:[NSData class] forKey:@"passwordReference"] copy];
	_identityReference = [[coder decodeObjectOfClass:[NSData class] forKey:@"identityReference"] copy];
	_identityData = [[coder decodeObjectOfClass:[NSData class] forKey:@"identityData"] copy];
	_identityDataPassword = [[coder decodeObjectOfClass:[NSString class] forKey:@"identityDataPassword"] copy];
	_disconnectOnSleep = [coder decodeBoolForKey:@"disconnectOnSleep"];
	_proxySettings = [[coder decodeObjectOfClass:[NEProxySettings class] forKey:@"proxySettings"] copy];
	_includeAllNetworks = [coder decodeBoolForKey:@"includeAllNetworks"];
	_excludeLocalNetworks = [coder decodeBoolForKey:@"excludeLocalNetworks"];
	_excludeCellularServices = [coder decodeBoolForKey:@"excludeCellularServices"];
	_excludeAPNs = [coder decodeBoolForKey:@"excludeAPNs"];
	_enforceRoutes = [coder decodeBoolForKey:@"enforceRoutes"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_serverAddress forKey:@"serverAddress"];
	[coder encodeObject:_username forKey:@"username"];
	[coder encodeObject:_passwordReference forKey:@"passwordReference"];
	[coder encodeObject:_identityReference forKey:@"identityReference"];
	[coder encodeObject:_identityData forKey:@"identityData"];
	[coder encodeObject:_identityDataPassword forKey:@"identityDataPassword"];
	[coder encodeBool:_disconnectOnSleep forKey:@"disconnectOnSleep"];
	[coder encodeObject:_proxySettings forKey:@"proxySettings"];
	[coder encodeBool:_includeAllNetworks forKey:@"includeAllNetworks"];
	[coder encodeBool:_excludeLocalNetworks forKey:@"excludeLocalNetworks"];
	[coder encodeBool:_excludeCellularServices forKey:@"excludeCellularServices"];
	[coder encodeBool:_excludeAPNs forKey:@"excludeAPNs"];
	[coder encodeBool:_enforceRoutes forKey:@"enforceRoutes"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEVPNProtocol *copy = [[[self class] allocWithZone:zone] init];
	copy.serverAddress = _serverAddress;
	copy.username = _username;
	copy.passwordReference = _passwordReference;
	copy.identityReference = _identityReference;
	copy.identityData = _identityData;
	copy.identityDataPassword = _identityDataPassword;
	copy.disconnectOnSleep = _disconnectOnSleep;
	copy.proxySettings = _proxySettings;
	copy.includeAllNetworks = _includeAllNetworks;
	copy.excludeLocalNetworks = _excludeLocalNetworks;
	copy.excludeCellularServices = _excludeCellularServices;
	copy.excludeAPNs = _excludeAPNs;
	copy.enforceRoutes = _enforceRoutes;
	return copy;
}

@end

@implementation NEVPNProtocolIPSec

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder:coder]))
		return nil;
	_authenticationMethod = [coder decodeIntegerForKey:@"authenticationMethod"];
	_useExtendedAuthentication = [coder decodeBoolForKey:@"useExtendedAuthentication"];
	_sharedSecretReference = [[coder decodeObjectOfClass:[NSData class] forKey:@"sharedSecretReference"] copy];
	_localIdentifier = [[coder decodeObjectOfClass:[NSString class] forKey:@"localIdentifier"] copy];
	_remoteIdentifier = [[coder decodeObjectOfClass:[NSString class] forKey:@"remoteIdentifier"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeInteger:_authenticationMethod forKey:@"authenticationMethod"];
	[coder encodeBool:_useExtendedAuthentication forKey:@"useExtendedAuthentication"];
	[coder encodeObject:_sharedSecretReference forKey:@"sharedSecretReference"];
	[coder encodeObject:_localIdentifier forKey:@"localIdentifier"];
	[coder encodeObject:_remoteIdentifier forKey:@"remoteIdentifier"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEVPNProtocolIPSec *copy = [super copyWithZone:zone];
	copy.authenticationMethod = _authenticationMethod;
	copy.useExtendedAuthentication = _useExtendedAuthentication;
	copy.sharedSecretReference = _sharedSecretReference;
	copy.localIdentifier = _localIdentifier;
	copy.remoteIdentifier = _remoteIdentifier;
	return copy;
}

@end

@implementation NEVPNIKEv2SecurityAssociationParameters

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_encryptionAlgorithm = NEVPNIKEv2EncryptionAlgorithmAES256;
	_integrityAlgorithm = NEVPNIKEv2IntegrityAlgorithmSHA256;
	_diffieHellmanGroup = NEVPNIKEv2DiffieHellmanGroup14;
	_lifetimeMinutes = 60;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [self init]))
		return nil;
	_encryptionAlgorithm = [coder decodeIntegerForKey:@"encryptionAlgorithm"];
	_integrityAlgorithm = [coder decodeIntegerForKey:@"integrityAlgorithm"];
	_diffieHellmanGroup = [coder decodeIntegerForKey:@"diffieHellmanGroup"];
	_lifetimeMinutes = [coder decodeInt32ForKey:@"lifetimeMinutes"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_encryptionAlgorithm forKey:@"encryptionAlgorithm"];
	[coder encodeInteger:_integrityAlgorithm forKey:@"integrityAlgorithm"];
	[coder encodeInteger:_diffieHellmanGroup forKey:@"diffieHellmanGroup"];
	[coder encodeInt32:_lifetimeMinutes forKey:@"lifetimeMinutes"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEVPNIKEv2SecurityAssociationParameters *copy = [[NEVPNIKEv2SecurityAssociationParameters allocWithZone:zone] init];
	copy.encryptionAlgorithm = _encryptionAlgorithm;
	copy.integrityAlgorithm = _integrityAlgorithm;
	copy.diffieHellmanGroup = _diffieHellmanGroup;
	copy.lifetimeMinutes = _lifetimeMinutes;
	return copy;
}

@end

@implementation NEVPNProtocolIKEv2

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_deadPeerDetectionRate = NEVPNIKEv2DeadPeerDetectionRateMedium;
	_certificateType = NEVPNIKEv2CertificateTypeRSA;
	_IKESecurityAssociationParameters = [[NEVPNIKEv2SecurityAssociationParameters alloc] init];
	_childSecurityAssociationParameters = [[NEVPNIKEv2SecurityAssociationParameters alloc] init];
	_childSecurityAssociationParameters.lifetimeMinutes = 30;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder:coder]))
		return nil;
	_deadPeerDetectionRate = [coder decodeIntegerForKey:@"deadPeerDetectionRate"];
	_serverCertificateIssuerCommonName = [[coder decodeObjectOfClass:[NSString class] forKey:@"serverCertificateIssuerCommonName"] copy];
	_serverCertificateCommonName = [[coder decodeObjectOfClass:[NSString class] forKey:@"serverCertificateCommonName"] copy];
	_certificateType = [coder decodeIntegerForKey:@"certificateType"];
	_useConfigurationAttributeInternalIPSubnet = [coder decodeBoolForKey:@"useConfigurationAttributeInternalIPSubnet"];
	_IKESecurityAssociationParameters = [coder decodeObjectOfClass:[NEVPNIKEv2SecurityAssociationParameters class] forKey:@"IKESecurityAssociationParameters"]
		?: [[NEVPNIKEv2SecurityAssociationParameters alloc] init];
	_childSecurityAssociationParameters = [coder decodeObjectOfClass:[NEVPNIKEv2SecurityAssociationParameters class] forKey:@"childSecurityAssociationParameters"];
	if (!_childSecurityAssociationParameters) {
		_childSecurityAssociationParameters = [[NEVPNIKEv2SecurityAssociationParameters alloc] init];
		_childSecurityAssociationParameters.lifetimeMinutes = 30;
	}
	_disableMOBIKE = [coder decodeBoolForKey:@"disableMOBIKE"];
	_disableRedirect = [coder decodeBoolForKey:@"disableRedirect"];
	_enablePFS = [coder decodeBoolForKey:@"enablePFS"];
	_enableRevocationCheck = [coder decodeBoolForKey:@"enableRevocationCheck"];
	_strictRevocationCheck = [coder decodeBoolForKey:@"strictRevocationCheck"];
	_enableFallback = [coder decodeBoolForKey:@"enableFallback"];
	_mtu = (NSUInteger)[coder decodeIntegerForKey:@"mtu"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeInteger:_deadPeerDetectionRate forKey:@"deadPeerDetectionRate"];
	[coder encodeObject:_serverCertificateIssuerCommonName forKey:@"serverCertificateIssuerCommonName"];
	[coder encodeObject:_serverCertificateCommonName forKey:@"serverCertificateCommonName"];
	[coder encodeInteger:_certificateType forKey:@"certificateType"];
	[coder encodeBool:_useConfigurationAttributeInternalIPSubnet forKey:@"useConfigurationAttributeInternalIPSubnet"];
	[coder encodeObject:_IKESecurityAssociationParameters forKey:@"IKESecurityAssociationParameters"];
	[coder encodeObject:_childSecurityAssociationParameters forKey:@"childSecurityAssociationParameters"];
	[coder encodeBool:_disableMOBIKE forKey:@"disableMOBIKE"];
	[coder encodeBool:_disableRedirect forKey:@"disableRedirect"];
	[coder encodeBool:_enablePFS forKey:@"enablePFS"];
	[coder encodeBool:_enableRevocationCheck forKey:@"enableRevocationCheck"];
	[coder encodeBool:_strictRevocationCheck forKey:@"strictRevocationCheck"];
	[coder encodeBool:_enableFallback forKey:@"enableFallback"];
	[coder encodeInteger:(NSInteger)_mtu forKey:@"mtu"];
}

- (id)copyWithZone:(NSZone *)zone
{
	NEVPNProtocolIKEv2 *copy = [super copyWithZone:zone];
	copy.deadPeerDetectionRate = _deadPeerDetectionRate;
	copy.serverCertificateIssuerCommonName = _serverCertificateIssuerCommonName;
	copy.serverCertificateCommonName = _serverCertificateCommonName;
	copy.certificateType = _certificateType;
	copy.useConfigurationAttributeInternalIPSubnet = _useConfigurationAttributeInternalIPSubnet;
	copy->_IKESecurityAssociationParameters = [_IKESecurityAssociationParameters copyWithZone:zone];
	copy->_childSecurityAssociationParameters = [_childSecurityAssociationParameters copyWithZone:zone];
	copy.disableMOBIKE = _disableMOBIKE;
	copy.disableRedirect = _disableRedirect;
	copy.enablePFS = _enablePFS;
	copy.enableRevocationCheck = _enableRevocationCheck;
	copy.strictRevocationCheck = _strictRevocationCheck;
	copy.enableFallback = _enableFallback;
	copy.mtu = _mtu;
	return copy;
}

@end

@interface NEVPNConnection ()
- (instancetype)_initWithManager:(NEVPNManager *)manager;
- (void)_setStatus:(NEVPNStatus)status;
@end

@implementation NEVPNConnection {
	NEVPNStatus _status;
}

- (instancetype)_initWithManager:(NEVPNManager *)manager
{
	if (!(self = [super init]))
		return nil;
	_manager = manager;
	_status = NEVPNStatusInvalid;
	return self;
}

- (NEVPNStatus)status
{
	@synchronized(self) {
		return _status;
	}
}

- (void)_setStatus:(NEVPNStatus)status
{
	BOOL changed = NO;
	@synchronized(self) {
		if (_status != status) {
			_status = status;
			changed = YES;
		}
	}
	if (changed)
		[[NSNotificationCenter defaultCenter] postNotificationName:NEVPNStatusDidChangeNotification object:self];
}

- (BOOL)startVPNTunnelAndReturnError:(NSError * _Nullable * _Nullable)error
{
	return [self startVPNTunnelWithOptions:nil andReturnError:error];
}

- (BOOL)startVPNTunnelWithOptions:(NSDictionary<NSString *, NSObject *> *)options
                   andReturnError:(NSError * _Nullable * _Nullable)error
{
	(void)options;
	NEVPNManager *mgr = _manager;
	NEVPNError code = NEVPNErrorConnectionFailed;
	if (!mgr || !mgr.protocolConfiguration || self.status == NEVPNStatusInvalid)
		code = NEVPNErrorConfigurationInvalid;
	else if (!mgr.isEnabled)
		code = NEVPNErrorConfigurationDisabled;
	if (error)
		*error = [NSError errorWithDomain:NEVPNErrorDomain code:code userInfo:nil];
	return NO;
}

- (void)stopVPNTunnel
{
}

@end

@implementation NEVPNManager {
	dispatch_queue_t _queue;
	BOOL _enabled;
	BOOL _onDemandEnabled;
	NSString *_localizedDescription;
	NEVPNProtocol *_protocolConfiguration;
	NSArray<NEOnDemandRule *> *_onDemandRules;
	BOOL _hasSaved;
	BOOL _savedEnabled;
	BOOL _savedOnDemandEnabled;
	NSString *_savedDescription;
	NEVPNProtocol *_savedProtocol;
	NSArray<NEOnDemandRule *> *_savedOnDemandRules;
}

+ (NEVPNManager *)sharedManager
{
	static NEVPNManager *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[NEVPNManager alloc] _initShared];
	});
	return shared;
}

- (instancetype)_initShared
{
	if (!(self = [super init]))
		return nil;
	_queue = dispatch_queue_create("org.darlinghq.NetworkExtension.NEVPNManager", DISPATCH_QUEUE_SERIAL);
	// macOS 26 [NEVPNManager sharedManager].isEnabled defaults to YES before preferences are saved.
	_enabled = YES;
	_connection = [[NEVPNConnection alloc] _initWithManager:self];
	return self;
}

- (BOOL)isEnabled { @synchronized(self) { return _enabled; } }
- (void)setEnabled:(BOOL)enabled { @synchronized(self) { _enabled = enabled; } }

- (BOOL)isOnDemandEnabled { @synchronized(self) { return _onDemandEnabled; } }
- (void)setOnDemandEnabled:(BOOL)onDemandEnabled { @synchronized(self) { _onDemandEnabled = onDemandEnabled; } }

- (NSString *)localizedDescription { @synchronized(self) { return _localizedDescription; } }
- (void)setLocalizedDescription:(NSString *)localizedDescription { @synchronized(self) { _localizedDescription = [localizedDescription copy]; } }

- (NEVPNProtocol *)protocolConfiguration { @synchronized(self) { return _protocolConfiguration; } }
- (void)setProtocolConfiguration:(NEVPNProtocol *)protocolConfiguration { @synchronized(self) { _protocolConfiguration = protocolConfiguration; } }

- (NSArray<NEOnDemandRule *> *)onDemandRules { @synchronized(self) { return _onDemandRules; } }
- (void)setOnDemandRules:(NSArray<NEOnDemandRule *> *)onDemandRules { @synchronized(self) { _onDemandRules = [onDemandRules copy]; } }

- (NEVPNProtocol *)protocol
{
	return self.protocolConfiguration;
}

- (void)setProtocol:(NEVPNProtocol *)protocol
{
	self.protocolConfiguration = protocol;
}

- (void)loadFromPreferencesWithCompletionHandler:(void (^)(NSError * _Nullable))completionHandler
{
	dispatch_async(_queue, ^{
		@synchronized(self) {
			if (self->_hasSaved) {
				self->_enabled = self->_savedEnabled;
				self->_onDemandEnabled = self->_savedOnDemandEnabled;
				self->_localizedDescription = [self->_savedDescription copy];
				self->_protocolConfiguration = [self->_savedProtocol copy];
				self->_onDemandRules = self->_savedOnDemandRules
					? [[NSArray alloc] initWithArray:self->_savedOnDemandRules copyItems:YES]
					: nil;
			}
		}
		if (completionHandler) {
			dispatch_async(dispatch_get_main_queue(), ^{
				completionHandler(nil);
			});
		}
	});
}

- (void)saveToPreferencesWithCompletionHandler:(void (^)(NSError * _Nullable))completionHandler
{
	BOOL enabled;
	BOOL onDemandEnabled;
	NSString *desc;
	NEVPNProtocol *proto;
	NSArray<NEOnDemandRule *> *rules;
	@synchronized(self) {
		enabled = _enabled;
		onDemandEnabled = _onDemandEnabled;
		desc = [_localizedDescription copy];
		proto = [_protocolConfiguration copy];
		rules = _onDemandRules
			? [[NSArray alloc] initWithArray:_onDemandRules copyItems:YES]
			: nil;
	}
	dispatch_async(_queue, ^{
		if (!proto) {
			if (completionHandler) {
				NSError *err = [NSError errorWithDomain:NEVPNErrorDomain code:NEVPNErrorConfigurationInvalid userInfo:nil];
				dispatch_async(dispatch_get_main_queue(), ^{
					completionHandler(err);
				});
			}
			return;
		}
		@synchronized(self) {
			self->_hasSaved = YES;
			self->_savedEnabled = enabled;
			self->_savedOnDemandEnabled = onDemandEnabled;
			self->_savedDescription = desc;
			self->_savedProtocol = proto;
			self->_savedOnDemandRules = rules;
		}
		dispatch_async(dispatch_get_main_queue(), ^{
			[self->_connection _setStatus:NEVPNStatusDisconnected];
			[[NSNotificationCenter defaultCenter] postNotificationName:NEVPNConfigurationChangeNotification object:self];
			if (completionHandler)
				completionHandler(nil);
		});
	});
}

- (void)removeFromPreferencesWithCompletionHandler:(void (^)(NSError * _Nullable))completionHandler
{
	dispatch_async(_queue, ^{
		@synchronized(self) {
			self->_hasSaved = NO;
			self->_savedEnabled = YES;
			self->_savedOnDemandEnabled = NO;
			self->_savedDescription = nil;
			self->_savedProtocol = nil;
			self->_savedOnDemandRules = nil;
			self->_enabled = YES;
			self->_onDemandEnabled = NO;
			self->_localizedDescription = nil;
			self->_protocolConfiguration = nil;
			self->_onDemandRules = nil;
		}
		dispatch_async(dispatch_get_main_queue(), ^{
			[self->_connection _setStatus:NEVPNStatusInvalid];
			[[NSNotificationCenter defaultCenter] postNotificationName:NEVPNConfigurationChangeNotification object:self];
			if (completionHandler)
				completionHandler(nil);
		});
	});
}

@end
