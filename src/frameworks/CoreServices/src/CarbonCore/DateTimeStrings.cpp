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

// Dates and times as strings (32-bit only): DateString, TimeString, LongDateString and LongTimeString. The formats come from a
// numeric-format record ('itl0', the short date and the time) or a long-date-format record ('itl1', the long and abbreviated
// dates): the one the caller passes, else resource 0 of that type in the resource chain, else the formats of the United States
// that the Roman script system has.
// Reference: Inside Macintosh: Text, chapter 5 (DateString, TimeString, LongDateString, LongTimeString) and appendix B (the
// numeric-format and long-date-format resources).

#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <stdio.h>
#include <string.h>

#if !__LP64__

namespace
{

// The offsets of the fields of the two records (Inside Macintosh: Text, appendix B)
enum
{
	kItl0Size = 32, kItl0DateOrder = 7, kItl0ShortDateFormat = 8, kItl0DateSeparator = 9, kItl0TimeCycle = 10, kItl0TimeFormat = 11,
	kItl0Morning = 12, kItl0Evening = 16, kItl0TimeSeparator = 20, kItl0Time1Suffix = 21, kItl0Time5Suffix = 25,

	kItl1Size = 330, kItl1Days = 0, kItl1Months = 112, kItl1SuppressDay = 304, kItl1Order = 305, kItl1DayLeadingZero = 306,
	kItl1AbbreviationLength = 307, kItl1Separators = 308,
};

// shrtDateFmt and timeFmt bits
enum { kDayLeadingZero = 32, kMonthLeadingZero = 64, kCentury = 128, kSecondLeadingZero = 32, kMinuteLeadingZero = 64,
	kHourLeadingZero = 128 };
enum { kTimeCycle24 = 0, kTimeCycleZero = 1 };
enum { kElementDay = 0, kElementWeekday = 1, kElementMonth = 2, kElementYear = 3 };

// The Roman script system's formats for the United States: 1/31/92, Friday, January 31, 1992, and 1:05:09 PM
struct DefaultFormats
{
	unsigned char itl0[kItl0Size];
	unsigned char itl1[kItl1Size];

	DefaultFormats()
	{
		static const char* const days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
		static const char* const months[] = { "January", "February", "March", "April", "May", "June", "July", "August",
			"September", "October", "November", "December" };

		memset(itl0, 0, sizeof(itl0));
		itl0[kItl0DateOrder] = 0;   // month, day, year
		itl0[kItl0ShortDateFormat] = 0;
		itl0[kItl0DateSeparator] = '/';
		itl0[kItl0TimeCycle] = 0xFF;   // 12 hours, noon and midnight as 12
		itl0[kItl0TimeFormat] = kSecondLeadingZero | kMinuteLeadingZero;
		memcpy(itl0 + kItl0Morning, " AM", 3);
		memcpy(itl0 + kItl0Evening, " PM", 3);
		itl0[kItl0TimeSeparator] = ':';

		memset(itl1, 0, sizeof(itl1));
		for (int i = 0; i < 7; i++)
			putName(itl1 + kItl1Days + 16 * i, days[i]);
		for (int i = 0; i < 12; i++)
			putName(itl1 + kItl1Months + 16 * i, months[i]);
		itl1[kItl1Order] = 0xFF;   // day name, month, day, year
		itl1[kItl1AbbreviationLength] = 3;
		memcpy(itl1 + kItl1Separators + 4, ", ", 2);
		memcpy(itl1 + kItl1Separators + 8, " ", 1);
		memcpy(itl1 + kItl1Separators + 12, ", ", 2);
	}

	static void putName(unsigned char* str15, const char* name)
	{
		str15[0] = (unsigned char) strlen(name);
		memcpy(str15 + 1, name, str15[0]);
	}
};

const DefaultFormats& defaults()
{
	static const DefaultFormats formats;
	return formats;
}

// The record of a handle, if it is at least size bytes long
const unsigned char* recordOf(Handle h, Size size)
{
	if (!h || !*h || GetHandleSize(h) < size)
		return nullptr;
	return (const unsigned char*) *h;
}

const unsigned char* formats(Handle intlParam, bool longForm)
{
	Size size = longForm ? kItl1Size : kItl0Size;

	if (intlParam)
		return recordOf(intlParam, size);
	if (const unsigned char* record = recordOf(GetResource(longForm ? 'itl1' : 'itl0', 0), size))
		return record;
	return longForm ? defaults().itl1 : defaults().itl0;
}

// A Pascal string being built
struct Builder
{
	unsigned char* out;

