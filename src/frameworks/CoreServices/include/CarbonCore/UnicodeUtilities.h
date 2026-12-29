/*
This file is part of Darling.

Copyright (C) 2013 Lubos Dolezel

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

#ifndef UNICODEUTILITIES_H
#define UNICODEUTILITIES_H
#include "MacTypes.h"
#include "MacLocales.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* CollatorRef;
enum //: uint32_t
{
	kUCCollateComposeInsensitiveMask = 0x2,
	kUCCollateWidthInsensitiveMask = 0x4,
	kUCCollateCaseInsensitiveMask = 0x8,
	kUCCollateDiacritInsensitiveMask = 0x10,
	kUCCollatePunctuationSignificantMask = 0x8000,
	kUCCollateDigitsOverrideMask = 0x10000,
	kUCCollateDigitsAsNumberMask = 0x20000
};

 
OSStatus UCCreateCollator(LocaleRef locale, LocaleOperationVariant opVariant, uint32_t options, CollatorRef* collator);

OSStatus UCGetCollationKey(CollatorRef collator, const UniChar * text, unsigned long textlen, unsigned long maxKeySize, unsigned long* actualKeySize, uint32_t* collationKey);

OSStatus UCCompareCollationKeys(const uint32_t* key1, unsigned long key1len, const uint32_t* key2, unsigned long key2len, Boolean* equiv, int32_t* order);

OSStatus UCCompareText(CollatorRef collator, const UniChar* text1, unsigned long text1len, const UniChar* text2, unsigned long text2len, Boolean* equiv, int32_t* order);

OSStatus UCDisposeCollator(CollatorRef* collator);

OSStatus UCCompareTextDefault(uint32_t options, const UniChar* text1, unsigned long text1len, const UniChar* text2, unsigned long text2len, Boolean* equiv, int32_t* order);

OSStatus UCCompareTextNoLocale(uint32_t options, const UniChar* text1, unsigned long text1len, const UniChar* text2, unsigned long text2len, Boolean* equiv, int32_t* order);

typedef UInt16 UCKeyOutput;
typedef UInt16 UCKeyCharSeq;

enum {
  kUCKeyLayoutHeaderFormat      = 0x1002,
  kUCKeyLayoutFeatureInfoFormat = 0x2001,
  kUCKeyModifiersToTableNumFormat = 0x3001,
  kUCKeyToCharTableIndexFormat  = 0x4001,
  kUCKeyStateRecordsIndexFormat = 0x5001,
  kUCKeyStateTerminatorsFormat  = 0x6001,
  kUCKeySequenceDataIndexFormat = 0x7001
};

// A state record maps the pending dead-key state to an output. If the state is zero, the record
// gives stateZeroCharData and moves to stateZeroNextState. Otherwise a matching entry in
// stateEntryData gives its character and next state; with no matching entry the state terminator
// is given, followed by stateZeroCharData, and the state becomes stateZeroNextState.
struct UCKeyStateRecord {
  UCKeyCharSeq        stateZeroCharData;
  UInt16              stateZeroNextState;
  UInt16              stateEntryCount;
  UInt16              stateEntryFormat;
  UInt32              stateEntryData[1];
};
typedef struct UCKeyStateRecord         UCKeyStateRecord;

enum {
  kUCKeyStateEntryTerminalFormat = 0x0001,
  kUCKeyStateEntryRangeFormat   = 0x0002
};

struct UCKeyStateEntryTerminal {
  UInt16              curState;
  UCKeyCharSeq        charData;
};
typedef struct UCKeyStateEntryTerminal  UCKeyStateEntryTerminal;

struct UCKeyStateEntryRange {
  UInt16              curStateStart;
  UInt8               curStateRange;
  UInt8               deltaMultiplier;
  UCKeyCharSeq        charData;
  UInt16              nextState;
};
typedef struct UCKeyStateEntryRange     UCKeyStateEntryRange;

struct UCKeyboardTypeHeader {
  UInt32              keyboardTypeFirst;
  UInt32              keyboardTypeLast;
  UInt32              keyModifiersToTableNumOffset;
  UInt32              keyToCharTableIndexOffset;
  UInt32              keyStateRecordsIndexOffset;
  UInt32              keyStateTerminatorsOffset;
  UInt32              keySequenceDataIndexOffset;
};
typedef struct UCKeyboardTypeHeader     UCKeyboardTypeHeader;
struct UCKeyboardLayout {
  UInt16              keyLayoutHeaderFormat;
  UInt16              keyLayoutDataVersion;
  UInt32              keyLayoutFeatureInfoOffset;
  UInt32              keyboardTypeCount;
  UCKeyboardTypeHeader  keyboardTypeList[1];
};
typedef struct UCKeyboardLayout         UCKeyboardLayout;

struct UCKeyLayoutFeatureInfo {
  UInt16              keyLayoutFeatureInfoFormat;
  UInt16              reserved;
  UInt32              maxOutputStringLength;
};
typedef struct UCKeyLayoutFeatureInfo   UCKeyLayoutFeatureInfo;

struct UCKeyModifiersToTableNum {
  UInt16              keyModifiersToTableNumFormat;
  UInt16              defaultTableNum;
  UInt32              modifiersCount;
  UInt8               tableNum[1];
};
typedef struct UCKeyModifiersToTableNum UCKeyModifiersToTableNum;

struct UCKeyToCharTableIndex {
  UInt16              keyToCharTableIndexFormat;
  UInt16              keyToCharTableSize;
  UInt32              keyToCharTableCount;
  UInt32              keyToCharTableOffsets[1];
};
typedef struct UCKeyToCharTableIndex    UCKeyToCharTableIndex;

struct UCKeyStateRecordsIndex {
  UInt16              keyStateRecordsIndexFormat;
  UInt16              keyStateRecordCount;
  UInt32              keyStateRecordOffsets[1];
};
typedef struct UCKeyStateRecordsIndex   UCKeyStateRecordsIndex;

struct UCKeyStateTerminators {
  UInt16              keyStateTerminatorsFormat;
  UInt16              keyStateTerminatorCount;
  UCKeyCharSeq        keyStateTerminators[1];
};
typedef struct UCKeyStateTerminators    UCKeyStateTerminators;

struct UCKeySequenceDataIndex {
  UInt16              keySequenceDataIndexFormat;
  UInt16              charSequenceCount;
  UInt16              charSequenceOffsets[1];
};
typedef struct UCKeySequenceDataIndex   UCKeySequenceDataIndex;

enum {
  kUCKeyOutputStateIndexMask    = 0x4000,
  kUCKeyOutputSequenceIndexMask = 0x8000,
  kUCKeyOutputTestForIndexMask  = 0xC000,
  kUCKeyOutputGetIndexMask      = 0x3FFF
};

enum {
  kUCKeyActionDown    = 0,
  kUCKeyActionUp      = 1,
  kUCKeyActionAutoKey = 2,
  kUCKeyActionDisplay = 3
};

enum {
  kUCKeyTranslateNoDeadKeysBit  = 0
};

enum {
  kUCKeyTranslateNoDeadKeysMask = 1L << kUCKeyTranslateNoDeadKeysBit
};

extern OSStatus  UCKeyTranslate(
  const UCKeyboardLayout *  keyLayoutPtr,
  UInt16                    virtualKeyCode,
  UInt16                    keyAction,
  UInt32                    modifierKeyState,
  UInt32                    keyboardType,
  OptionBits                keyTranslateOptions,
  UInt32 *                  deadKeyState,
  UniCharCount              maxStringLength,
  UniCharCount *            actualStringLength,
  UniChar                   unicodeString[]);

// Unicode type select: the keystrokes typed in a list are buffered, and the item that the buffer is closest to is found
typedef struct OpaqueUCTypeSelectRef* UCTypeSelectRef;
typedef UInt16 UCTypeSelectOptions;
enum {
	kUCTSOptionsNoneMask = 0,
	kUCTSOptionsReleaseStringMask = 1,
	kUCTSOptionsDataIsOrderedMask = 2
};
enum {
	kUCTypeSelectMaxListSize = (UInt32) 0xFFFFFFFF
};
typedef Boolean (*IndexToUCStringProcPtr)(UInt32 index, void* listDataPtr, void* refcon, CFStringRef* outString, UCTypeSelectOptions* tsOptions);
typedef IndexToUCStringProcPtr IndexToUCStringUPP;
#if !__LP64__
IndexToUCStringUPP NewIndexToUCStringUPP(IndexToUCStringProcPtr userRoutine);
void DisposeIndexToUCStringUPP(IndexToUCStringUPP userUPP);
Boolean InvokeIndexToUCStringUPP(UInt32 index, void* listDataPtr, void* refcon, CFStringRef* outString,
	UCTypeSelectOptions* tsOptions, IndexToUCStringUPP userUPP);
#endif

OSStatus UCTypeSelectCreateSelector(LocaleRef locale, LocaleOperationVariant opVariant, uint32_t options, UCTypeSelectRef* newSelector);
OSStatus UCTypeSelectFlushSelectorData(UCTypeSelectRef ref);
OSStatus UCTypeSelectReleaseSelector(UCTypeSelectRef* ref);
Boolean UCTypeSelectWouldResetBuffer(UCTypeSelectRef inRef, CFStringRef inText, double inEventTime);
OSStatus UCTypeSelectAddKeyToSelector(UCTypeSelectRef inRef, CFStringRef inText, double inEventTime, Boolean* updateFlag);
OSStatus UCTypeSelectFindItem(UCTypeSelectRef ref, UInt32 listSize, void* listDataPtr, void* refcon, IndexToUCStringUPP userUPP, UInt32* closestItem);

typedef SInt32 UCTypeSelectCompareResult;
typedef UInt16 UCTSWalkDirection;
enum { kUCTSDirectionNext = 0, kUCTSDirectionPrevious = 1 };

OSStatus UCTypeSelectCompare(UCTypeSelectRef ref, CFStringRef inText, UCTypeSelectCompareResult* result);
OSStatus UCTypeSelectWalkList(UCTypeSelectRef ref, CFStringRef currSelect, UCTSWalkDirection direction, UInt32 listSize,
	void* listDataPtr, void* refcon, IndexToUCStringUPP userUPP, UInt32* closestItem);

// Text boundaries (deprecated since Mac OS X 10.6)
typedef struct OpaqueTextBreakLocatorRef* TextBreakLocatorRef;
typedef UInt32 UCTextBreakType;
enum {
	kUCTextBreakCharMask = 1L << 0,
	kUCTextBreakClusterMask = 1L << 2,
	kUCTextBreakWordMask = 1L << 4,
	kUCTextBreakLineMask = 1L << 6,
	kUCTextBreakParagraphMask = 1L << 8
};
typedef UInt32 UCTextBreakOptions;
enum {
	kUCTextBreakLeadingEdgeMask = 1L << 0,
	kUCTextBreakGoBackwardsMask = 1L << 1,
	kUCTextBreakIterateMask = 1L << 2
};
typedef UInt32 UniCharArrayOffset;

OSStatus UCCreateTextBreakLocator(LocaleRef locale, LocaleOperationVariant opVariant, UCTextBreakType breakTypes, TextBreakLocatorRef* breakRef);
OSStatus UCFindTextBreak(TextBreakLocatorRef breakRef, UCTextBreakType breakType, UCTextBreakOptions options, const UniChar* textPtr, UniCharCount textLength, UniCharArrayOffset startOffset, UniCharArrayOffset* breakOffset);
OSStatus UCDisposeTextBreakLocator(TextBreakLocatorRef* breakRef);


#ifdef __cplusplus
}
#endif

#endif
