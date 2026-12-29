/*
This file is part of Darling.

Copyright (C) 2012-2013 Lubos Dolezel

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

#ifndef DATETIMEUTILS_H
#define DATETIMEUTILS_H

#include <stdint.h>
#include <time.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/UTCUtils.h>
#include <CoreFoundation/CFDate.h>

#define UNIX_OFFSET 2082844800ll // 1970 - 1904
#define CF_OFFSET 3061152000ll // 2001 - 1904: "Seconds" is since 2001+

#ifdef __cplusplus
extern "C" {
#endif

// seconds since the start of 1904, local time
typedef SInt64 LongDateTime;

OSErr UCConvertUTCDateTimeToCFAbsoluteTime(const UTCDateTime* in, CFAbsoluteTime* out);
OSErr UCConvertSecondsToCFAbsoluteTime(uint32_t seconds, CFAbsoluteTime* out);
OSErr UCConvertLongDateTimeToCFAbsoluteTime(LongDateTime seconds, CFAbsoluteTime* out);
OSErr UCConvertCFAbsoluteTimeToUTCDateTime(CFAbsoluteTime in, UTCDateTimePtr out);
OSErr UCConvertCFAbsoluteTimeToSeconds(CFAbsoluteTime in, uint32_t* out);
OSErr UCConvertCFAbsoluteTimeToLongDateTime(CFAbsoluteTime in, LongDateTime* out);

// Seconds since 1.1.1904
void GetDateTime(unsigned long* secs);
UInt32 LMGetTime(void);

#if !__LP64__ || defined(CARBONCORE_IMPLEMENTATION)
// A date and time broken into fields; dayOfWeek is 1 for Sunday to 7 for Saturday.
struct DateTimeRec {
	short year;
	short month;
	short day;
	short hour;
	short minute;
	short second;
	short dayOfWeek;
};
typedef struct DateTimeRec DateTimeRec;

OSErr ReadDateTime(unsigned long* time);
void GetTime(DateTimeRec* d);
#if !__LP64__
OSErr SetDateTime(unsigned long time);
void SetTime(const DateTimeRec* d);
#endif
void DateToSeconds(const DateTimeRec* d, unsigned long* secs);
void SecondsToDate(unsigned long secs, DateTimeRec* d);

// A date with a 64-bit range. list holds era, year, month, day, hour, minute, second, day of week, day of year, week of year,
// pm and three reserved fields.
struct LongDateFields {
	short era;
	short year;
	short month;
	short day;
	short hour;
	short minute;
	short second;
	short dayOfWeek;
	short dayOfYear;
	short weekOfYear;
	short pm;
	short res1;
	short res2;
	short res3;
};
union LongDateRec {
	struct LongDateFields ld;
	short list[14];
};
typedef union LongDateRec LongDateRec;
#if !__LP64__
enum {
	smallDateBit = 31, validDateFields = -1, maxDateField = 10,
	eraMask = 1, yearMask = 2, monthMask = 4, dayMask = 8, hourMask = 16, minuteMask = 32,
	secondMask = 64, dayOfWeekMask = 128, dayOfYearMask = 256, weekOfYearMask = 512, pmMask = 1024
};
short ValidDate(const LongDateRec* vDate, long flags, LongDateTime* newSecs);
#endif

// Dates and times as text, in the formats of intlHandle (an 'itl0' record for the short date and the time, an 'itl1' record
// for the long and abbreviated dates), or with a NULL handle of resource 0 of that type, or of the United States
typedef SInt8 DateForm;
enum { shortDate = 0, longDate = 1, abbrevDate = 2 };
void DateString(long dateTime, DateForm longFlag, Str255 result, Handle intlHandle);
void IUDateString(long dateTime, DateForm longFlag, Str255 result);
void IUTimeString(long dateTime, Boolean wantSeconds, Str255 result);
void TimeString(long dateTime, Boolean wantSeconds, Str255 result, Handle intlHandle);
void LongDateString(const LongDateTime* dateTime, DateForm longFlag, Str255 result, Handle intlHandle);
void LongTimeString(const LongDateTime* dateTime, Boolean wantSeconds, Str255 result, Handle intlHandle);

// Fields beyond their range carry into the next unit, like DateToSeconds; the era is not used.
void LongDateToSeconds(const LongDateRec* lDate, LongDateTime* lSecs);
// The date of a number of seconds since 1 January 1904, with a negative number for the years before: the day of the week is 1 for
// Sunday, weekOfYear counts the weeks that begin on a Sunday with week 1 the one that holds 1 January, and pm is 1 from noon
void LongSecondsToDate(const LongDateTime* lSecs, LongDateRec* lDate);
// The cache of the date and time parsing calls: 512 bytes that the Script Manager keeps for the caller
struct DateCacheRecord {
	short hidden[256];
};
typedef struct DateCacheRecord DateCacheRecord;
typedef DateCacheRecord* DateCachePtr;
OSErr InitDateCache(DateCachePtr theCache);

// Parsing dates and times (Inside Macintosh: Text, chapter 5, "Converting Between Strings and Dates"). The result is a set of
// the bits below; a result with the fatalDateTime bit set gave no date or time.
typedef short String2DateStatus;
enum {
	fatalDateTime = 0x8000, longDateFound = 1, leftOverChars = 2, sepNotIntlSep = 4, fieldOrderNotIntl = 8,
	extraneousStrings = 16, tooManySeps = 32, sepNotConsistent = 64, tokenErr = 0x8100, cantReadUtilities = 0x8200,
	dateTimeNotFound = 0x8400, dateTimeInvalid = 0x8800
};
// lengthUsed receives the number of bytes of text read; StringToDate sets the date fields, StringToTime the time fields
String2DateStatus StringToDate(Ptr textPtr, long textLen, DateCachePtr theCache, long* lengthUsed, LongDateRec* dateTime);
String2DateStatus StringToTime(Ptr textPtr, long textLen, DateCachePtr theCache, long* lengthUsed, LongDateRec* dateTime);

typedef SInt8 LongDateField;
enum { eraField = 0, yearField = 1, monthField = 2, dayField = 3, hourField = 4, minuteField = 5, secondField = 6,
	dayOfWeekField = 7, dayOfYearField = 8, weekOfYearField = 9, pmField = 10 };
typedef SInt8 DateDelta;
typedef short ToggleResults;
enum { toggleUndefined = 0, toggleOK = 1, toggleBadField = 2, toggleBadDelta = 3, toggleBadChar = 4, toggleUnknown = 5,
	toggleBadNum = 6, toggleOutOfRange = 7 };
struct TogglePB {
	long togFlags;
	ResType amChars;
	ResType pmChars;
	long reserved[4];
};
typedef struct TogglePB TogglePB;
ToggleResults ToggleDate(LongDateTime* lSecs, LongDateField field, DateDelta delta, short ch, const TogglePB* params);
#endif

#ifdef __cplusplus
}

namespace Darling
{
	UTCDateTime time_tToUTC(time_t t);
}

#endif

#endif