	void bytes(const unsigned char* s, size_t n)
	{
		if (out[0] + n > 255)
			n = 255 - out[0];
		memcpy(out + 1 + out[0], s, n);
		out[0] = (unsigned char) (out[0] + n);
	}
	void byte(unsigned char c) { bytes(&c, 1); }
	// A field of up to 4 bytes, padded with zero bytes
	void field4(const unsigned char* s)
	{
		size_t n = 0;
		while (n < 4 && s[n])
			n++;
		bytes(s, n);
	}
	void number(long long v, bool twoDigits)
	{
		char text[24];
		int n = snprintf(text, sizeof(text), twoDigits ? "%02lld" : "%lld", v);
		bytes((const unsigned char*) text, n > 0 ? (size_t) n : 0);
	}
	void name(const unsigned char* str15, bool abbreviate, unsigned char length)
	{
		size_t n = str15[0] > 15 ? 15 : str15[0];
		if (abbreviate && n > length)
			n = length;
		bytes(str15 + 1, n);
	}
};

struct Fields
{
	long long year;
	int month, day, weekday;   // weekday 1 is Sunday
	int hour, minute, second;
};

// The calendar fields of seconds since the start of 1904 (a Friday)
Fields fieldsOf(long long secs)
{
	Fields f;
	long long days = secs / 86400, rest = secs % 86400;

	if (rest < 0)
	{
		days--;
		rest += 86400;
	}
	// Days since 1 March of year 0 of the proleptic Gregorian calendar, then the year, month and day
	long long z = days + 695361;   // 1904-01-01 is day 695361 counted from 0000-03-01
	long long era = (z >= 0 ? z : z - 146096) / 146097;
	long long doe = z - era * 146097;
	long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	long long mp = (5 * doy + 2) / 153;

	f.day = (int) (doy - (153 * mp + 2) / 5 + 1);
	f.month = (int) (mp < 10 ? mp + 3 : mp - 9);
	f.year = yoe + era * 400 + (f.month <= 2);
	f.weekday = (int) (((days % 7) + 7 + 5) % 7) + 1;
	f.hour = (int) (rest / 3600);
	f.minute = (int) (rest % 3600 / 60);
	f.second = (int) (rest % 60);
	return f;
}

void putShortDate(const Fields& f, const unsigned char* itl0, Builder& b)
{
	static const unsigned char orders[6][3] = {
		{ kElementMonth, kElementDay, kElementYear }, { kElementDay, kElementMonth, kElementYear },
		{ kElementYear, kElementMonth, kElementDay }, { kElementMonth, kElementYear, kElementDay },
		{ kElementDay, kElementYear, kElementMonth }, { kElementYear, kElementDay, kElementMonth },
	};
	unsigned char format = itl0[kItl0ShortDateFormat], separator = itl0[kItl0DateSeparator];
	unsigned order = itl0[kItl0DateOrder] < 6 ? itl0[kItl0DateOrder] : 0;

	for (int i = 0; i < 3; i++)
	{
		if (i > 0 && separator)
			b.byte(separator);
		switch (orders[order][i])
		{
			case kElementMonth: b.number(f.month, format & kMonthLeadingZero); break;
			case kElementDay: b.number(f.day, format & kDayLeadingZero); break;
			default:
				if (format & kCentury)
					b.number(f.year, false);
				else
					b.number((f.year < 0 ? -f.year : f.year) % 100, true);
		}
	}
}

// The elements in the order of lngDateFmt (0: day name, day, month, year; 255: day name, month, day, year; else four 2-bit
// fields from the low bits), st0 first and the separator stN after the Nth element that is shown. suppressDay 255 leaves out
// the day name, other values leave out the elements of its bits (the day, the day name, the month, the year).
void putLongDate(const Fields& f, const unsigned char* itl1, bool abbreviate, Builder& b)
{
	unsigned char suppress = itl1[kItl1SuppressDay], format = itl1[kItl1Order], order[4];
	unsigned dropped = suppress == 0xFF ? 1u << kElementWeekday : suppress;

	if (format == 0)
	{
		order[0] = kElementWeekday; order[1] = kElementDay; order[2] = kElementMonth; order[3] = kElementYear;
	}
	else if (format == 0xFF)
	{
		order[0] = kElementWeekday; order[1] = kElementMonth; order[2] = kElementDay; order[3] = kElementYear;
	}
	else
	{
		for (int i = 0; i < 4; i++)
			order[i] = (unsigned char) ((format >> (2 * i)) & 3);
	}
	b.field4(itl1 + kItl1Separators);
	for (int i = 0; i < 4; i++)
	{
		if (dropped & (1u << order[i]))
			continue;
		switch (order[i])
		{
			case kElementWeekday:
				b.name(itl1 + kItl1Days + 16 * (f.weekday - 1), abbreviate, itl1[kItl1AbbreviationLength]);
				break;
			case kElementMonth:
				b.name(itl1 + kItl1Months + 16 * (f.month - 1), abbreviate, itl1[kItl1AbbreviationLength]);
				break;
			case kElementDay: b.number(f.day, itl1[kItl1DayLeadingZero] != 0); break;
			default: b.number(f.year, false); break;
		}
		b.field4(itl1 + kItl1Separators + 4 * (i + 1));
	}
}

void formatDate(long long secs, DateForm form, Str255 result, Handle intlParam)
{
	if (!result)
		return;
	result[0] = 0;
	if (form != shortDate && form != longDate && form != abbrevDate)
		return;

	const unsigned char* record = formats(intlParam, form != shortDate);
	Builder b = { result };

	if (!record)
		return;
	if (form == shortDate)
		putShortDate(fieldsOf(secs), record, b);
	else
		putLongDate(fieldsOf(secs), record, form == abbrevDate, b);
}

// timeCycle 0 counts 24 hours, 1 twelve with noon and midnight as 0, other values twelve with them as 12. The suffix is
// time1Suff or time5Suff in the 24-hour cycle, mornStr or eveStr in the others.
void formatTime(long long secs, Boolean wantSeconds, Str255 result, Handle intlParam)
{
	if (!result)
		return;
	result[0] = 0;

	const unsigned char* itl0 = formats(intlParam, false);
	Builder b = { result };

	if (!itl0)
		return;

	Fields f = fieldsOf(secs);
	unsigned char cycle = itl0[kItl0TimeCycle], format = itl0[kItl0TimeFormat], separator = itl0[kItl0TimeSeparator];
	bool evening = f.hour >= 12;
	int hour = cycle == kTimeCycle24 ? f.hour : (f.hour % 12 == 0 && cycle != kTimeCycleZero ? 12 : f.hour % 12);

	b.number(hour, format & kHourLeadingZero);
	if (separator)
		b.byte(separator);
	b.number(f.minute, format & kMinuteLeadingZero);
	if (wantSeconds)
	{
		if (separator)
			b.byte(separator);
		b.number(f.second, format & kSecondLeadingZero);
	}
	if (cycle == kTimeCycle24)
		b.field4(itl0 + (evening ? kItl0Time5Suffix : kItl0Time1Suffix));
	else
		b.field4(itl0 + (evening ? kItl0Evening : kItl0Morning));
}

} // namespace

