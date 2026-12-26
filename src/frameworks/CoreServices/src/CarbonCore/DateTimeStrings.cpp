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
// StringToDate, StringToTime and ToggleDate read the same records.
// Reference: Inside Macintosh: Text, chapter 5 (DateString, TimeString, LongDateString, LongTimeString, StringToDate,
// StringToTime, ToggleDate) and appendix B (the numeric-format and long-date-format resources).

// The headers hide from 64-bit programs much of what is implemented here and exported to them as well
#define CARBONCORE_IMPLEMENTATION

#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Script.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>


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
		// The number formats of the record (decimal point, thousands and list separators, currency symbol and format)
		itl0[0] = '.';
		itl0[1] = ',';
		itl0[2] = ';';
		itl0[3] = '$';
		itl0[6] = 0xD0;   // currency: leading zero, trailing zero, minus sign and symbol first, as on macOS 10.14.4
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

// ---- Parsing

struct Token
{
	enum Kind { number, word, separator } kind;
	const unsigned char* text;
	long start, length;
	long value;
};

// The next token at or after position at; false at the end of the text
bool nextToken(const unsigned char* text, long len, long at, Token* t)
{
	while (at < len && (text[at] == ' ' || text[at] == '\t'))
		at++;
	if (at >= len)
		return false;

	auto isDigit = [](unsigned char c) { return c >= '0' && c <= '9'; };
	auto isLetter = [](unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80; };

	t->start = at;
	t->text = text + at;
	t->value = 0;
	long end = at;
	if (isDigit(text[at]))
	{
		t->kind = Token::number;
		while (end < len && isDigit(text[end]))
		{
			if (t->value < 1000000)
				t->value = t->value * 10 + (text[end] - '0');
			end++;
		}
	}
	else if (isLetter(text[at]))
	{
		t->kind = Token::word;
		while (end < len && isLetter(text[end]))
			end++;
	}
	else
	{
		t->kind = Token::separator;
		end = at + 1;
	}
	t->length = end - at;
	return true;
}

bool sameWord(const unsigned char* a, const unsigned char* b, long n)
{
	for (long i = 0; i < n; i++)
		if (tolower(a[i]) != tolower(b[i]))
			return false;
	return true;
}

// The index (from 1) of the name of the 15-character strings that the word is, in full or abbreviated; 0 if none
int nameIndex(const Token& t, const unsigned char* names, int count, unsigned abbreviation)
{
	for (int i = 0; i < count; i++)
	{
		const unsigned char* name = names + 16 * i;
		long n = name[0] > 15 ? 15 : name[0];

		if ((t.length == n || (abbreviation && t.length == (long) abbreviation && t.length < n)) && sameWord(t.text, name + 1, t.length))
			return i + 1;
	}
	return 0;
}

int daysInMonth(long year, int month)
{
	static const int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
	return month == 2 && leap ? 29 : days[month - 1];
}

// A year of two digits is in the current century, or the one next to it when the current year is near the end of a century
long fullYear(const Token& t)
{
	if (t.length > 2)
		return t.value;

	DateTimeRec now;
	GetTime(&now);
	long century = now.year / 100 * 100, current = now.year % 100;

	if (current <= 10 && t.value > 90)
		century -= 100;
	else if (current >= 90 && t.value <= 10)
		century += 100;
	return century + t.value;
}

void setDate(LongDateRec* d, long year, int month, int day)
{
	LongDateTime secs;
	LongDateRec full = {};

	full.ld.year = (short) year;
	full.ld.month = (short) month;
	full.ld.day = (short) day;
	LongDateToSeconds(&full, &secs);
	LongSecondsToDate(&secs, &full);
	d->ld.era = 0;
	d->ld.year = (short) year;
	d->ld.month = (short) month;
	d->ld.day = (short) day;
	d->ld.dayOfWeek = full.ld.dayOfWeek;
	d->ld.dayOfYear = full.ld.dayOfYear;
}

String2DateStatus finish(String2DateStatus status, long used, long len, long* lengthUsed)
{
	if (used < len)
		status |= leftOverChars;
	if (lengthUsed)
		*lengthUsed = used;
	return status;
}

