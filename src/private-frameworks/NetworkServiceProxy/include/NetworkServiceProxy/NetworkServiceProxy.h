/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NETWORKSERVICEPROXY_H
#define NETWORKSERVICEPROXY_H

#import <Foundation/Foundation.h>
#import <ProtocolBuffer/PBCodable.h>
#import <ProtocolBuffer/PBRequest.h>

#ifndef NETWORKSERVICEPROXY_EXPORT
#define NETWORKSERVICEPROXY_EXPORT __attribute__((visibility("default")))
#endif

NETWORKSERVICEPROXY_EXPORT extern NSString * const kPrivacyProxyServiceStatusDetailsRegionIDKey;

/* GUESS: signatures unknown. */
NETWORKSERVICEPROXY_EXPORT void *NPGetInternalQueue(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyAuthenticationInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyAuxiliaryAuthInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyBAAValidationReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyConfigurationRawConfig(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyConfigurationReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyCostReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyEdgeProbeConfigReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyErrorResponseReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyGetQuotaRequestReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyGetQuotaResponseReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyObliviousHTTPConfigReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyObliviousTargetInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyPolicyReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyPolicyTierMapReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyProxiedContentMapReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyProxyInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyProxyPathWeightReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyQuotaInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyQuotaReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyQuotaServiceReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyQuotaServiceRequestReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyQuotaServiceResponseReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyResolverInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxySignedConfigurationReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxySuccessResponseReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenActivationQueryReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenActivationResponseReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenAttesterReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenInfoReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenIssuerReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTokenKeyReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTransparencyOHTTPEntryReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NSPPrivacyProxyTransparencyTokenEntryReadFrom(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxyEnableForSessionTask(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxyEnableInParameters(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxyGetStatus(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxyIsEnabled(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetCurrentConfiguration(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetCurrentLocation(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetFallbackTimeout(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetRemoteAddressMapForSessionTask(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetRemoteEndpointsForSessionTask(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetServiceNameForConnection(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetServiceNameForTask(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxySetServiceNameInParameters(void);
NETWORKSERVICEPROXY_EXPORT void *NetworkServiceProxyStart(void);
NETWORKSERVICEPROXY_EXPORT void *copyOSBuildString(void);
NETWORKSERVICEPROXY_EXPORT void *copyOSNameString(void);
NETWORKSERVICEPROXY_EXPORT void *copyOSVersionString(void);
NETWORKSERVICEPROXY_EXPORT void *copyProductTypeString(void);
NETWORKSERVICEPROXY_EXPORT void *copySystemVersionDictionary(void);
NETWORKSERVICEPROXY_EXPORT void *create_timestamps(void);
NETWORKSERVICEPROXY_EXPORT void *deviceClassIsHomepod(void);
NETWORKSERVICEPROXY_EXPORT void *enable_timestamps(void);
NETWORKSERVICEPROXY_EXPORT void *geohashToLatitudeLongitude(void);
NETWORKSERVICEPROXY_EXPORT void *getServerConnection(void);
NETWORKSERVICEPROXY_EXPORT void *get_interval_for_mach_times(void);
NETWORKSERVICEPROXY_EXPORT void *get_nsarray_from_xpc_object(void);
NETWORKSERVICEPROXY_EXPORT void *get_nsdata_from_xpc_object(void);
NETWORKSERVICEPROXY_EXPORT void *get_nsdictionary_from_xpc_object(void);
NETWORKSERVICEPROXY_EXPORT void *latitudeLongitudeToGeohash(void);
NETWORKSERVICEPROXY_EXPORT void *myIsEqual(void);
NETWORKSERVICEPROXY_EXPORT void *nplog_large_obj(void);
NETWORKSERVICEPROXY_EXPORT void *nplog_obj(void);
NETWORKSERVICEPROXY_EXPORT void *nsp_print_backtrace(void);

/* Data by the Rung 4 probe. GUESS: type and value. */
NETWORKSERVICEPROXY_EXPORT extern const void *g_recordTimestamps;

/* GUESS: type and value of the version symbols; placeholders matching this stub's version 1.0.0. */
NETWORKSERVICEPROXY_EXPORT extern const double NetworkServiceProxyVersionNumber;
NETWORKSERVICEPROXY_EXPORT extern const unsigned char NetworkServiceProxyVersionString[];

NETWORKSERVICEPROXY_EXPORT @interface MPTCPConverterProxyClient : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NPUtilities : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPConfiguration : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPConfigurationSignatureInfo : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPConnectionInfo : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPControlConnection : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivateAccessTokenChallenge : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivateAccessTokenClientState : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivateAccessTokenFetcher : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivateAccessTokenRequest : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivateAccessTokenResponse : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPServerClient : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSURLSessionDelegate : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyAppStatus : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyClient : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyInfo : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyNetworkStatus : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyServiceStatus : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyServiceStatusTime : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface PrivacyProxyTokenInfo : NSObject @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyAuthenticationInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyAuxiliaryAuthInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyBAAValidation : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyConfiguration : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyCost : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyEdgeProbeConfig : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyErrorResponse : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyGetQuotaRequest : PBRequest @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyGetQuotaResponse : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyObliviousHTTPConfig : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyObliviousTargetInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyPolicy : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyPolicyTierMap : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyProxiedContentMap : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyProxyInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyProxyPathWeight : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyQuota : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyQuotaInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyQuotaService : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyQuotaServiceRequest : PBRequest @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyQuotaServiceResponse : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyResolverInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxySignedConfiguration : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxySuccessResponse : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenActivationQuery : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenActivationResponse : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenAttester : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenInfo : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenIssuer : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTokenKey : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTransparencyOHTTPEntry : PBCodable @end
NETWORKSERVICEPROXY_EXPORT @interface NSPPrivacyProxyTransparencyTokenEntry : PBCodable @end

#endif
