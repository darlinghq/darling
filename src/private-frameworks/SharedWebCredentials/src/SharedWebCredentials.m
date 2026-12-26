/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWebCredentials/SharedWebCredentials.h>
#include <stddef.h>

#define SWC_EXPORT __attribute__((visibility("default")))

/* String constants (Rung 4 black-box guest probe) */
SWC_EXPORT NSString *const _SWCErrorDomain = @"SWCErrorDomain";
SWC_EXPORT NSString *const _SWCServiceSettingsDidChangeNotification = @"com.apple.swc.serviceSettingsDidChangeNotification";
SWC_EXPORT NSString *const _SWCServiceTypeActivityContinuation = @"activitycontinuation";
SWC_EXPORT NSString *const _SWCServiceTypeAppClips = @"appclips";
SWC_EXPORT NSString *const _SWCServiceTypeAppLinks = @"applinks";
SWC_EXPORT NSString *const _SWCServiceTypeAuthServices = @"authsrv";
SWC_EXPORT NSString *const _SWCServiceTypeMessageFiltering = @"messagefilter";
SWC_EXPORT NSString *const _SWCServiceTypeSpamReporting = @"classificationreport";
SWC_EXPORT NSString *const _SWCServiceTypeWebCredentials = @"webcredentials";
SWC_EXPORT NSString *const _SWCXPCServiceName = @"com.apple.SharedWebCredentials";

/* TAGGED_OR_NON_OBJC symbol (kind/value UNKNOWN; conservative GUESS NULL) */
SWC_EXPORT const void *const _SWCServiceTypeMaximumDetailsCount = NULL;

/* C functions (all signatures/semantics UNKNOWN; conservative GUESS stubs) */
SWC_EXPORT int _SWCCanAuditTokenConnect(void) { return 0; }
SWC_EXPORT void *_SWCDiagnosticStorage(void) { return NULL; }
SWC_EXPORT void *_SWCEnabledConfigurationGetFromDetails(void) { return NULL; }
SWC_EXPORT void _SWCFieldsEncodeWithCoder(void) {}
SWC_EXPORT void _SWCFieldsLogDebugDescription(void) {}
SWC_EXPORT void *_SWCFieldsMakeWithCoder(void) { return NULL; }
SWC_EXPORT int _SWCFileIsTTY(void) { return 0; }
SWC_EXPORT void _SWCForceTTY(void) {}
SWC_EXPORT void *_SWCGetAuditTokenForSelf(void) { return NULL; }
SWC_EXPORT void *_SWCGetBundle(void) { return NULL; }
SWC_EXPORT void *_SWCGetServerConnection(void) { return NULL; }
SWC_EXPORT void *_SWCGetServerInterface(void) { return NULL; }
SWC_EXPORT int _SWCIsAuditTokenEntitled(void) { return 0; }
SWC_EXPORT void _SWCLogHeader(void) {}
SWC_EXPORT void _SWCLogLine(void) {}
SWC_EXPORT void _SWCLogObject(void) {}
SWC_EXPORT void _SWCLogSeparator(void) {}
SWC_EXPORT void *_SWCLogSubsystem(void) { return NULL; }
SWC_EXPORT void _SWCLogValueForKey(void) {}
SWC_EXPORT int _SWCServerIsUsingTestListener(void) { return 0; }
SWC_EXPORT void *_SWCServiceApprovalStateGetDebugDescription(void) { return NULL; }
SWC_EXPORT void *_SWCServiceTypeCanonicalize(void) { return NULL; }
SWC_EXPORT int _SWCServiceTypeIsWhitelisted(void) { return 0; }
SWC_EXPORT int _SWCServiceTypeIsWhitelistedForAppClips(void) { return 0; }
SWC_EXPORT void _SWCSetServerListenerForTests(void) {}

/*
 * Objective-C classes (14 classes). On LP64, opaque _swc_pad ivars live in the
 * implementation block so compiler-generated _OBJC_IVAR_ symbols stay private
 * external and are not exported by the framework.
 */
#if defined(__LP64__)
#define SWC_PAD_CLASS(name, pad_bytes) \
	@implementation name { uint8_t _swc_pad[pad_bytes]; } @end
#else
#define SWC_PAD_CLASS(name, pad_bytes) \
	@implementation name @end
#endif

SWC_PAD_CLASS(_SWCApplicationIdentifier, 24)
SWC_PAD_CLASS(_SWCChatterboxResolver, 32)
SWC_PAD_CLASS(_SWCDomain, 24)
SWC_PAD_CLASS(_SWCGeneration, 16)
SWC_PAD_CLASS(_SWCPattern, 16)
@implementation _SWCPatternList @end
SWC_PAD_CLASS(_SWCPatternMatchingEngine, 16)
SWC_PAD_CLASS(_SWCPatternMatchingResult, 16)
@implementation _SWCPrefs @end
SWC_PAD_CLASS(_SWCServiceDetails, 16)
SWC_PAD_CLASS(_SWCServiceSettings, 32)
SWC_PAD_CLASS(_SWCServiceSpecifier, 24)
@implementation _SWCSubstitutionVariableList @end
SWC_PAD_CLASS(_SWCTrackingDomainInfo, 16)
