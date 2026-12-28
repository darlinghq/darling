/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _HISERVICES_AXVALUE_H_
#define _HISERVICES_AXVALUE_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

// The structure that an AXValue holds
typedef CF_ENUM(UInt32, AXValueType) {
	kAXValueTypeIllegal = 0,
	kAXValueTypeCGPoint = 1,
	kAXValueTypeCGSize  = 2,
	kAXValueTypeCGRect  = 3,
	kAXValueTypeCFRange = 4,
	kAXValueTypeAXError = 5,
};

// The older names
static const UInt32 kAXValueIllegalType = kAXValueTypeIllegal;
static const UInt32 kAXValueCGPointType = kAXValueTypeCGPoint;
static const UInt32 kAXValueCGSizeType = kAXValueTypeCGSize;
static const UInt32 kAXValueCGRectType = kAXValueTypeCGRect;
static const UInt32 kAXValueCFRangeType = kAXValueTypeCFRange;
static const UInt32 kAXValueAXErrorType = kAXValueTypeAXError;

typedef const struct CF_BRIDGED_TYPE(id) __AXValue *AXValueRef;

CFTypeID AXValueGetTypeID(void);
AXValueRef AXValueCreate(AXValueType theType, const void *valuePtr);
AXValueType AXValueGetType(AXValueRef value);
Boolean AXValueGetValue(AXValueRef value, AXValueType theType, void *valuePtr);

#ifdef __cplusplus
}
#endif

#endif
