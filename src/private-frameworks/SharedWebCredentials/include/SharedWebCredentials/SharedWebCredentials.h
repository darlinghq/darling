/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _SHAREDWEBCREDENTIALS_H_
#define _SHAREDWEBCREDENTIALS_H_

#import <Foundation/Foundation.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* String constants (Rung 2/4 black-box guest probe; double __SWC* in Mach-O) */
extern NSString *const _SWCErrorDomain;
extern NSString *const _SWCServiceSettingsDidChangeNotification;
extern NSString *const _SWCServiceTypeActivityContinuation;
extern NSString *const _SWCServiceTypeAppClips;
extern NSString *const _SWCServiceTypeAppLinks;
extern NSString *const _SWCServiceTypeAuthServices;
extern NSString *const _SWCServiceTypeMessageFiltering;
extern NSString *const _SWCServiceTypeSpamReporting;
extern NSString *const _SWCServiceTypeWebCredentials;
extern NSString *const _SWCXPCServiceName;

/* TAGGED_OR_NON_OBJC symbol (kind/value UNKNOWN; conservative GUESS NULL) */
extern const void *const _SWCServiceTypeMaximumDetailsCount;

/* C functions (all signatures/semantics UNKNOWN; conservative GUESS stubs) */
int _SWCCanAuditTokenConnect(void);
void *_SWCDiagnosticStorage(void);
void *_SWCEnabledConfigurationGetFromDetails(void);
void _SWCFieldsEncodeWithCoder(void);
void _SWCFieldsLogDebugDescription(void);
void *_SWCFieldsMakeWithCoder(void);
int _SWCFileIsTTY(void);
void _SWCForceTTY(void);
void *_SWCGetAuditTokenForSelf(void);
void *_SWCGetBundle(void);
void *_SWCGetServerConnection(void);
void *_SWCGetServerInterface(void);
int _SWCIsAuditTokenEntitled(void);
void _SWCLogHeader(void);
void _SWCLogLine(void);
void _SWCLogObject(void);
void _SWCLogSeparator(void);
void *_SWCLogSubsystem(void);
void _SWCLogValueForKey(void);
int _SWCServerIsUsingTestListener(void);
void *_SWCServiceApprovalStateGetDebugDescription(void);
void *_SWCServiceTypeCanonicalize(void);
int _SWCServiceTypeIsWhitelisted(void);
int _SWCServiceTypeIsWhitelistedForAppClips(void);
void _SWCSetServerListenerForTests(void);

#ifdef __cplusplus
}
#endif

/*
 * Objective-C classes (14 classes; super=NSObject and LP64 instanceSize values
 * from Rung 4 black-box guest probe). On ILP32 (i386), fragile ObjC 1.0 ABI
 * requires ivars in the interface; i386 instanceSize is UNKNOWN.
 */
#define SWC_CLASS_EXPORT __attribute__((visibility("default")))

#if !defined(__LP64__)
#define SWC_DECL_PAD_CLASS(name, pad_bytes) \
	SWC_CLASS_EXPORT @interface name : NSObject { @private uint8_t _swc_pad[pad_bytes]; } @end
#else
#define SWC_DECL_PAD_CLASS(name, pad_bytes) \
	SWC_CLASS_EXPORT @interface name : NSObject @end
#endif

SWC_DECL_PAD_CLASS(_SWCApplicationIdentifier, 24)
SWC_DECL_PAD_CLASS(_SWCChatterboxResolver, 32)
SWC_DECL_PAD_CLASS(_SWCDomain, 24)
SWC_DECL_PAD_CLASS(_SWCGeneration, 16)
SWC_DECL_PAD_CLASS(_SWCPattern, 16)
SWC_CLASS_EXPORT @interface _SWCPatternList : NSObject @end
SWC_DECL_PAD_CLASS(_SWCPatternMatchingEngine, 16)
SWC_DECL_PAD_CLASS(_SWCPatternMatchingResult, 16)
SWC_CLASS_EXPORT @interface _SWCPrefs : NSObject @end
SWC_DECL_PAD_CLASS(_SWCServiceDetails, 16)
SWC_DECL_PAD_CLASS(_SWCServiceSettings, 32)
SWC_DECL_PAD_CLASS(_SWCServiceSpecifier, 24)
SWC_CLASS_EXPORT @interface _SWCSubstitutionVariableList : NSObject @end
SWC_DECL_PAD_CLASS(_SWCTrackingDomainInfo, 16)

#undef SWC_DECL_PAD_CLASS
#undef SWC_CLASS_EXPORT

#endif /* _SHAREDWEBCREDENTIALS_H_ */
