/* SPDX-License-Identifier: GPL-3.0-only */
/* Just what src/frameworks/CoreServices/src/CarbonCore/ResourcesImpl.{h,cpp} need of the Carbon headers (CarbonCore/Resources.h,
   Files.h, MacTypes.h), so that the Resource Manager's own reader of resource files builds on a machine that has no Darling
   headers (check_rm_real.cpp). The types and constants are those of the real headers. */
#ifndef RM_SHIM_RESOURCES_H
#define RM_SHIM_RESOURCES_H

#include <stdint.h>

typedef int8_t SInt8;
typedef int16_t SInt16;
typedef uint16_t UInt16;
typedef int32_t SInt32;
typedef uint32_t UInt32;
typedef SInt16 OSErr;
typedef SInt16 ResID;
typedef SInt16 ResAttributes;
typedef SInt16 ResFileAttributes;
typedef uint32_t ResType;
typedef SInt16 ResFileRefNum;
typedef char *Ptr;
typedef Ptr *Handle;
typedef long Size;

enum { fsRdPerm = 1, fsWrPerm = 2, eofErr = -39, fnfErr = -43, kResFileNotOpened = -1, resChanged = 2 };

#endif
