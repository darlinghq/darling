/*
This file is part of Darling.

Copyright (C) 2012-2016 Lubos Dolezel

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

// The headers hide from 64-bit programs much of what is implemented here and exported to them as well
#define CARBONCORE_IMPLEMENTATION

#include <CarbonCore/DateTimeUtils.h>
#include <sys/time.h>
#include <errno.h>
#include <climits>
#include <string.h>
#include <ctime>

UTCDateTime Darling::time_tToUTC(time_t t)
{
	UTCDateTime rv;
	uint64_t time = t + UNIX_OFFSET;

	rv.fraction = 0;
	rv.lowSeconds = time & 0xffffffff;
	rv.highSeconds = time >> 32;

	return rv;
}

OSErr UCConvertUTCDateTimeToCFAbsoluteTime(const UTCDateTime* in, CFAbsoluteTime* out)
{
	uint64_t seconds = in->lowSeconds;
	seconds |= uint64_t(in->highSeconds) << 32;
	*out = seconds - CF_OFFSET;
	*out += (1.0/65535) * in->fraction;
	return noErr;
}

OSErr UCConvertSecondsToCFAbsoluteTime(uint32_t seconds, CFAbsoluteTime* out)
{
	*out = seconds;
	return noErr;
}

OSErr UCConvertLongDateTimeToCFAbsoluteTime(int64_t seconds, CFAbsoluteTime* out)
{
	*out = seconds;
	return noErr;
}

OSErr UCConvertCFAbsoluteTimeToUTCDateTime(CFAbsoluteTime in, UTCDateTime* out)
{
	in += CF_OFFSET;

	if (in > 2.0e48)
		return paramErr;

	uint64_t seconds = uint64_t(in);

	out->lowSeconds = seconds & 0xffffffff;
	out->highSeconds = seconds >> 32;
	out->fraction = uint16_t((in-seconds) * 65535);

	return noErr;
}

OSErr UCConvertCFAbsoluteTimeToSeconds(CFAbsoluteTime in, uint32_t* out)
{
	if (in <= UINT_MAX)
	{
		*out = uint32_t(in);
		return noErr;
	}
	else
	{
		*out = 0;
		return paramErr;
	}
}

OSErr UCConvertCFAbsoluteTimeToLongDateTime(CFAbsoluteTime in, int64_t* out)
{
	if (in <= LLONG_MAX)
	{
		*out = int64_t(in);
		return noErr;
	}
	else
	{
		*out = 0;
		return paramErr;
	}
}

// QUIRK: GetDateTime gives the local time, the seconds since 1904 with the time zone offset included (the
// seconds GetLocalDateTime gives), not UTC. Not documented. Evidence: black-box observation on macOS 10.14.4
// i386 (tier 2, a zone behind UTC), vd-upstream/mac-probes/rl1202-utc-probe.c.
// Test: tests/src/utc_datetime.c (utc_datetime_quirk_get_date_time_is_local)
void GetDateTime(unsigned long* secs)
{
	time_t t;
	struct tm tmv;
	time(&t);
	long offset = localtime_r(&t, &tmv) ? tmv.tm_gmtoff : 0;

	*secs = t + 2082844800l + offset;
}

// The Time low-memory global (Carbon's LowMem.h spelling): the date and time in seconds since 1904, which GetDateTime() answers
UInt32 LMGetTime(void)
{
	unsigned long secs = 0;

	GetDateTime(&secs);
	return (UInt32) secs;
}

#if !__LP64__
// The calendar of the seconds-since-1904 calls: the proleptic Gregorian calendar, with no time zone.
// The days are counted from 1 January 1904, which was a Friday.
static int64_t daysBeforeMonth(int64_t year, int month)
{
	// the days of the year before the first of the month
	static const int cumulative[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	int64_t y = year;
	int64_t days = cumulative[month - 1];
	bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
	if (leap && month > 2)
		days++;
	return days;
}

static int64_t daysFromYear1(int64_t year)
{
	int64_t y = year - 1;
	// floor division, so the years before 1 count backwards
	auto floorDiv = [](int64_t a, int64_t b) { int64_t q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; };
	return y * 365 + floorDiv(y, 4) - floorDiv(y, 100) + floorDiv(y, 400);
}

// days from 1 January of year 1 to 1 January 1904, the start of the Mac epoch
static int64_t daysToEpoch() { return daysFromYear1(1904); }

// The seconds since 1 January 1904 of a date. A month beyond December carries into the following years and the days, hours,
// minutes and seconds beyond their range carry into the next unit, as plain arithmetic: a day of 32 is a day of the next month.
static int64_t secondsSince1904(int64_t yearIn, int64_t monthIn, int64_t day, int64_t hour, int64_t minute, int64_t second)
{
	int64_t month0 = monthIn - 1;
	int64_t year = yearIn + (month0 >= 0 ? month0 / 12 : -((11 - month0) / 12));
	int month = (int) (month0 - (year - yearIn) * 12) + 1;
	int64_t days = daysFromYear1(year) + daysBeforeMonth(year, month) - daysToEpoch() + (day - 1);
	return days * 86400 + hour * 3600 + minute * 60 + second;
}

void DateToSeconds(const DateTimeRec* d, unsigned long* secs)
{
	*secs = (unsigned long) (uint32_t) secondsSince1904(d->year, d->month, d->day, d->hour, d->minute, d->second);
}

void LongDateToSeconds(const LongDateRec* lDate, LongDateTime* lSecs)
{
	*lSecs = secondsSince1904(lDate->ld.year, lDate->ld.month, lDate->ld.day, lDate->ld.hour, lDate->ld.minute, lDate->ld.second);
}

// Floor division and the matching remainder, for the seconds before 1904
static int64_t floorDiv(int64_t a, int64_t b)
{
	int64_t q = a / b;
	return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}

void LongSecondsToDate(const LongDateTime* lSecs, LongDateRec* lDate)
{
	int64_t secs = *lSecs;
	int64_t days = floorDiv(secs, 86400);
	int64_t rest = secs - days * 86400;
	// the day of the week of 1 January 1904, a Friday, is 6 where Sunday is 1
	int64_t dow0 = ((days + 5) % 7 + 7) % 7;
	int64_t year = 1904 + floorDiv(days, 366);
	while (daysFromYear1(year + 1) - daysToEpoch() <= days)
		year++;
	int64_t dayOfYear = days - (daysFromYear1(year) - daysToEpoch());
	int month = 12;
	while (month > 1 && daysBeforeMonth(year, month) > dayOfYear)
		month--;
	int64_t jan1Dow0 = ((dow0 - dayOfYear) % 7 + 7) % 7;
	LongDateFields* f = &lDate->ld;
	f->era = 0;
	f->year = (short) year;
	f->month = (short) month;
	f->day = (short) (dayOfYear - daysBeforeMonth(year, month) + 1);
	f->hour = (short) (rest / 3600);
	f->minute = (short) (rest % 3600 / 60);
	f->second = (short) (rest % 60);
	f->dayOfWeek = (short) (dow0 + 1);
	f->dayOfYear = (short) (dayOfYear + 1);
	f->weekOfYear = (short) ((dayOfYear + jan1Dow0) / 7 + 1);
	f->pm = f->hour >= 12 ? 1 : 0;
	f->res1 = f->res2 = f->res3 = 0;
}

OSErr InitDateCache(DateCachePtr theCache)
{
	if (!theCache)
		return paramErr;
	memset(theCache, 0, sizeof(*theCache));
	return noErr;
}

void SecondsToDate(unsigned long secs, DateTimeRec* d)
{
	uint32_t total = (uint32_t) secs;
	int64_t days = total / 86400;
	uint32_t rest = total % 86400;
	d->dayOfWeek = (short) ((days + 5) % 7 + 1);
	d->hour = (short) (rest / 3600);
	d->minute = (short) (rest % 3600 / 60);
	d->second = (short) (rest % 60);

	// find the year, then the month: the days are well inside the 400-year cycle arithmetic
	int64_t year = 1904 + days / 366;
	while (daysFromYear1(year + 1) - daysToEpoch() <= days)
		year++;
	int64_t dayOfYear = days - (daysFromYear1(year) - daysToEpoch());
	int month = 12;
	while (month > 1 && daysBeforeMonth(year, month) > dayOfYear)
		month--;
	d->year = (short) year;
	d->month = (short) month;
	d->day = (short) (dayOfYear - daysBeforeMonth(year, month) + 1);
}

// QUIRK: ReadDateTime and GetTime give the local time, like GetDateTime: the seconds since 1904 with the time
// zone offset included. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): with the
// zone changed by TZ, ReadDateTime equals GetDateTime and the local time, and GetTime is its broken-down form.
// Test: tests/src/carboncore_date_seconds.c (carboncore_date_quirk_read_date_time_is_local)
OSErr ReadDateTime(unsigned long* time)
{
	GetDateTime(time);
	return noErr;
}

void GetTime(DateTimeRec* d)
{
	unsigned long secs;
	GetDateTime(&secs);
	SecondsToDate(secs, d);
}
#endif

// The UTC calls of the 32-bit interfaces. A UTCDateTime is the seconds since 1 January 1904 (high and low
// part) and a fraction of a second in 1/65536; the local time is UTC plus the zone's offset at that moment.
static uint64_t utcToSeconds(const UTCDateTime* t)
{
	return ((uint64_t) t->highSeconds << 32) | t->lowSeconds;
}

static void secondsToUTC(uint64_t seconds, uint16_t fraction, UTCDateTime* t)
{
	t->highSeconds = (uint16_t) (seconds >> 32);
	t->lowSeconds = (uint32_t) seconds;
	t->fraction = fraction;
}

static bool utcSecondsToLocal(uint64_t utcSeconds, uint64_t* localSeconds)
{
	time_t unixTime = (time_t) ((int64_t) utcSeconds - UNIX_OFFSET);
	struct tm tmv;
	if (!localtime_r(&unixTime, &tmv))
		return false;
	*localSeconds = (uint64_t) ((int64_t) utcSeconds + tmv.tm_gmtoff);
	return true;
}

// The wall clock reading is taken apart as if it were UTC and read again as local time
static bool localSecondsToUTC(uint64_t localSeconds, uint64_t* utcSeconds)
{
	time_t wall = (time_t) ((int64_t) localSeconds - UNIX_OFFSET);
	struct tm tmv;
	if (!gmtime_r(&wall, &tmv))
		return false;
	tmv.tm_isdst = -1;
	time_t real = mktime(&tmv);
	if (real == (time_t) -1)
		return false;
	*utcSeconds = (uint64_t) ((int64_t) real + UNIX_OFFSET);
	return true;
}

OSStatus ConvertUTCToLocalTime(UInt32 utcSeconds, UInt32* localSeconds)
{
	uint64_t local;
	if (!localSeconds)
		return paramErr;
	if (!utcSecondsToLocal(utcSeconds, &local))
		return paramErr;
	*localSeconds = (UInt32) local;
	return noErr;
}

OSStatus ConvertLocalTimeToUTC(UInt32 localSeconds, UInt32* utcSeconds)
{
	uint64_t utc;
	if (!utcSeconds)
		return paramErr;
	if (!localSecondsToUTC(localSeconds, &utc))
		return paramErr;
	*utcSeconds = (UInt32) utc;
	return noErr;
}

OSStatus ConvertUTCToLocalDateTime(const UTCDateTime* utcDateTime, LocalDateTime* localDateTime)
{
	uint64_t local;
	if (!utcDateTime || !localDateTime)
		return paramErr;
	if (!utcSecondsToLocal(utcToSeconds(utcDateTime), &local))
		return paramErr;
	secondsToUTC(local, utcDateTime->fraction, localDateTime);
	return noErr;
}

OSStatus ConvertLocalToUTCDateTime(const LocalDateTime* localDateTime, UTCDateTime* utcDateTime)
{
	uint64_t utc;
	if (!localDateTime || !utcDateTime)
		return paramErr;
	if (!localSecondsToUTC(utcToSeconds(localDateTime), &utc))
		return paramErr;
	secondsToUTC(utc, localDateTime->fraction, utcDateTime);
	return noErr;
}

OSStatus GetUTCDateTime(UTCDateTime* utcDateTime, OptionBits options)
{
	struct timeval tv;
	if (!utcDateTime)
		return paramErr;
	if (gettimeofday(&tv, nullptr) != 0)
		return paramErr;
	secondsToUTC((uint64_t) tv.tv_sec + UNIX_OFFSET, (uint16_t) ((uint64_t) tv.tv_usec * 65536 / 1000000), utcDateTime);
	return noErr;
}

OSStatus GetLocalDateTime(LocalDateTime* localDateTime, OptionBits options)
{
	UTCDateTime utc;
	OSStatus err = GetUTCDateTime(&utc, options);
	if (err != noErr)
		return err;
	return ConvertUTCToLocalDateTime(&utc, localDateTime);
}

// Setting the clock needs the privilege the system asks for; without it the error is permErr.
OSStatus SetUTCDateTime(const UTCDateTime* utcDateTime, OptionBits options)
{
	struct timeval tv;
	if (!utcDateTime)
		return paramErr;
	tv.tv_sec = (time_t) ((int64_t) utcToSeconds(utcDateTime) - UNIX_OFFSET);
	tv.tv_usec = (suseconds_t) ((uint64_t) utcDateTime->fraction * 1000000 / 65536);
	if (settimeofday(&tv, nullptr) != 0)
		return errno == EPERM ? (OSStatus) permErr : paramErr;
	return noErr;
}

OSStatus SetLocalDateTime(const LocalDateTime* localDateTime, OptionBits options)
{
	UTCDateTime utc;
	OSStatus err = ConvertLocalToUTCDateTime(localDateTime, &utc);
	if (err != noErr)
		return err;
	return SetUTCDateTime(&utc, options);
}

#if !__LP64__
short ValidDate(const LongDateRec* vDate, long flags, LongDateTime* newSecs)
{
	if (!vDate || !newSecs)
		return paramErr;
	LongDateTime seconds;
	LongDateToSeconds(vDate, &seconds);
	LongDateRec normalized;
	LongSecondsToDate(&seconds, &normalized);
	// QUIRK: the highest requested field that normalization changes is returned, -1 when none does (also a year outside the
	// small date range counts as yearField), and newSecs is stored in every case. Observed on Mac OS X 10.14.4 (i386,
	// tier 2). Test: carboncore_classic_records.
	*newSecs = seconds;
	for (int field = maxDateField; field >= 0; --field)
	{
		if ((flags & (1UL << field)) && vDate->list[field] != normalized.list[field])
			return (short) field;
	}
	if ((flags & (1UL << smallDateBit)) && (seconds < 0 || (UInt64) seconds > UINT32_MAX))
		return yearField;
	return validDateFields;
}

OSErr SetDateTime(unsigned long time)
{
	LocalDateTime local;
	secondsToUTC(time, 0, &local);
	// The older API reports a clock write error when the system rejects the change.
	return SetLocalDateTime(&local, 0) == noErr ? (OSErr) noErr : (OSErr) clkWrErr;
}

void SetTime(const DateTimeRec* d)
{
	if (d)
	{
		unsigned long seconds;
		DateToSeconds(d, &seconds);
		SetDateTime(seconds);
	}
}
#endif
