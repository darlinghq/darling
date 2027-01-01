/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mac types that QD.h needs for its records, declared as the Darling build declares them (32-bit and 64-bit alike: the sizes that matter are
   those of Ptr and Handle), so that the layout of QD.h's records can be checked where the framework headers are not. */
#ifndef QD_STUB_MACTYPES_H
#define QD_STUB_MACTYPES_H
#include <stdint.h>
/* For 64-bit hosts only: a 32-bit QD.h also asks for StyleParameter and ConstStr255Param, which are not declared here (the 32-bit half of the check
   is the PowerPC object of LaunchCFMApp, against the real headers). */
typedef char *Ptr;
typedef Ptr *Handle;
typedef int16_t SInt16;
typedef int32_t SInt32;
typedef uint32_t UInt32;
typedef int8_t SInt8;
typedef uint8_t UInt8;
typedef uint16_t UInt16;
typedef int32_t Fixed;
typedef uint32_t OSType;
typedef uint32_t ResType;
typedef unsigned char Boolean;
typedef unsigned char Style;
typedef int16_t OSErr;
typedef int32_t OSStatus;
typedef long Size;
typedef unsigned char Str255[256];
struct Point { short v, h; };
typedef struct Point Point;
struct Rect { short top, left, bottom, right; };
typedef struct Rect Rect;
#endif
