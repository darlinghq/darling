/* Copyright (C) 2026 Lubos Dolezel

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

#ifndef _WEBSERVICESCORE_WSTYPES_H_
#define _WEBSERVICESCORE_WSTYPES_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	errWSInternalError = -65793L,
	errWSTransportError = -65794L,
	errWSParseError = -65795L,
	errWSTimeoutError = -65796L,
};

typedef enum WSTypeID {
	eWSUnknownType = 0,
	eWSNullType = 1,
	eWSBooleanType = 2,
	eWSIntegerType = 3,
	eWSDoubleType = 4,
	eWSStringType = 5,
	eWSDateType = 6,
	eWSDataType = 7,
	eWSArrayType = 8,
	eWSDictionaryType = 9,
} WSTypeID;

typedef void* (*WSClientContextRetainCallBackProcPtr)(void* info);
typedef void (*WSClientContextReleaseCallBackProcPtr)(void* info);
typedef CFStringRef (*WSClientContextCopyDescriptionCallBackProcPtr)(void* info);

#if !__LP64__
#pragma options align=mac68k
#endif
typedef struct WSClientContext {
	CFIndex version;
	void* info;
	WSClientContextRetainCallBackProcPtr retain;
	WSClientContextReleaseCallBackProcPtr release;
	WSClientContextCopyDescriptionCallBackProcPtr copyDescription;
} WSClientContext;
#if !__LP64__
#pragma options align=reset
#endif

WSTypeID WSGetWSTypeIDFromCFType(CFTypeRef ref);
CFTypeID WSGetCFTypeIDFromWSTypeID(WSTypeID typeID);

#ifdef __cplusplus
}
#endif

#endif
