/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef LOWMEM_H_
#define LOWMEM_H_
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// Accessors of the low-memory globals of Classic that CarbonCore keeps as ordinary variables. The first value of each is
// the one of a Mac OS 9 system at start (inference, no public source): the application font is 1, the system font is
// family 0, the boot volume is -1 (the volume of the system).
SInt16 LMGetApFontID(void);
void LMSetApFontID(SInt16 value);
// The same value; the NoInit variants of the private interface read it without setting up the Script Manager first
SInt16 LMGetApFontIDNoInit(void);
SInt16 LMGetSysFontFamNoInit(void);
void LMSetSysFontFam(SInt16 value);
void LMSetSysFontSize(SInt16 value);
SInt16 LMGetBootDrive(void);
// A pointer to the international resources in use.
Ptr LMGetIntlSpec(void);

UInt8 LMGetTmpResLoad(void);
void LMSetTmpResLoad(UInt8 value);
SInt16 LMGetSysFontSize(void);

#ifndef __LP64__
void LMSetBootDrive(SInt16 value);
SInt16 LMGetSysMap(void);
void LMSetSysMap(SInt16 value);
void LMSetIntlSpec(Ptr value);
StringPtr LMGetCurApName(void);
void LMSetCurApName(ConstStr31Param curApNameValue);
StringPtr LMGetSysResName(void);
void LMSetSysResName(ConstStr15Param sysResNameValue);
StringPtr LMGetFinderName(void);
void LMSetFinderName(ConstStr15Param finderNameValue);
Ptr LMGetToolScratch(void);
void LMSetToolScratch(const void *toolScratchValue);
UniversalProcPtr LMGetLvl2DT(short vectorNumber);
void LMSetLvl2DT(UniversalProcPtr Lvl2DTValue, short vectorNumber);

// The rest of the accessors of LowMem.h; see LowMem.c
Ptr LMGetMemTop(void);
void LMSetMemTop(Ptr value);
Ptr LMGetBufPtr(void);
void LMSetBufPtr(Ptr value);
Ptr LMGetHeapEnd(void);
void LMSetHeapEnd(Ptr value);
Ptr LMGetHighHeapMark(void);
void LMSetHighHeapMark(Ptr value);
Ptr LMGetStackLowPoint(void);
void LMSetStackLowPoint(Ptr value);
UInt8 LMGetCPUFlag(void);
void LMSetCPUFlag(UInt8 value);
SInt32 LMGetRndSeed(void);
void LMSetRndSeed(SInt32 value);
UInt8 LMGetSEvtEnb(void);
void LMSetSEvtEnb(UInt8 value);
UInt8 LMGetSdVolume(void);
void LMSetSdVolume(UInt8 value);
Ptr LMGetSoundPtr(void);
void LMSetSoundPtr(Ptr value);
Ptr LMGetSoundBase(void);
void LMSetSoundBase(Ptr value);
UInt8 LMGetSoundLevel(void);
void LMSetSoundLevel(UInt8 value);
SInt16 LMGetCurPitch(void);
void LMSetCurPitch(SInt16 value);
UInt8 LMGetScrDmpEnb(void);
void LMSetScrDmpEnb(UInt8 value);
SInt32 LMGetBufTgFNum(void);
void LMSetBufTgFNum(SInt32 value);
SInt16 LMGetBufTgFFlg(void);
void LMSetBufTgFFlg(SInt16 value);
SInt16 LMGetBufTgFBkNum(void);
void LMSetBufTgFBkNum(SInt16 value);
SInt32 LMGetBufTgDate(void);
void LMSetBufTgDate(SInt32 value);
SInt32 LMGetMinStack(void);
void LMSetMinStack(SInt32 value);
SInt32 LMGetDefltStack(void);
void LMSetDefltStack(SInt32 value);
Handle LMGetGZRootHnd(void);
void LMSetGZRootHnd(Handle value);
Handle LMGetGZMoveHnd(void);
void LMSetGZMoveHnd(Handle value);
UniversalProcPtr LMGetToExtFS(void);
void LMSetToExtFS(UniversalProcPtr value);
UniversalProcPtr LMGetJStash(void);
void LMSetJStash(UniversalProcPtr value);
SInt16 LMGetCurApRefNum(void);
void LMSetCurApRefNum(SInt16 value);
Ptr LMGetCurStackBase(void);
void LMSetCurStackBase(Ptr value);
SInt16 LMGetCurPageOption(void);
void LMSetCurPageOption(SInt16 value);
SInt16 LMGetPrintErr(void);
void LMSetPrintErr(SInt16 value);
SInt32 LMGetOneOne(void);
void LMSetOneOne(SInt32 value);
SInt32 LMGetMinusOne(void);
void LMSetMinusOne(SInt32 value);
Ptr LMGetDiskFormatingHFSDefaults(void);
void LMSetDiskFormatingHFSDefaults(Ptr value);
SInt16 LMGetSysFontFam(void);
#endif

#ifdef __cplusplus
}
#endif

#endif
