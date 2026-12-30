/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ATS_ATSLayoutTypes_H_
#define _ATS_ATSLayoutTypes_H_

#include <MacTypes.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef struct ATSGlyphVector *ATSULineRef;
typedef UInt32 ATSULayoutOperationSelector;
typedef UInt32 ATSULayoutOperationCallbackStatus;
typedef OSStatus (*ATSUDirectLayoutOperationOverrideProcPtr)(ATSULayoutOperationSelector iCurrentOperation, ATSULineRef iLineRef,
		UInt32 iRefCon, void *iOperationCallbackParameterPtr, ATSULayoutOperationCallbackStatus *oCallbackStatus);
typedef ATSUDirectLayoutOperationOverrideProcPtr ATSUDirectLayoutOperationOverrideUPP;

ATSUDirectLayoutOperationOverrideUPP NewATSUDirectLayoutOperationOverrideUPP(ATSUDirectLayoutOperationOverrideProcPtr userRoutine);
void DisposeATSUDirectLayoutOperationOverrideUPP(ATSUDirectLayoutOperationOverrideUPP userUPP);
OSStatus InvokeATSUDirectLayoutOperationOverrideUPP(ATSULayoutOperationSelector iCurrentOperation, ATSULineRef iLineRef, UInt32 iRefCon, void *iOperationCallbackParameterPtr, ATSULayoutOperationCallbackStatus *oCallbackStatus, ATSUDirectLayoutOperationOverrideUPP userUPP);

enum {
	kATSULayoutOperationNone = 0,
	kATSULayoutOperationJustification = 1,
	kATSULayoutOperationMorph = 2,
	kATSULayoutOperationKerningAdjustment = 4,
	kATSULayoutOperationBaselineAdjustment = 8,
	kATSULayoutOperationTrackingAdjustment = 16,
	kATSULayoutOperationPostLayoutAdjustment = 32,
	kATSULayoutOperationAppleReserved = 0xFFFFFFC0u,
	kATSULayoutOperationCallbackStatusHandled = 0,
	kATSULayoutOperationCallbackStatusContinue = 1
};
typedef UInt32 ATSGlyphInfoFlags;
enum {
	kATSGlyphInfoTerminatorGlyph = 0x00080000,
	kATSGlyphInfoIsWhiteSpace = 0x00040000,
	kATSGlyphInfoByteSizeMask = 7
};
#pragma pack(push, 2)
typedef struct ATSLayoutRecord {
	UInt16 glyphID;
	ATSGlyphInfoFlags flags;
	ByteCount originalOffset;
	Fixed realPos;
} ATSLayoutRecord;
typedef struct ATSULayoutOperationOverrideSpecifier {
	ATSULayoutOperationSelector operationSelector;
	ATSUDirectLayoutOperationOverrideUPP overrideUPP;
} ATSULayoutOperationOverrideSpecifier;
#pragma pack(pop)

#ifdef __cplusplus
}
#endif
#endif
#endif
