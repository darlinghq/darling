/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BIOMETRICKIT_H
#define BIOMETRICKIT_H

#import <Foundation/Foundation.h>

#ifndef BIOMETRICKIT_EXPORT
#define BIOMETRICKIT_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: runtime class (NSString vs CFString) and immutability inferred from literal probe values. */
extern BIOMETRICKIT_EXPORT NSString * const BKErrorDomain;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailExtendedComponentID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailMergedInComponents;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewComponentID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewNodeCoordinates;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailNewNodeID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailReason;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRedundantNode;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRemovedComponentID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailRemovedNodeID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitEnrollProgressDetailResultComponentID;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityAccessoryKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityAttributeKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityCreationTimeKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityEntityKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityFlagsKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityMatchCountContinuousKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityMatchCountKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityNameKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityTypeKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUUIDKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUpdateCountKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitIdentityUserIDKey;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailLargestComponentArea;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailLargestComponentNodes;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailTotalArea;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateDetailTotalNodes;
extern BIOMETRICKIT_EXPORT NSString * const kBiometricKitTemplateUpdated;

/* GUESS: function-vs-data kind, prototypes, arg lists, calling conventions, and return types unknown. */
#ifdef __cplusplus
extern "C" {
#endif
extern BIOMETRICKIT_EXPORT void *AppendCommentToPGM(void);
extern BIOMETRICKIT_EXPORT void *BKLogCode(void);
extern BIOMETRICKIT_EXPORT void *BKLogEvent(void);
extern BIOMETRICKIT_EXPORT void *LoadRawImageAsPGM(void);
extern BIOMETRICKIT_EXPORT void *RIESAdd(void);
extern BIOMETRICKIT_EXPORT void *RIESClear(void);
extern BIOMETRICKIT_EXPORT void *RIESDelete(void);
extern BIOMETRICKIT_EXPORT void *RIESInit(void);
extern BIOMETRICKIT_EXPORT void *RIESLoad(void);
extern BIOMETRICKIT_EXPORT void *RIESSave(void);
extern BIOMETRICKIT_EXPORT void *RIESUpdate(void);
extern BIOMETRICKIT_EXPORT void *SaveRawImageAsPGM(void);
extern BIOMETRICKIT_EXPORT void *_BKLogEventOrCode(void) __asm__("__BKLogEventOrCode");
extern BIOMETRICKIT_EXPORT void *absoluteToMiliseconds(void);
extern BIOMETRICKIT_EXPORT void *absoluteToNanoseconds(void);
extern BIOMETRICKIT_EXPORT void *dictionaryGetBool(void);
extern BIOMETRICKIT_EXPORT void *dictionaryGetData(void);
extern BIOMETRICKIT_EXPORT void *dictionaryGetDouble(void);
extern BIOMETRICKIT_EXPORT void *dictionaryGetInteger(void);
extern BIOMETRICKIT_EXPORT void *getBootArgs(void);
extern BIOMETRICKIT_EXPORT void *getCurrentUserID(void);
extern BIOMETRICKIT_EXPORT void *getSensorPatchVersion(void);
extern BIOMETRICKIT_EXPORT void *isEphemeralMultiUser(void);
extern BIOMETRICKIT_EXPORT void *isFaceIDPlatform(void);
extern BIOMETRICKIT_EXPORT void *isInternalBuild(void);
extern BIOMETRICKIT_EXPORT void *isTouchIDPlatform(void);
extern BIOMETRICKIT_EXPORT void *isTouchIDPlatformWithFailure(void);
extern BIOMETRICKIT_EXPORT void *localizeAbsolute(void);
extern BIOMETRICKIT_EXPORT void *nanosecondsToAbsolute(void);
extern BIOMETRICKIT_EXPORT void *rotateBitmap90Data16(void);
extern BIOMETRICKIT_EXPORT void *rotateBitmap90Data8(void);
extern BIOMETRICKIT_EXPORT void *roundMostSignificant(void);
#ifdef __cplusplus
}
#endif

/* Direct NSObject root classes (31). Zero ivars declared. */
BIOMETRICKIT_EXPORT @interface BKAccessory : NSObject @end
BIOMETRICKIT_EXPORT @interface BKAccessoryGroup : NSObject @end
BIOMETRICKIT_EXPORT @interface BKDefaults : NSObject @end
BIOMETRICKIT_EXPORT @interface BKDevice : NSObject @end
BIOMETRICKIT_EXPORT @interface BKDeviceDescriptor : NSObject @end
BIOMETRICKIT_EXPORT @interface BKDeviceManager : NSObject @end
BIOMETRICKIT_EXPORT @interface BKEnrollPearlProgressInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKEnrollResultInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKFaceDetectStateInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKFaceOcclusionInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKFaceWUPoseEligibilityInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKIdentity : NSObject @end
BIOMETRICKIT_EXPORT @interface BKMatchEvent : NSObject @end
BIOMETRICKIT_EXPORT @interface BKMatchResultInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKMotionDetectStateInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BKOperation : NSObject @end
BIOMETRICKIT_EXPORT @interface BKSystemProtectedConfiguration : NSObject @end
BIOMETRICKIT_EXPORT @interface BKUserProtectedConfiguration : NSObject @end
BIOMETRICKIT_EXPORT @interface BioUserDefaults : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKit : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitAccessory : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitAccessoryGroup : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitEnrollProgressCoordinates : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitEnrollProgressInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitEnrollProgressMergedComponent : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitIdentity : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitMatchInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitTemplateInfo : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitXPCClient : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricKitXPCClientConnection : NSObject @end
BIOMETRICKIT_EXPORT @interface BiometricSupportTools : NSObject @end

/* Depth-2 subclasses (8). */
BIOMETRICKIT_EXPORT @interface BKDevicePearl : BKDevice @end
BIOMETRICKIT_EXPORT @interface BKDeviceTouchID : BKDevice @end
BIOMETRICKIT_EXPORT @interface BKEnrollOperation : BKOperation @end
BIOMETRICKIT_EXPORT @interface BKEnrollPearlResultInfo : BKEnrollResultInfo @end
BIOMETRICKIT_EXPORT @interface BKExtendEnrollTouchIDOperation : BKOperation @end
BIOMETRICKIT_EXPORT @interface BKMatchOperation : BKOperation @end
BIOMETRICKIT_EXPORT @interface BKMatchPearlResultInfo : BKMatchResultInfo @end
BIOMETRICKIT_EXPORT @interface BKPresenceDetectOperation : BKOperation @end

/* Depth-3 subclasses (6). */
BIOMETRICKIT_EXPORT @interface BKEnrollPearlOperation : BKEnrollOperation @end
BIOMETRICKIT_EXPORT @interface BKEnrollTouchIDOperation : BKEnrollOperation @end
BIOMETRICKIT_EXPORT @interface BKFaceDetectOperation : BKPresenceDetectOperation @end
BIOMETRICKIT_EXPORT @interface BKFingerDetectOperation : BKPresenceDetectOperation @end
BIOMETRICKIT_EXPORT @interface BKMatchPearlOperation : BKMatchOperation @end
BIOMETRICKIT_EXPORT @interface BKMatchTouchIDOperation : BKMatchOperation @end

#endif
