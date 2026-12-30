/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _DARLING_MULTIPROCESSING_INFO_H
#define _DARLING_MULTIPROCESSING_INFO_H

#include <CarbonCore/Multiprocessing.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
OSStatus MPGetNextCpuID(MPCoherenceID owningCoherenceID, MPCpuID* cpuID);
OSStatus MPGetNextTaskID(MPProcessID owningProcessID, MPTaskID* taskID);
#endif

#ifdef __cplusplus
}
#endif

#endif
