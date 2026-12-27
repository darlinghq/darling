// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface AMFIConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AMFIConnection)
@interface AMFIError : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AMFIError)
@interface AMFIFMKLog : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AMFIFMKLog)
@interface AMFIPathValidator_ios : NSObject {
	id _areEntitlementsValidated;
	id _bootargs;
	id _cdhash;
	id _error;
	id _flags;
	id _isValid;
	id _offset;
	id _profileAuxSig;
	id _profileData;
	id _profileID;
	id _signerType;
	id _url;
	id _validated;
}
@end
STUBGEN_CLASS_IMPL(AMFIPathValidator_ios)
@interface AMFIPathValidator_macos : NSObject {
	id _allowsLegacyDebug;
	id _areEntitlementsValidated;
	id _bootargs;
	id _code;
	id _error;
	id _flags;
	id _hasOnlySoftRestrictedEntitlements;
	id _hasRestrictedEntitlements;
	id _infoDict;
	id _infoPlist;
	id _isApple;
	id _isDevelopment;
	id _isSigned;
	id _isValid;
	id _masQACertsAllowed;
	id _sdkVersion;
	id _shouldUnrestrict;
	id _signerType;
	id _signingIdentifier;
	id _teamIdentifier;
	id _unsatisfiedEntitlements;
	id _validated;
}
@end
STUBGEN_CLASS_IMPL(AMFIPathValidator_macos)
@interface AMFIRequirementsManager : NSObject {
	id _allowUnsafeDynamicLinking;
	id _appleRequirement;
	id _basicRequirement;
	id _developerRequirement;
	id _dyldSimRequirement;
	id _isRunningInternalBuild;
	id _legacyDebuggerRequirement;
	id _qaMacAppStoreRequirement;
	id _queue;
	id _restrictedRequirement;
}
@end
STUBGEN_CLASS_IMPL(AMFIRequirementsManager)
@interface LWCRTypeErrorContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(LWCRTypeErrorContext)
@interface ValidationMetrics : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ValidationMetrics)
