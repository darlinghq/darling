/* SPDX-License-Identifier: GPL-3.0-or-later */
// Number formatting from the Text Utilities (NumberFormatting.h in Apple's CarbonCore).
#ifndef _CarbonCore_NumberFormatting_H_
#define _CarbonCore_NumberFormatting_H_
#include <CoreServices/MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// The C string variant of NumToString: the decimal digits of the number and a terminating zero byte
void numtostring(long theNum, char* theString);

#if !__LP64__ || defined(CARBONCORE_IMPLEMENTATION)
void NumToString(long theNum, Str255 theString);
void StringToNum(ConstStr255Param theString, long* theNum);

// Formatted numbers (Inside Macintosh: Text, chapter 5, "Number Formatting"). The canonical record made from a format string is
// private: use it only with these calls.
typedef SInt16 FormatStatus;
enum {
	fFormatOK = 0, fBestGuess = 1, fOutOfSynch = 2, fSpuriousChars = 3, fMissingDelimiter = 4, fExtraDecimal = 5,
	fMissingLiteral = 6, fExtraExp = 7, fFormatOverflow = 8, fFormStrIsNAN = 9, fBadPartsTable = 10, fExtraPercent = 11,
	fExtraSeparator = 12, fEmptyFormatString = 13
};
// A record that is not one of StringToFormatRec's
enum { fBadFormat = fSpuriousChars };

struct NumFormatStringRec {
	UInt8 fLength;
	UInt8 fVersion;
	char data[254];
};
typedef struct NumFormatStringRec NumFormatStringRec;
typedef NumFormatStringRec NumFormatString;

typedef short TripleInt[3];

union WideChar {
	char a[2];
	short b;
};
typedef union WideChar WideChar;

struct WideCharArr {
	short size;   // the number of characters less one
	WideChar data[10];
};
typedef struct WideCharArr WideCharArr;

struct NumberParts {
	short version;
	WideChar data[31];
	WideCharArr pePlus;
	WideCharArr peMinus;
	WideCharArr peMinusPlus;
	WideCharArr altNumTable;
	char reserved[20];
};
typedef struct NumberParts NumberParts;
typedef NumberParts* NumberPartsPtr;

FormatStatus StringToFormatRec(ConstStr255Param inString, const NumberParts* partsTable, NumFormatStringRec* outString);
FormatStatus FormatRecToString(const NumFormatStringRec* myCanonical, const NumberParts* partsTable, Str255 outString,
	TripleInt positions);
FormatStatus StringToExtended(ConstStr255Param source, const NumFormatStringRec* myCanonical, const NumberParts* partsTable,
	extended80* x);
FormatStatus ExtendedToString(const extended80* x, const NumFormatStringRec* myCanonical, const NumberParts* partsTable,
	Str255 outString);
#endif

#ifdef __cplusplus
}
#endif

#endif
