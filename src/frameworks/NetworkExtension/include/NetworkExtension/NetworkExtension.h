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

// Wi-Fi hotspot configuration and personal VPN configuration APIs.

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

FOUNDATION_EXPORT NSErrorDomain const NEVPNErrorDomain;
FOUNDATION_EXPORT NSNotificationName const NEVPNStatusDidChangeNotification;
FOUNDATION_EXPORT NSNotificationName const NEVPNConfigurationChangeNotification;

typedef NS_ERROR_ENUM(NEVPNErrorDomain, NEVPNError) {
	NEVPNErrorConfigurationInvalid = 1,
	NEVPNErrorConfigurationDisabled = 2,
	NEVPNErrorConnectionFailed = 3,
	NEVPNErrorConfigurationStale = 4,
	NEVPNErrorConfigurationReadWriteFailed = 5,
	NEVPNErrorConfigurationUnknown = 6,
};

typedef NS_ENUM(NSInteger, NEVPNStatus) {
	NEVPNStatusInvalid = 0,
	NEVPNStatusDisconnected = 1,
	NEVPNStatusConnecting = 2,
	NEVPNStatusConnected = 3,
	NEVPNStatusReasserting = 4,
	NEVPNStatusDisconnecting = 5,
};

typedef NS_ENUM(NSInteger, NEVPNIKEAuthenticationMethod) {
	NEVPNIKEAuthenticationMethodNone = 0,
	NEVPNIKEAuthenticationMethodCertificate = 1,
	NEVPNIKEAuthenticationMethodSharedSecret = 2,
};

typedef NS_ENUM(NSInteger, NEOnDemandRuleAction) {
	NEOnDemandRuleActionConnect = 1,
	NEOnDemandRuleActionDisconnect = 2,
	NEOnDemandRuleActionEvaluateConnection = 3,
	NEOnDemandRuleActionIgnore = 4,
};

typedef NS_ENUM(NSInteger, NEOnDemandRuleInterfaceType) {
	NEOnDemandRuleInterfaceTypeAny = 0,
	NEOnDemandRuleInterfaceTypeEthernet = 1,
	NEOnDemandRuleInterfaceTypeWiFi = 2,
};

typedef NS_ENUM(NSInteger, NEVPNIKEv2EncryptionAlgorithm) {
	NEVPNIKEv2EncryptionAlgorithmDES = 1,
	NEVPNIKEv2EncryptionAlgorithm3DES = 2,
	NEVPNIKEv2EncryptionAlgorithmAES128 = 3,
	NEVPNIKEv2EncryptionAlgorithmAES256 = 4,
	NEVPNIKEv2EncryptionAlgorithmAES128GCM = 5,
	NEVPNIKEv2EncryptionAlgorithmAES256GCM = 6,
	NEVPNIKEv2EncryptionAlgorithmChaCha20Poly1305 = 7,
};

typedef NS_ENUM(NSInteger, NEVPNIKEv2IntegrityAlgorithm) {
	NEVPNIKEv2IntegrityAlgorithmSHA96 = 1,
	NEVPNIKEv2IntegrityAlgorithmSHA160 = 2,
	NEVPNIKEv2IntegrityAlgorithmSHA256 = 3,
	NEVPNIKEv2IntegrityAlgorithmSHA384 = 4,
	NEVPNIKEv2IntegrityAlgorithmSHA512 = 5,
};

typedef NS_ENUM(NSInteger, NEVPNIKEv2DiffieHellmanGroup) {
	NEVPNIKEv2DiffieHellmanGroupInvalid = 0,
	NEVPNIKEv2DiffieHellmanGroup1 = 1,
	NEVPNIKEv2DiffieHellmanGroup2 = 2,
	NEVPNIKEv2DiffieHellmanGroup5 = 5,
	NEVPNIKEv2DiffieHellmanGroup14 = 14,
	NEVPNIKEv2DiffieHellmanGroup15 = 15,
	NEVPNIKEv2DiffieHellmanGroup16 = 16,
	NEVPNIKEv2DiffieHellmanGroup17 = 17,
	NEVPNIKEv2DiffieHellmanGroup18 = 18,
	NEVPNIKEv2DiffieHellmanGroup19 = 19,
	NEVPNIKEv2DiffieHellmanGroup20 = 20,
	NEVPNIKEv2DiffieHellmanGroup21 = 21,
};

typedef NS_ENUM(NSInteger, NEVPNIKEv2CertificateType) {
	NEVPNIKEv2CertificateTypeRSA = 1,
	NEVPNIKEv2CertificateTypeECDSA256 = 2,
	NEVPNIKEv2CertificateTypeECDSA384 = 3,
	NEVPNIKEv2CertificateTypeECDSA521 = 4,
	NEVPNIKEv2CertificateTypeEd25519 = 5,
};

typedef NS_ENUM(NSInteger, NEVPNIKEv2DeadPeerDetectionRate) {
	NEVPNIKEv2DeadPeerDetectionRateNone = 0,
	NEVPNIKEv2DeadPeerDetectionRateLow = 1,
	NEVPNIKEv2DeadPeerDetectionRateMedium = 2,
	NEVPNIKEv2DeadPeerDetectionRateHigh = 3,
};

@interface NEProxyServer : NSObject <NSSecureCoding, NSCopying>
- (instancetype)initWithAddress:(NSString *)address port:(NSInteger)port;
@property (readonly) NSString *address;
@property (readonly) NSInteger port;
@property BOOL authenticationRequired;
@property (copy, nullable) NSString *username;
@property (copy, nullable) NSString *password;
@end

