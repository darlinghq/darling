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

#ifndef _CS_SCRIPT_H
#define _CS_SCRIPT_H
#include <CoreServices/MacTypes.h>
#include <CarbonCore/TextCommon.h>

#ifdef __cplusplus
extern "C" {
#endif

// Results GetScriptManagerVariable gives for a selector it does not know.
enum {
	smNotInstalled = 0,
	smBadVerb = -1,
	smBadScript = -2
};

// The results of CharacterType (the low nibble is the type, the next bits the class, and so on) and the targets of TransliterateText.
enum {
	smCharPunct = 0x0000,
	smCharAscii = 0x0001,
	smCharEuro = 0x0007,
	smPunctNormal = 0x0000,
	smPunctNumber = 0x0100,
	smPunctSymbol = 0x0200,
	smPunctBlank = 0x0300,
	smCharLeft = 0x0000,
	smCharRight = 0x2000,
	smCharLower = 0x0000,
	smCharUpper = 0x4000,
	smChar1byte = 0x0000,
	smChar2byte = 0x8000
};

enum {
	smTransAscii = 0,
	smTransNative = 1,
	smTransLower = 0x4000,
	smTransUpper = 0x8000,
	smMaskAscii = 1,
	smMaskNative = 2,
	smMaskAll = -1
};

// Script Manager variable selectors (deprecated).
enum {
	smVersion = 0,
	smMunged = 2,
	smEnabled = 4,
	smBidirect = 6,
	smFontForce = 8,
	smIntlForce = 10,
	smForced = 12,
	smDefault = 14,
	smPrint = 16,
	smSysScript = 18,
	smLastScript = 20,
	smKeyScript = 22,
	smSysRef = 24,
	smKeyCache = 26,
	smKeySwap = 28,
	smGenFlags = 30,
	smOverride = 32,
	smCharPortion = 34,
	smDoubleByte = 36,
	smKCHRCache = 38,
	smRegionCode = 40,
	smKeyDisableState = 42
};

// Region codes (verXxx) smRegionCode can return; the ones with a locale in the public header.
enum {
	verUS = 0,
	verFrance = 1,
	verBritain = 2,
	verGermany = 3,
	verItaly = 4,
	verNetherlands = 5,
	verFlemish = 6,
	verSweden = 7,
	verSpain = 8,
	verDenmark = 9,
	verPortugal = 10,
	verFrCanada = 11,
	verNorway = 12,
	verIsrael = 13,
	verJapan = 14,
	verAustralia = 15,
	verFinland = 17,
	verFrSwiss = 18,
	verGrSwiss = 19,
	verGreece = 20,
	verIceland = 21,
	verMalta = 22,
	verTurkey = 24,
	verItalianSwiss = 36,
	verRomania = 39,
	verLithuania = 41,
	verPoland = 42,
	verHungary = 43,
	verEstonia = 44,
	verLatvia = 45,
	verIran = 48,
	verRussia = 49,
	verKorea = 51,
	verChina = 52,
	verTaiwan = 53,
	verThailand = 54,
	verCzech = 56,
	verSlovak = 57,
	verUkraine = 62,
	verSlovenian = 66,
	verCroatia = 68,
	verBrazil = 71,
	verBulgaria = 72,
	verCatalonia = 73,
	verEngCanada = 82
};

long GetScriptManagerVariable(short selector);

// Script codes, and the kinds of byte CharacterByteType tells apart.
enum {
	smSystemScript = -1,
	smRoman = 0,
	smJapanese = 1,
	smTradChinese = 2,
	smKorean = 3,
	smSimpChinese = 25
};

enum {
	smSingleByte = 0,
	smFirstByte = -1,
	smLastByte = 1,
	smMiddleByte = 2
};

Boolean IsMetric(void);

#if !__LP64__ || defined(CARBONCORE_IMPLEMENTATION)
typedef char CharByteTable[256];
struct ScriptRunStatus
{
	SInt8 script;
	SInt8 variant;
};
enum {
	tokenIntl = 4,
	tokenEmpty = -1
};
enum {
	tokenUnknown = 0,
	tokenWhite = 1,
	tokenLeftLit = 2,
	tokenRightLit = 3,
	tokenAlpha = 4,
	tokenNumeric = 5,
	tokenNewLine = 6,
	tokenLeftComment = 7,
	tokenRightComment = 8,
	tokenLiteral = 9,
	tokenEscape = 10,
	tokenAltNum = 11,
	tokenRealNum = 12,
	tokenAltReal = 13,
	tokenReserve1 = 14,
	tokenReserve2 = 15,
	tokenLeftParen = 16,
	tokenRightParen = 17,
	tokenLeftBracket = 18,
	tokenRightBracket = 19
};
enum {
	tokenLeftCurly = 20,
	tokenRightCurly = 21,
	tokenLeftEnclose = 22,
	tokenRightEnclose = 23,
	tokenPlus = 24,
	tokenMinus = 25,
	tokenAsterisk = 26,
	tokenDivide = 27,
	tokenPlusMinus = 28,
	tokenSlash = 29,
	tokenBackSlash = 30,
	tokenLess = 31,
	tokenGreat = 32,
	tokenEqual = 33,
	tokenLessEqual2 = 34,
	tokenLessEqual1 = 35,
	tokenGreatEqual2 = 36,
	tokenGreatEqual1 = 37,
	token2Equal = 38,
	tokenColonEqual = 39
};
enum {
	tokenNotEqual = 40,
	tokenLessGreat = 41,
	tokenExclamEqual = 42,
	tokenExclam = 43,
	tokenTilde = 44,
	tokenComma = 45,
	tokenPeriod = 46,
	tokenLeft2Quote = 47,
	tokenRight2Quote = 48,
	tokenLeft1Quote = 49,
	tokenRight1Quote = 50,
	token2Quote = 51,
	token1Quote = 52,
	tokenSemicolon = 53,
	tokenPercent = 54,
	tokenCaret = 55,
	tokenUnderline = 56,
	tokenAmpersand = 57,
	tokenAtSign = 58,
	tokenBar = 59
};
enum {
	tokenQuestion = 60,
	tokenPi = 61,
	tokenRoot = 62,
	tokenSigma = 63,
	tokenIntegral = 64,
	tokenMicro = 65,
	tokenCapPi = 66,
	tokenInfinity = 67,
	tokenColon = 68,
	tokenHash = 69,
	tokenDollar = 70,
	tokenNoBreakSpace = 71,
	tokenFraction = 72,
	tokenIntlCurrency = 73,
	tokenLeftSingGuillemet = 74,
	tokenRightSingGuillemet = 75,
	tokenPerThousand = 76,
	tokenEllipsis = 77,
	tokenCenterDot = 78,
	tokenNil = 127
};
enum {
	delimPad = -2,
	tokenTilda = 44,
	tokenCarat = 55
};
enum { tokenOK = 0, tokenOverflow = 1, stringOverflow = 2, badDelim = 3, badEnding = 4, crash = 5 };
typedef SInt8 TokenResults;
typedef short ScriptTokenType;
typedef ScriptTokenType DelimType[2];
typedef ScriptTokenType CommentType[4];

#pragma pack(push, 2)
typedef struct TokenRec {
	ScriptTokenType theToken;
	Ptr position;
	long length;
	StringPtr stringPosition;
} TokenRec, *TokenRecPtr;

typedef struct TokenBlock {
	Ptr source;
	long sourceLength;
	Ptr tokenList;
	long tokenLength, tokenCount;
	Ptr stringList;
	long stringLength, stringCount;
	Boolean doString, doAppend, doAlphanumeric, doNest;
	DelimType leftDelims, rightDelims;
	CommentType leftComment, rightComment;
	ScriptTokenType escapeCode, decimalCode;
	Handle itlResource;
	long reserved[8];
} TokenBlock, *TokenBlockPtr;
#pragma pack(pop)

TokenResults IntlTokenize(TokenBlockPtr tokenParam);

typedef struct ScriptRunStatus ScriptRunStatus;
short CharacterByteType(Ptr textBuf, short textOffset, ScriptCode script);
short GetSysDirection(void);
short FontScript(void);
short CharacterType(Ptr textBuf, short textOffset, ScriptCode script);
Boolean FillParseTable(CharByteTable table, ScriptCode script);
ScriptRunStatus FindScriptRun(Ptr textPtr, long textLen, long* lenUsedp);
short TransliterateText(Handle srcHandle, Handle dstHandle, short target, long srcMask, ScriptCode script);
short Transliterate(Handle srcHandle, Handle dstHandle, short target, long srcMask);
void SetSysDirection(short newDirection);
short IntlScript(void);
Handle GetIntlResource(short id);
// Nothing is cached, so there is nothing to clear
void ClearIntlResourceCache(void);
// The word-break and token tables of 'itl2' and 'itl4': Darling has none for CarbonCore, so the handle is NULL, the offset and length 0
void GetIntlResourceTable(ScriptCode script, short tableCode, Handle* itlHandle, long* offset, long* length);
// The metricSys byte of the 'itl0' resource in use
void KeyScript(short code);
#endif
// In the 64-bit CarbonCore as well, although the header of Apple hides them there
short FontToScript(short fontNumber);
long GetScriptVariable(short script, short selector);
// The Script Manager variables a program sets (see the quirk notes in Script.cpp)
OSErr SetScriptVariable(short script, short selector, long param);
OSErr SetScriptManagerVariable(short selector, long param);
// Script codes and text encodings (the base encodings up to 32 are the Mac scripts); paramErr for another encoding
OSStatus GetScriptInfoFromTextEncoding(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID);
OSStatus GetTextEncodingFromScriptInfo(ScriptCode iTextScriptID, LangCode iTextLanguageID, RegionCode iTextRegionID, TextEncoding* oEncoding);
OSStatus RevertTextEncodingToScriptInfo(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID, Str255 oTextFontname);

#ifdef __cplusplus
}
#endif

#endif
