/* SPDX-License-Identifier: GPL-3.0-only */
/* The handle calls of CarbonCore/MacMemory.h that ResourcesImpl.cpp uses, implemented by check_rm_real.cpp over malloc */
#ifndef RM_SHIM_MACMEMORY_H
#define RM_SHIM_MACMEMORY_H

#include <string.h>

#include <CarbonCore/Resources.h>

void DisposeHandle(Handle handle);
long GetHandleSize(Handle h);
OSErr PtrToHand(const void *srcPtr, Handle *dstHndl, long size);
Handle NewEmptyHandle(void);
void ReallocateHandle(Handle h, Size byteCount);

#endif