// Three (or, without a year, two) numbers with separators, in the order of the numeric-format record
String2DateStatus numericDate(const unsigned char* text, long len, const unsigned char* itl0, long* lengthUsed,
	LongDateRec* d)
{
	Token numbers[3], t;
	int count = 0;
	unsigned char separators[2] = { 0, 0 };
	String2DateStatus status = 0;
	long at = 0, used = 0;

	while (count < 3 && nextToken(text, len, at, &t) && t.kind == Token::number)
	{
		numbers[count++] = t;
		used = t.start + t.length;
		Token sep, next;
		if (count == 3 || !nextToken(text, len, used, &sep) || sep.kind != Token::separator
			|| !nextToken(text, len, sep.start + 1, &next) || next.kind != Token::number)
			break;
		separators[count - 1] = sep.text[0];
		at = sep.start + 1;
	}
	if (count < 2)
		return dateTimeNotFound;

	for (int i = 0; i < count - 1; i++)
		if (separators[i] != itl0[kItl0DateSeparator])
			status |= sepNotIntlSep;
	if (count == 3 && separators[0] != separators[1])
		status |= sepNotConsistent;

	static const char orders[6][4] = { "mdy", "dmy", "ymd", "myd", "dym", "ydm" };
	const char* order = orders[itl0[kItl0DateOrder] < 6 ? itl0[kItl0DateOrder] : 0];
	int month = 0, day = 0;
	long year = 0;
	int k = 0;
	const Token* yearToken = nullptr;

	if (count == 3 && numbers[0].length > 2 && order[0] != 'y')
	{
		order = "ymd";
		status |= fieldOrderNotIntl;
	}
	for (int i = 0; i < 3; i++)
	{
		if (order[i] == 'y' && count < 3)
			continue;
		const Token& n = numbers[k++];
		if (order[i] == 'm')
			month = (int) n.value;
		else if (order[i] == 'd')
			day = (int) n.value;
		else
			yearToken = &n;
	}
	if (yearToken)
		year = fullYear(*yearToken);
	else
	{
		DateTimeRec now;
		GetTime(&now);
		year = now.year;
	}
	if (month > 12 && day >= 1 && day <= 12)
	{
		int swap = month;
		month = day;
		day = swap;
		status |= fieldOrderNotIntl;
	}
	if (month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month) || year > 32767)
		return dateTimeInvalid;
	setDate(d, year, month, day);
	return finish(status, used, len, lengthUsed);
}

// A month name with a day and a year, the day name first or not
String2DateStatus namedDate(const unsigned char* text, long len, const unsigned char* itl1, long* lengthUsed, LongDateRec* d)
{
	Token t;
	long at = 0, used = 0, year = -1;
	int month = 0, day = 0;
	String2DateStatus status = longDateFound;

	while (nextToken(text, len, at, &t) && (!month || !day || year < 0))
	{
		at = t.start + t.length;
		if (t.kind == Token::word)
		{
			int m = nameIndex(t, itl1 + kItl1Months, 12, itl1[kItl1AbbreviationLength]);
			if (m && !month)
				month = m;
			else if (!nameIndex(t, itl1 + kItl1Days, 7, itl1[kItl1AbbreviationLength]))
			{
				if (!month && !day)
					return dateTimeNotFound;
				status |= extraneousStrings;
				continue;
			}
		}
		else if (t.kind == Token::number)
		{
			if (!day && t.length <= 2)
				day = (int) t.value;
			else if (year < 0)
				year = fullYear(t);
			else
				break;
		}
		else
			continue;
		used = at;
	}
	if (!month || !day)
		return dateTimeNotFound;
	if (year < 0)
	{
		DateTimeRec now;
		GetTime(&now);
		year = now.year;
	}
	if (day < 1 || day > daysInMonth(year, month) || year > 32767)
		return dateTimeInvalid;
	setDate(d, year, month, day);
	return finish(status, used, len, lengthUsed);
}

// Whether the word at the token is the morning or evening string of the record (without its spaces)
bool suffixIs(const Token& t, const unsigned char* field4)
{
	unsigned char name[4];
	long n = 0;

	for (int i = 0; i < 4 && field4[i]; i++)
		if (field4[i] != ' ')
			name[n++] = field4[i];
	return n > 0 && t.length == n && sameWord(t.text, name, n);
}

} // namespace

#if !__LP64__
String2DateStatus StringToDate(Ptr textPtr, long textLen, DateCachePtr theCache, long* lengthUsed, LongDateRec* dateTime)
{
	(void) theCache;
	if (lengthUsed)
		*lengthUsed = 0;
	if (!textPtr || !dateTime || textLen <= 0)
		return dateTimeNotFound;

	const unsigned char* text = (const unsigned char*) textPtr;
	const unsigned char* itl0 = formats(NULL, false);
	const unsigned char* itl1 = formats(NULL, true);
	Token first;

	if (!itl0 || !itl1)
		return (String2DateStatus) cantReadUtilities;
	if (!nextToken(text, textLen, 0, &first))
		return dateTimeNotFound;
	if (first.kind == Token::number)
	{
		Token sep;
		// "22 December 2026" starts with a number too
		if (nextToken(text, textLen, first.start + first.length, &sep) && sep.kind == Token::word)
			return namedDate(text, textLen, itl1, lengthUsed, dateTime);
		return numericDate(text, textLen, itl0, lengthUsed, dateTime);
	}
	return namedDate(text, textLen, itl1, lengthUsed, dateTime);
}

