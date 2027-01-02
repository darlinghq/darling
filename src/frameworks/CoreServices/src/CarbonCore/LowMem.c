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

// QUIRK: the data symbol lowMem is a block of zero bytes (the contents and the size are a GUESS). The public
// headers do not declare it. What is known is that CarbonCore of macOS 10.14.4 and 26.7.3 (x86_64) exports it as
// data, that its first 32 bytes read as zero in a process that has not touched it, and, from the symbol that
// follows it in the data segment of 26.7.3, that it is at most 3632 bytes long. The block is made larger than
// that, so that a program that reads through it stays inside the object. Evidence: tier 2 for the symbol and the
// zero bytes (black-box observation, vd-upstream/mac-probes/host5-relstring-probe.c), inference for the size.
// Test: tests/src/carboncore_string_compare.c (carboncore_string_compare_guess_lowmem_is_zero)
__attribute__((visibility("default"))) unsigned char lowMem[4096];

#include <CarbonCore/LowMem.h>

#if !__LP64__
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#endif

// The low-memory globals of Classic that have accessors; see LowMem.h for the initial values.
static SInt16 g_apFontID = 1;
static SInt16 g_sysFontFam = 0;
static SInt16 g_bootDrive = -1;
static unsigned char g_intlSpec[64];
static Ptr g_intlSpecPtr = (Ptr) g_intlSpec;

SInt16 LMGetApFontID(void) { return g_apFontID; }
void LMSetApFontID(SInt16 value) { g_apFontID = value; }
SInt16 LMGetApFontIDNoInit(void) { return g_apFontID; }
SInt16 LMGetSysFontFamNoInit(void) { return g_sysFontFam; }
void LMSetSysFontFam(SInt16 value) { g_sysFontFam = value; }
// The system font size is not read by anything here: the call is accepted and has no effect
void LMSetSysFontSize(SInt16 value) { (void) value; }
SInt16 LMGetBootDrive(void) { return g_bootDrive; }
Ptr LMGetIntlSpec(void) { return g_intlSpecPtr; }

#ifndef __LP64__
static Str31 g_curApName;
// There is no classic System file in Darling.
static Str15 g_sysResName;
static Str15 g_finderName = { 6, 'F', 'i', 'n', 'd', 'e', 'r' };
static char g_toolScratch[8];
// Darling has no level-two interrupt dispatch. The table stores the supplied vectors.
static UniversalProcPtr g_lvl2DT[8];
static pthread_once_t g_curApNameOnce = PTHREAD_ONCE_INIT;

static void initCurApName(void)
{
	// Without a name from a launcher it is the basename of the executable, as observed on Mac OS X 10.14.4.
	const char *name = getprogname();
	if (!name)
		return;

	CFStringRef string = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	if (!string)
		string = CFStringCreateWithCString(NULL, name, kCFStringEncodingMacRoman);
	if (!string)
		return;

	CFIndex length = 0;
	CFStringGetBytes(string, CFRangeMake(0, CFStringGetLength(string)), kCFStringEncodingMacRoman,
		'?', false, g_curApName + 1, sizeof(g_curApName) - 1, &length);
	g_curApName[0] = (UInt8) length;
	CFRelease(string);
}

static void setPascalName(StringPtr dest, size_t capacity, ConstStr255Param name)
{
	if (name)
	{
		size_t length = name[0] < capacity ? name[0] : capacity - 1;
		memmove(dest + 1, name + 1, length);
		dest[0] = (UInt8) length;
	}
}

void LMSetBootDrive(SInt16 value) { g_bootDrive = value; }
void LMSetIntlSpec(Ptr value) { g_intlSpecPtr = value; }

StringPtr LMGetCurApName(void)
{
	pthread_once(&g_curApNameOnce, initCurApName);
	return g_curApName;
}

void LMSetCurApName(ConstStr31Param curApNameValue)
{
	setPascalName(LMGetCurApName(), sizeof(g_curApName), curApNameValue);
}

StringPtr LMGetSysResName(void) { return g_sysResName; }
void LMSetSysResName(ConstStr15Param sysResNameValue)
{
	setPascalName(g_sysResName, sizeof(g_sysResName), sysResNameValue);
}

StringPtr LMGetFinderName(void) { return g_finderName; }
void LMSetFinderName(ConstStr15Param finderNameValue)
{
	setPascalName(g_finderName, sizeof(g_finderName), finderNameValue);
}

