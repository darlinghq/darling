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

// Dates, times and formatted numbers of the Text Utilities (Inside Macintosh: Text, chapter 5), with the United States formats.

#include <CoreServices/CoreServices.h>
#include <CarbonCore/DateTimeUtils.h>
#include <CarbonCore/NumberFormatting.h>
#include <CarbonCore/TextUtils.h>
#include <CarbonCore/fp.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void toPascal(Str255 out, const char* text)
{
	out[0] = (unsigned char) strlen(text);
	memcpy(out + 1, text, out[0]);
}

static int same(const Str255 s, const char* text)
{
	return s[0] == strlen(text) && memcmp(s + 1, text, s[0]) == 0;
}

static void testDates(void)
{
	DateCacheRecord cache;
	LongDateRec date;
	LongDateTime secs;
	long used = 0;
	char numeric[] = "12/22/2026", named[] = "December 22, 2026", timeText[] = "1:05:09 PM", none[] = "hello";

	CHECK(InitDateCache(&cache) == noErr);

	memset(&date, 0, sizeof(date));
	String2DateStatus status = StringToDate(numeric, (long) strlen(numeric), &cache, &used, &date);
	CHECK(!(status & fatalDateTime));
	CHECK(!(status & (longDateFound | leftOverChars | sepNotIntlSep | fieldOrderNotIntl)));
	CHECK(used == (long) strlen(numeric));
	CHECK(date.ld.year == 2026 && date.ld.month == 12 && date.ld.day == 22);
	CHECK(date.ld.dayOfWeek == 3);   // a Tuesday

	memset(&date, 0, sizeof(date));
	status = StringToDate(named, (long) strlen(named), &cache, &used, &date);
	CHECK(!(status & fatalDateTime) && (status & longDateFound));
	CHECK(date.ld.year == 2026 && date.ld.month == 12 && date.ld.day == 22);

	status = StringToDate(none, (long) strlen(none), &cache, &used, &date);
	CHECK((status & dateTimeNotFound) == dateTimeNotFound);

	status = StringToTime(timeText, (long) strlen(timeText), &cache, &used, &date);
	CHECK(!(status & fatalDateTime));
	CHECK(date.ld.hour == 13 && date.ld.minute == 5 && date.ld.second == 9 && date.ld.pm == 1);

	LongDateToSeconds(&date, &secs);
	CHECK(ToggleDate(&secs, monthField, 1, 0, NULL) == toggleOK);
	LongSecondsToDate(&secs, &date);
	CHECK(date.ld.month == 1 && date.ld.day == 22 && date.ld.year == 2026);
}

static void wideChars(WideCharArr* array, const char* text)
{
	array->size = (short) (strlen(text) - 1);
	for (size_t i = 0; i < strlen(text); i++)
		array->data[i].b = (unsigned char) text[i];
}

static void testNumbers(void)
{
	// the number parts of the United States (Inside Macintosh: Text, Tables 5-9 to 5-12)
	static const unsigned char chars[14] = { '\'', '\'', '^', 0xCA, '#', '0', '%', '+', '-', ',', 0, ';', '\\', '.' };
	static const char* const inputs[] = { "1,234.50", "(1,234.50)", "zero" };
	static const double values[] = { 1234.5, -1234.5, 0 };
	NumberParts parts;
	NumFormatStringRec format;
	Str255 text, out;
	TripleInt positions;
	extended80 x;

	memset(&parts, 0, sizeof(parts));
	for (int i = 0; i < 14; i++)
		parts.data[i].b = chars[i];
	wideChars(&parts.pePlus, "E+");
	wideChars(&parts.peMinus, "E-");
	wideChars(&parts.peMinusPlus, "E+");

	toPascal(text, "###,##0.00;(###,##0.00);'zero'");
	CHECK(StringToFormatRec(text, &parts, &format) == fFormatOK);
	CHECK(FormatRecToString(&format, &parts, out, positions) == fFormatOK);
	CHECK(positions[0] == 1 && positions[1] == 12);

	for (int i = 0; i < 3; i++)
	{
		long double value;

		toPascal(text, inputs[i]);
		CHECK(StringToExtended(text, &format, &parts, &x) == fFormatOK);
		x80told(&x, &value);
		CHECK(value == values[i]);
		CHECK(ExtendedToString(&x, &format, &parts, out) == fFormatOK);
		CHECK(same(out, inputs[i]));
	}

	toPascal(text, "");
	CHECK(StringToFormatRec(text, &parts, &format) == fEmptyFormatString);
}

int main(void)
{
	testDates();
	testNumbers();
	printf(failures ? "carboncore_text_date: FAILED\n" : "carboncore_text_date: OK\n");
	return failures != 0;
}
