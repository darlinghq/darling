/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BiometricKit/BiometricKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "BiometricKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* 28 exported string constants; values from Rung 4 probe. NSString * const / immutability is GUESS. */
BIOMETRICKIT_EXPORT NSString * const BKErrorDomain = @"com.apple.BiometricKit";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailExtendedComponentID = @"BKEPDExtendedComponentID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailMergedInComponents = @"BKEPDMergedInComponents";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewComponentID = @"BKEPDNewComponentID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewNodeCoordinates = @"BKEPDNewNodeCoordinates";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewNodeID = @"BKEPDNewNodeID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailReason = @"BKEPDReason";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRedundantNode = @"BKEPDRedundantNode";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRemovedComponentID = @"BKEPDRemovedComponentID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRemovedNodeID = @"BKEPDRemovedNodeID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailResultComponentID = @"BKEPDResultComponentID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityAccessoryKey = @"BKIdentityAccessory";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityAttributeKey = @"BKIdentityAttribute";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityCreationTimeKey = @"BKIdentityCreationTime";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityEntityKey = @"BKIdentityEntityNumber";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityFlagsKey = @"BKIdentityFlags";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityMatchCountContinuousKey = @"BKIdentityMatchCountContinuous";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityMatchCountKey = @"BKIdentityMatchCount";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityNameKey = @"BKIdentityName";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityTypeKey = @"BKIdentityType";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUUIDKey = @"BKIdentityUUID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUpdateCountKey = @"BKIdentityUpdateCount";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUserIDKey = @"BKIdentityUserID";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailLargestComponentArea = @"BKTDLargestCompArea";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailLargestComponentNodes = @"BKTDLargestCompNodes";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailTotalArea = @"BKTDTotalArea";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailTotalNodes = @"BKTDTotalNodes";
BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateUpdated = @"BKTemplateUpdated";

static void *bk_stub_log(const char *sym)
{
	int saved_errno = errno;
	char buf[160];
	const char *label = (sym != NULL) ? sym : "(null)";
	int n = snprintf(buf, sizeof(buf), "Stub called: BiometricKit %s\n", label);
	if (n > 0) {
		size_t len = ((size_t)n < sizeof(buf)) ? (size_t)n : (sizeof(buf) - 1);
		(void)fwrite(buf, 1, len, stderr);
		(void)fflush(stderr);
	}
	errno = saved_errno;
	return NULL;
}

/* GUESS: all 32 C/other symbol kinds, prototypes, arg lists, calling conventions, and return types unknown. */
#define BK_STUB_FN(name) \
	BIOMETRICKIT_EXPORT void *name(void) { return bk_stub_log(#name); }

BK_STUB_FN(AppendCommentToPGM)
BK_STUB_FN(BKLogCode)
BK_STUB_FN(BKLogEvent)
BK_STUB_FN(LoadRawImageAsPGM)
BK_STUB_FN(RIESAdd)
BK_STUB_FN(RIESClear)
BK_STUB_FN(RIESDelete)
BK_STUB_FN(RIESInit)
BK_STUB_FN(RIESLoad)
BK_STUB_FN(RIESSave)
BK_STUB_FN(RIESUpdate)
BK_STUB_FN(SaveRawImageAsPGM)
BIOMETRICKIT_EXPORT void *_BKLogEventOrCode(void) { return bk_stub_log("_BKLogEventOrCode"); }
BK_STUB_FN(absoluteToMiliseconds)
BK_STUB_FN(absoluteToNanoseconds)
BK_STUB_FN(dictionaryGetBool)
BK_STUB_FN(dictionaryGetData)
BK_STUB_FN(dictionaryGetDouble)
BK_STUB_FN(dictionaryGetInteger)
BK_STUB_FN(getBootArgs)
BK_STUB_FN(getCurrentUserID)
BK_STUB_FN(getSensorPatchVersion)
BK_STUB_FN(isEphemeralMultiUser)
BK_STUB_FN(isFaceIDPlatform)
BK_STUB_FN(isInternalBuild)
BK_STUB_FN(isTouchIDPlatform)
BK_STUB_FN(isTouchIDPlatformWithFailure)
BK_STUB_FN(localizeAbsolute)
BK_STUB_FN(nanosecondsToAbsolute)
BK_STUB_FN(rotateBitmap90Data16)
BK_STUB_FN(rotateBitmap90Data8)
BK_STUB_FN(roundMostSignificant)

#undef BK_STUB_FN

#define BK_FWD_CLASS(Cls) \
	BIOMETRICKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

/* 45 Objective-C classes (31 direct NSObject roots, 8 depth-2, 6 depth-3). */
BK_FWD_CLASS(BKAccessory)
BK_FWD_CLASS(BKAccessoryGroup)
BK_FWD_CLASS(BKDefaults)
BK_FWD_CLASS(BKDevice)
BK_FWD_CLASS(BKDeviceDescriptor)
BK_FWD_CLASS(BKDeviceManager)
BK_FWD_CLASS(BKEnrollPearlProgressInfo)
BK_FWD_CLASS(BKEnrollResultInfo)
BK_FWD_CLASS(BKFaceDetectStateInfo)
BK_FWD_CLASS(BKFaceOcclusionInfo)
BK_FWD_CLASS(BKFaceWUPoseEligibilityInfo)
BK_FWD_CLASS(BKIdentity)
BK_FWD_CLASS(BKMatchEvent)
BK_FWD_CLASS(BKMatchResultInfo)
BK_FWD_CLASS(BKMotionDetectStateInfo)
BK_FWD_CLASS(BKOperation)
BK_FWD_CLASS(BKSystemProtectedConfiguration)
BK_FWD_CLASS(BKUserProtectedConfiguration)
BK_FWD_CLASS(BioUserDefaults)
BK_FWD_CLASS(BiometricKit)
BK_FWD_CLASS(BiometricKitAccessory)
BK_FWD_CLASS(BiometricKitAccessoryGroup)
BK_FWD_CLASS(BiometricKitEnrollProgressCoordinates)
BK_FWD_CLASS(BiometricKitEnrollProgressInfo)
BK_FWD_CLASS(BiometricKitEnrollProgressMergedComponent)
BK_FWD_CLASS(BiometricKitIdentity)
BK_FWD_CLASS(BiometricKitMatchInfo)
BK_FWD_CLASS(BiometricKitTemplateInfo)
BK_FWD_CLASS(BiometricKitXPCClient)
BK_FWD_CLASS(BiometricKitXPCClientConnection)
BK_FWD_CLASS(BiometricSupportTools)
BK_FWD_CLASS(BKDevicePearl)
BK_FWD_CLASS(BKDeviceTouchID)
BK_FWD_CLASS(BKEnrollOperation)
BK_FWD_CLASS(BKEnrollPearlResultInfo)
BK_FWD_CLASS(BKExtendEnrollTouchIDOperation)
BK_FWD_CLASS(BKMatchOperation)
BK_FWD_CLASS(BKMatchPearlResultInfo)
BK_FWD_CLASS(BKPresenceDetectOperation)
BK_FWD_CLASS(BKEnrollPearlOperation)
BK_FWD_CLASS(BKEnrollTouchIDOperation)
BK_FWD_CLASS(BKFaceDetectOperation)
BK_FWD_CLASS(BKFingerDetectOperation)
BK_FWD_CLASS(BKMatchPearlOperation)
BK_FWD_CLASS(BKMatchTouchIDOperation)

#undef BK_FWD_CLASS