Ptr LMGetToolScratch(void) { return g_toolScratch; }
void LMSetToolScratch(const void *toolScratchValue)
{
	if (toolScratchValue)
		memmove(g_toolScratch, toolScratchValue, sizeof(g_toolScratch));
}

UniversalProcPtr LMGetLvl2DT(short vectorNumber)
{
	return (unsigned) vectorNumber < sizeof(g_lvl2DT) / sizeof(*g_lvl2DT) ? g_lvl2DT[vectorNumber] : NULL;
}

void LMSetLvl2DT(UniversalProcPtr Lvl2DTValue, short vectorNumber)
{
	if ((unsigned) vectorNumber < sizeof(g_lvl2DT) / sizeof(*g_lvl2DT))
		g_lvl2DT[vectorNumber] = Lvl2DTValue;
}

// The other globals that Carbon's LowMem.h has accessors for and that nothing here reads: each keeps what was set. The first
// values are those of a Mac OS 9 system at start where a public source gives one (OneOne, MinusOne, MinStack 1024, DefltStack
// 8192); the rest are inferences, zero or NULL.
static Ptr g_lmMemTop = NULL;
Ptr LMGetMemTop(void) { return g_lmMemTop; }
void LMSetMemTop(Ptr value) { g_lmMemTop = value; }
static Ptr g_lmBufPtr = NULL;
Ptr LMGetBufPtr(void) { return g_lmBufPtr; }
void LMSetBufPtr(Ptr value) { g_lmBufPtr = value; }
static Ptr g_lmHeapEnd = NULL;
Ptr LMGetHeapEnd(void) { return g_lmHeapEnd; }
void LMSetHeapEnd(Ptr value) { g_lmHeapEnd = value; }
static Ptr g_lmHighHeapMark = NULL;
Ptr LMGetHighHeapMark(void) { return g_lmHighHeapMark; }
void LMSetHighHeapMark(Ptr value) { g_lmHighHeapMark = value; }
static Ptr g_lmStackLowPoint = NULL;
Ptr LMGetStackLowPoint(void) { return g_lmStackLowPoint; }
void LMSetStackLowPoint(Ptr value) { g_lmStackLowPoint = value; }
static UInt8 g_lmCPUFlag = 4;
UInt8 LMGetCPUFlag(void) { return g_lmCPUFlag; }
void LMSetCPUFlag(UInt8 value) { g_lmCPUFlag = value; }
static SInt32 g_lmRndSeed = 1;
SInt32 LMGetRndSeed(void) { return g_lmRndSeed; }
void LMSetRndSeed(SInt32 value) { g_lmRndSeed = value; }
static UInt8 g_lmSEvtEnb = 1;
UInt8 LMGetSEvtEnb(void) { return g_lmSEvtEnb; }
void LMSetSEvtEnb(UInt8 value) { g_lmSEvtEnb = value; }
static UInt8 g_lmSdVolume = 7;
UInt8 LMGetSdVolume(void) { return g_lmSdVolume; }
void LMSetSdVolume(UInt8 value) { g_lmSdVolume = value; }
static Ptr g_lmSoundPtr = NULL;
Ptr LMGetSoundPtr(void) { return g_lmSoundPtr; }
void LMSetSoundPtr(Ptr value) { g_lmSoundPtr = value; }
static Ptr g_lmSoundBase = NULL;
Ptr LMGetSoundBase(void) { return g_lmSoundBase; }
void LMSetSoundBase(Ptr value) { g_lmSoundBase = value; }
static UInt8 g_lmSoundLevel = 0;
UInt8 LMGetSoundLevel(void) { return g_lmSoundLevel; }
void LMSetSoundLevel(UInt8 value) { g_lmSoundLevel = value; }
static SInt16 g_lmCurPitch = 0;
SInt16 LMGetCurPitch(void) { return g_lmCurPitch; }
void LMSetCurPitch(SInt16 value) { g_lmCurPitch = value; }
static UInt8 g_lmScrDmpEnb = 1;
UInt8 LMGetScrDmpEnb(void) { return g_lmScrDmpEnb; }
void LMSetScrDmpEnb(UInt8 value) { g_lmScrDmpEnb = value; }
static SInt32 g_lmBufTgFNum = 0;
SInt32 LMGetBufTgFNum(void) { return g_lmBufTgFNum; }
void LMSetBufTgFNum(SInt32 value) { g_lmBufTgFNum = value; }
static SInt16 g_lmBufTgFFlg = 0;
SInt16 LMGetBufTgFFlg(void) { return g_lmBufTgFFlg; }
void LMSetBufTgFFlg(SInt16 value) { g_lmBufTgFFlg = value; }
static SInt16 g_lmBufTgFBkNum = 0;
SInt16 LMGetBufTgFBkNum(void) { return g_lmBufTgFBkNum; }
void LMSetBufTgFBkNum(SInt16 value) { g_lmBufTgFBkNum = value; }
static SInt32 g_lmBufTgDate = 0;
SInt32 LMGetBufTgDate(void) { return g_lmBufTgDate; }
void LMSetBufTgDate(SInt32 value) { g_lmBufTgDate = value; }
static SInt32 g_lmMinStack = 1024;
SInt32 LMGetMinStack(void) { return g_lmMinStack; }
void LMSetMinStack(SInt32 value) { g_lmMinStack = value; }
static SInt32 g_lmDefltStack = 8192;
SInt32 LMGetDefltStack(void) { return g_lmDefltStack; }
void LMSetDefltStack(SInt32 value) { g_lmDefltStack = value; }
static Handle g_lmGZRootHnd = NULL;
Handle LMGetGZRootHnd(void) { return g_lmGZRootHnd; }
void LMSetGZRootHnd(Handle value) { g_lmGZRootHnd = value; }
static Handle g_lmGZMoveHnd = NULL;
Handle LMGetGZMoveHnd(void) { return g_lmGZMoveHnd; }
void LMSetGZMoveHnd(Handle value) { g_lmGZMoveHnd = value; }
static UniversalProcPtr g_lmToExtFS = NULL;
UniversalProcPtr LMGetToExtFS(void) { return g_lmToExtFS; }
void LMSetToExtFS(UniversalProcPtr value) { g_lmToExtFS = value; }
static UniversalProcPtr g_lmJStash = NULL;
UniversalProcPtr LMGetJStash(void) { return g_lmJStash; }
void LMSetJStash(UniversalProcPtr value) { g_lmJStash = value; }
static SInt16 g_lmCurApRefNum = 0;
SInt16 LMGetCurApRefNum(void) { return g_lmCurApRefNum; }
void LMSetCurApRefNum(SInt16 value) { g_lmCurApRefNum = value; }
static Ptr g_lmCurStackBase = NULL;
Ptr LMGetCurStackBase(void) { return g_lmCurStackBase; }
void LMSetCurStackBase(Ptr value) { g_lmCurStackBase = value; }
static SInt16 g_lmCurPageOption = 0;
SInt16 LMGetCurPageOption(void) { return g_lmCurPageOption; }
void LMSetCurPageOption(SInt16 value) { g_lmCurPageOption = value; }
static SInt16 g_lmPrintErr = 0;
SInt16 LMGetPrintErr(void) { return g_lmPrintErr; }
void LMSetPrintErr(SInt16 value) { g_lmPrintErr = value; }
static SInt32 g_lmOneOne = 0x00010001;
SInt32 LMGetOneOne(void) { return g_lmOneOne; }
void LMSetOneOne(SInt32 value) { g_lmOneOne = value; }
static SInt32 g_lmMinusOne = -1;
SInt32 LMGetMinusOne(void) { return g_lmMinusOne; }
void LMSetMinusOne(SInt32 value) { g_lmMinusOne = value; }
#endif

// The accessors the 64-bit CarbonCore has as well
static UInt8 g_lmTmpResLoad = 0;
UInt8 LMGetTmpResLoad(void) { return g_lmTmpResLoad; }
void LMSetTmpResLoad(UInt8 value) { g_lmTmpResLoad = value; }

#ifndef __LP64__
static Ptr g_lmDiskFormatingHFSDefaults = NULL;
Ptr LMGetDiskFormatingHFSDefaults(void) { return g_lmDiskFormatingHFSDefaults; }
void LMSetDiskFormatingHFSDefaults(Ptr value) { g_lmDiskFormatingHFSDefaults = value; }

#endif
static SInt16 g_lmSysFontSize = 0;
SInt16 LMGetSysFontSize(void) { return g_lmSysFontSize; }

#ifndef __LP64__
SInt16 LMGetSysFontFam(void) { return g_sysFontFam; }
#endif