// A date is a count of seconds read as unsigned: 1904 to 2040
void DateString(long dateTime, DateForm longFlag, Str255 result, Handle intlHandle)
{
	formatDate((unsigned long) (UInt32) dateTime, longFlag, result, intlHandle);
}

void TimeString(long dateTime, Boolean wantSeconds, Str255 result, Handle intlHandle)
{
	formatTime((unsigned long) (UInt32) dateTime, wantSeconds, result, intlHandle);
}

// IUDateString and IUTimeString (Inside Macintosh: Text, "International Utilities"): DateString and TimeString with the current
// international resources
void IUDateString(long dateTime, DateForm longFlag, Str255 result)
{
	DateString(dateTime, longFlag, result, NULL);
}

void IUTimeString(long dateTime, Boolean wantSeconds, Str255 result)
{
	TimeString(dateTime, wantSeconds, result, NULL);
}

void LongDateString(const LongDateTime* dateTime, DateForm longFlag, Str255 result, Handle intlHandle)
{
	if (!dateTime)
	{
		if (result)
			result[0] = 0;
		return;
	}
	formatDate(*dateTime, longFlag, result, intlHandle);
}

void LongTimeString(const LongDateTime* dateTime, Boolean wantSeconds, Str255 result, Handle intlHandle)
{
	if (!dateTime)
	{
		if (result)
			result[0] = 0;
		return;
	}
	formatTime(*dateTime, wantSeconds, result, intlHandle);
}

#endif