String2DateStatus StringToTime(Ptr textPtr, long textLen, DateCachePtr theCache, long* lengthUsed, LongDateRec* dateTime)
{
	(void) theCache;
	if (lengthUsed)
		*lengthUsed = 0;
	if (!textPtr || !dateTime || textLen <= 0)
		return dateTimeNotFound;

	const unsigned char* text = (const unsigned char*) textPtr;
	const unsigned char* itl0 = formats(NULL, false);
	Token t;
	long values[3] = { 0, 0, 0 };
	long used = 0, at = 0;
	int count = 0;
	String2DateStatus status = 0;

	if (!itl0)
		return (String2DateStatus) cantReadUtilities;
	while (count < 3 && nextToken(text, textLen, at, &t) && t.kind == Token::number)
	{
		values[count++] = t.value;
		used = t.start + t.length;
		Token sep, next;
		if (count == 3 || !nextToken(text, textLen, used, &sep) || sep.kind != Token::separator
			|| !nextToken(text, textLen, sep.start + 1, &next) || next.kind != Token::number)
			break;
		if (sep.text[0] != itl0[kItl0TimeSeparator])
		{
			// a date separator is not a time
			if (sep.text[0] == itl0[kItl0DateSeparator])
				return dateTimeNotFound;
			status |= sepNotIntlSep;
		}
		at = sep.start + 1;
	}
	if (count == 0)
		return dateTimeNotFound;

	int half = -1;   // 0 morning, 1 evening
	if (nextToken(text, textLen, used, &t) && t.kind == Token::word)
	{
		if (suffixIs(t, itl0 + kItl0Morning))
			half = 0;
		else if (suffixIs(t, itl0 + kItl0Evening))
			half = 1;
		if (half >= 0)
			used = t.start + t.length;
	}
	if (count < 2 && half < 0)
		return dateTimeNotFound;

	long hour = values[0];
	if (half >= 0)
	{
		if (hour > 12)
			return dateTimeInvalid;
		hour = hour % 12 + (half ? 12 : 0);
	}
	if (hour > 23 || values[1] > 59 || values[2] > 59)
		return dateTimeInvalid;
	dateTime->ld.hour = (short) hour;
	dateTime->ld.minute = (short) values[1];
	dateTime->ld.second = (short) values[2];
	dateTime->ld.pm = hour >= 12;
	return finish(status, used, textLen, lengthUsed);
}

// delta -1 or 1 steps the field, wrapping within its range; with delta 0 a digit is typed into the field and, for the
// morning/evening field, a letter picks the half of the day
ToggleResults ToggleDate(LongDateTime* lSecs, LongDateField field, DateDelta delta, short ch, const TogglePB* params)
{
	if (!lSecs)
		return toggleUndefined;
	if (delta < -1 || delta > 1)
		return toggleBadDelta;

	LongDateRec d;
	LongSecondsToDate(lSecs, &d);

	long value, low, high;
	short* target;

	switch (field)
	{
		case yearField: target = &d.ld.year; low = 1; high = 32767; break;
		case monthField: target = &d.ld.month; low = 1; high = 12; break;
		case dayField: target = &d.ld.day; low = 1; high = daysInMonth(d.ld.year, d.ld.month); break;
		case hourField: target = &d.ld.hour; low = 0; high = 23; break;
		case minuteField: target = &d.ld.minute; low = 0; high = 59; break;
		case secondField: target = &d.ld.second; low = 0; high = 59; break;
		case pmField: target = &d.ld.pm; low = 0; high = 1; break;
		default: return toggleBadField;
	}
	value = *target;

	if (delta != 0)
	{
		value += delta;
		if (value > high)
			value = low;
		else if (value < low)
			value = high;
	}
	else if (ch >= '0' && ch <= '9' && field != pmField)
	{
		long typed = (value % (field == yearField ? 1000 : 10)) * 10 + (ch - '0');
		if (typed < low || typed > high)
			typed = ch - '0';
		if (typed < low || typed > high)
			return toggleOutOfRange;
		value = typed;
	}
	else if (field == pmField)
	{
		unsigned char am = params && params->amChars ? (unsigned char) (params->amChars >> 24) : 'a';
		unsigned char pm = params && params->pmChars ? (unsigned char) (params->pmChars >> 24) : 'p';

		if (tolower(ch & 0xFF) == tolower(am))
			value = 0;
		else if (tolower(ch & 0xFF) == tolower(pm))
			value = 1;
		else
			return toggleBadChar;
	}
	else
		return toggleBadChar;

	if (field == pmField)
		d.ld.hour = (short) (d.ld.hour % 12 + (value ? 12 : 0));
	else
		*target = (short) value;
	// a month or year change keeps the day within the month
	if (d.ld.day > daysInMonth(d.ld.year, d.ld.month))
		d.ld.day = (short) daysInMonth(d.ld.year, d.ld.month);
	LongDateToSeconds(&d, lSecs);
	return toggleOK;
}
#endif

// GetIntlResource (Inside Macintosh: Text, "International Resources"): the numeric-format ('itl0', ID 0) or long-date-format
// ('itl1', ID 1) resource in use, that of the resource chain else the one with the formats DateString uses. Other IDs have no
// data here and give NULL. The handle of the built-in formats is kept and shared, as a resource's would be.
extern "C" Handle GetIntlResource(short id)
{
	static Handle builtIn[2];

	if (id != 0 && id != 1)
		return NULL;
	if (Handle resource = GetResource(id ? 'itl1' : 'itl0', 0))
		return resource;
	if (!builtIn[id])
		PtrToHand(id ? defaults().itl1 : defaults().itl0, &builtIn[id], id ? kItl1Size : kItl0Size);
	return builtIn[id];
}

#if !__LP64__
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