@interface NEProxySettings : NSObject <NSSecureCoding, NSCopying>
@property BOOL autoProxyConfigurationEnabled;
@property (copy, nullable) NSURL *proxyAutoConfigurationURL;
@property (copy, nullable) NSString *proxyAutoConfigurationJavaScript;
@property BOOL HTTPEnabled;
@property (copy, nullable) NEProxyServer *HTTPServer;
@property BOOL HTTPSEnabled;
@property (copy, nullable) NEProxyServer *HTTPSServer;
@property BOOL excludeSimpleHostnames;
@property (copy, nullable) NSArray<NSString *> *exceptionList;
@property (copy, nullable) NSArray<NSString *> *matchDomains;
@end

@interface NEOnDemandRule : NSObject <NSSecureCoding, NSCopying>
@property (readonly) NEOnDemandRuleAction action;
@property (copy, nullable) NSArray<NSString *> *DNSSearchDomainMatch;
@property (copy, nullable) NSArray<NSString *> *DNSServerAddressMatch;
@property NEOnDemandRuleInterfaceType interfaceTypeMatch;
@property (copy, nullable) NSArray<NSString *> *SSIDMatch;
@property (copy, nullable) NSURL *probeURL;
@end

@interface NEOnDemandRuleConnect : NEOnDemandRule
@end

@interface NEOnDemandRuleDisconnect : NEOnDemandRule
@end

@interface NEOnDemandRuleIgnore : NEOnDemandRule
@end

@interface NEOnDemandRuleEvaluateConnection : NEOnDemandRule
@property (copy, nullable) NSArray *connectionRules;
@end

@interface NEVPNProtocol : NSObject <NSCopying, NSSecureCoding>
@property (copy, nullable) NSString *serverAddress;
@property (copy, nullable) NSString *username;
@property (copy, nullable) NSData *passwordReference;
@property (copy, nullable) NSData *identityReference;
@property (copy, nullable) NSData *identityData;
@property (copy, nullable) NSString *identityDataPassword;
@property BOOL disconnectOnSleep;
@property (copy, nullable) NEProxySettings *proxySettings;
@property BOOL includeAllNetworks;
@property BOOL excludeLocalNetworks;
@property BOOL excludeCellularServices;
@property BOOL excludeAPNs;
@property BOOL enforceRoutes;
@end

@interface NEVPNProtocolIPSec : NEVPNProtocol
@property NEVPNIKEAuthenticationMethod authenticationMethod;
@property BOOL useExtendedAuthentication;
@property (copy, nullable) NSData *sharedSecretReference;
@property (copy, nullable) NSString *localIdentifier;
@property (copy, nullable) NSString *remoteIdentifier;
@end

@interface NEVPNIKEv2SecurityAssociationParameters : NSObject <NSSecureCoding, NSCopying>
@property NEVPNIKEv2EncryptionAlgorithm encryptionAlgorithm;
@property NEVPNIKEv2IntegrityAlgorithm integrityAlgorithm;
@property NEVPNIKEv2DiffieHellmanGroup diffieHellmanGroup;
@property int32_t lifetimeMinutes;
@end

@interface NEVPNProtocolIKEv2 : NEVPNProtocolIPSec
@property NEVPNIKEv2DeadPeerDetectionRate deadPeerDetectionRate;
@property (copy, nullable) NSString *serverCertificateIssuerCommonName;
@property (copy, nullable) NSString *serverCertificateCommonName;
@property NEVPNIKEv2CertificateType certificateType;
@property BOOL useConfigurationAttributeInternalIPSubnet;
@property (readonly) NEVPNIKEv2SecurityAssociationParameters *IKESecurityAssociationParameters;
@property (readonly) NEVPNIKEv2SecurityAssociationParameters *childSecurityAssociationParameters;
@property BOOL disableMOBIKE;
@property BOOL disableRedirect;
@property BOOL enablePFS;
@property BOOL enableRevocationCheck;
@property BOOL strictRevocationCheck;
@property BOOL enableFallback;
@property NSUInteger mtu;
@end

@class NEVPNManager;

@interface NEVPNConnection : NSObject
@property (readonly) NEVPNStatus status;
@property (readonly, nullable) NSDate *connectedDate;
@property (readonly, weak) NEVPNManager *manager;
- (BOOL)startVPNTunnelAndReturnError:(NSError * _Nullable * _Nullable)error;
- (BOOL)startVPNTunnelWithOptions:(nullable NSDictionary<NSString *, NSObject *> *)options
                   andReturnError:(NSError * _Nullable * _Nullable)error;
- (void)stopVPNTunnel;
@end

@interface NEVPNManager : NSObject
+ (NEVPNManager *)sharedManager;
- (void)loadFromPreferencesWithCompletionHandler:(void (^)(NSError * _Nullable error))completionHandler;
- (void)removeFromPreferencesWithCompletionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
- (void)saveToPreferencesWithCompletionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
@property (copy, nullable) NSArray<NEOnDemandRule *> *onDemandRules;
@property (getter=isOnDemandEnabled) BOOL onDemandEnabled;
@property (copy, nullable) NSString *localizedDescription;
@property (strong, nullable) NEVPNProtocol *protocol;
@property (strong, nullable) NEVPNProtocol *protocolConfiguration;
@property (readonly) NEVPNConnection *connection;
@property (getter=isEnabled) BOOL enabled;
@end

NS_ASSUME_NONNULL_END

#endif
