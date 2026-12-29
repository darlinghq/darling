/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef STSXPCHELPERCLIENT_H
#define STSXPCHELPERCLIENT_H

#import <Foundation/Foundation.h>

#ifndef STSXPCHELPERCLIENT_EXPORT
#define STSXPCHELPERCLIENT_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* GUESS: Rung 4 probe reports CONST bindings without distinguishing NSString * const from CFStringRef. */
extern STSXPCHELPERCLIENT_EXPORT NSString * const NFCD_XPCHELPER_ERROR_DOMAIN;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyAppletIdentifier;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyEndpointData;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeyProtocolVersion;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STSUAStepupEventKeySharedSecretData;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_BT_SUBDOMAIN;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_DOMAIN;
extern STSXPCHELPERCLIENT_EXPORT NSString * const STS_XCPHELPER_ERROR_WIFI_SUBDOMAIN;

/* GUESS: real symbol kind (function vs data), signature, and contents unknown;
 * minimal C stubs returning NULL with zero logging or side effects. */
extern STSXPCHELPERCLIENT_EXPORT void *STSBluetoothErrorDescriptions(void);
extern STSXPCHELPERCLIENT_EXPORT void *STSWifiErrorDescriptions(void);
extern STSXPCHELPERCLIENT_EXPORT void *STSXPCHelperErrorDescriptions(void);

#ifdef __cplusplus
}
#endif

STSXPCHELPERCLIENT_EXPORT
@interface STSCHAlternativeCarrier : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHBluetoothAlternativeCarrier : STSCHAlternativeCarrier
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHNdefRecordBundle : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHNfcAlternativeCarrier : STSCHAlternativeCarrier
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHWiFiAwareAlternativeCarrier : STSCHAlternativeCarrier
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHWiFiAwareDiscoveryChannelInfo : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSCHWiFiAwareSecurityInfo : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSConnectionHandover : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSDiffieHellmanParameter : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSHelperLibrary : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSNDEFRecord : NSObject
@end

STSXPCHELPERCLIENT_EXPORT
@interface STSRemoteTransceiverProxy : NSObject
@end

#endif
