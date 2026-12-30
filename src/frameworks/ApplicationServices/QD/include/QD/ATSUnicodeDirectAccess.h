/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _QD_ATSUnicodeDirectAccess_H_
#define _QD_ATSUnicodeDirectAccess_H_

#include <ATS/ATSUnicode.h>
#include <ATS/ATSLayoutTypes.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 ATSUDirectDataSelector;
enum {
	kATSUDirectDataAdvanceDeltaFixedArray,
	kATSUDirectDataBaselineDeltaFixedArray,
	kATSUDirectDataDeviceDeltaSInt16Array,
	kATSUDirectDataStyleIndexUInt16Array,
	kATSUDirectDataStyleSettingATSUStyleSettingRefArray,
	kATSUDirectDataLayoutRecordATSLayoutRecordVersion1 = 100,
	kATSUDirectDataLayoutRecordATSLayoutRecordCurrent = kATSUDirectDataLayoutRecordATSLayoutRecordVersion1
};
typedef struct LLCStyleInfo *ATSUStyleSettingRef;

OSStatus ATSUDirectGetLayoutDataArrayPtrFromLineRef(ATSULineRef iLineRef, ATSUDirectDataSelector iDataSelector,
		Boolean iCreate, void *oLayoutDataArrayPtr[], ItemCount *oLayoutDataCount);
OSStatus ATSUDirectGetLayoutDataArrayPtrFromTextLayout(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset,
		ATSUDirectDataSelector iDataSelector, void *oLayoutDataArrayPtr[], ItemCount *oLayoutDataCount);
OSStatus ATSUDirectReleaseLayoutDataArrayPtr(ATSULineRef iLineRef, ATSUDirectDataSelector iDataSelector,
		void *iLayoutDataArrayPtr[]);
OSStatus ATSUDirectAddStyleSettingRef(ATSULineRef iLineRef, ATSUStyleSettingRef iStyleSettingRef, UInt16 *oStyleIndex);

#ifdef __cplusplus
}
#endif
#endif
#endif
