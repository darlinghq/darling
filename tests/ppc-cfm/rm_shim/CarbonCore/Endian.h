/* SPDX-License-Identifier: GPL-3.0-only */
/* CoreEndianFlipData of CarbonCore/Endian.h, which ResourcesImpl.cpp calls for each resource it hands out; the test's own does
   nothing, as for a type with no flipper installed */
#ifndef RM_SHIM_ENDIAN_H
#define RM_SHIM_ENDIAN_H

#include <CarbonCore/Resources.h>

typedef unsigned char Boolean;
int32_t CoreEndianFlipData(uint32_t dataDomain, uint32_t dataType, int16_t id, void *data, unsigned long length, Boolean isNative);

#endif
