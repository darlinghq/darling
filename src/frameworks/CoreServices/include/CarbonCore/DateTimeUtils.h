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

#ifndef __LP64__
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
void DateToSeconds(const DateTimeRec* d, unsigned long* secs);
void SecondsToDate(unsigned long secs, DateTimeRec* d);
#endif

#ifdef __cplusplus
}

namespace Darling
{
	UTCDateTime time_tToUTC(time_t t);
}

#endif

#endif
