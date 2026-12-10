/* SPDX-License-Identifier: GPL-3.0-only */
/* Sources: Inside Macintosh: Text, Chapter 5 (DateString, TimeString, LongDateString, LongTimeString), Chapter 6 (GetIntlResource,
   GetIntlResourceTable), Appendix B ('itl0' Intl0Rec, 'itl1' Intl1Rec, 'itl2' header Figure B-4, 'itl4' NItl4Rec), Appendix D; Multiversal
   IntlUtil.yaml (MIT). See classic_pack6.h. */
#include "classic_pack6.h"

#include <stdio.h>
#include <string.h>

#include "classic_be.h"
#include "classic_image.h"
#include "classic_late.h"
#include "classic_mem.h"

/* Intl0Rec (32 bytes) and Intl1Rec (332 bytes), as IM Appendix B and Multiversal lay them out */
enum {
	ITL0_SIZE = 32, ITL0_DATE_ORDER = 7, ITL0_SHORT_FMT = 8, ITL0_DATE_SEP = 9, ITL0_TIME_CYCLE = 10, ITL0_TIME_FMT = 11, ITL0_MORN = 12,
	ITL0_EVE = 16, ITL0_TIME_SEP = 20, ITL0_TIME1_SUFF = 21, ITL0_TIME5_SUFF = 25, ITL0_METRIC = 29,
	ITL1_SIZE = 332, ITL1_DAYS = 0, ITL1_MONTHS = 112, ITL1_SUPPRESS = 304, ITL1_ORDER = 305, ITL1_DAY_LEAD0 = 306, ITL1_ABBR = 307, ITL1_ST = 308,
	ITL2_SIZE = 64, ITL4_SIZE = 64,
};
enum { FMT_DAY_ZERO = 32, FMT_MONTH_ZERO = 64, FMT_CENTURY = 128, TIME_SEC_ZERO = 32, TIME_MIN_ZERO = 64, TIME_HOUR_ZERO = 128 };
enum { CYCLE_24 = 0, CYCLE_ZERO = 1 };
enum { DATE_SHORT = 0, DATE_LONG = 1, DATE_ABBREV = 2 };
enum { EL_DAY = 0, EL_WEEKDAY = 1, EL_MONTH = 2, EL_YEAR = 3 };
enum { SM_ROMAN = 0, SM_SYSTEM = -1, SM_CURRENT = -2 };
enum { TABLE_WORD_SELECT = 0, TABLE_WORD_WRAP = 1, TABLE_NUMBER_PARTS = 2, TABLE_UNTOKEN = 3, TABLE_WHITESPACE = 4 };
enum { SECS_PER_DAY = 86400, DAYS_1904_TO_1970 = 24107, FRIDAY = 6 };

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE(int32_t, GetHandleSize, (void *h), (h))
CLASSIC_LATE(int16_t, TextOrder, (const void *a, const void *b, int16_t a_len, int16_t b_len, int16_t a_script, int16_t b_script,
	int16_t a_lang, int16_t b_lang), (a, b, a_len, b_len, a_script, b_script, a_lang, b_lang))
CLASSIC_LATE(int16_t, IdenticalText, (const void *a, const void *b, int16_t a_len, int16_t b_len, void *itl2), (a, b, a_len, b_len, itl2))
#else
void *GetResource(uint32_t type, int16_t id);
int32_t GetHandleSize(void *h);
int16_t TextOrder(const void *a, const void *b, int16_t a_len, int16_t b_len, int16_t a_script, int16_t b_script, int16_t a_lang,
	int16_t b_lang);
int16_t IdenticalText(const void *a, const void *b, int16_t a_len, int16_t b_len, void *itl2);
#endif

/* The heap of a 24-bit application (a zone of the classic layer), NULL for a 32-bit one, whose handles are Carbon's */
static struct classic_mem *zone_heap(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL && m->zone != NULL ? m : NULL;
}

/* The bytes of a handle's block, or NULL when there is nothing to read: NIL, a pointer into low memory, too few bytes, an empty (purged)
   block. In a 24-bit application's zone the heap says whether h is a handle at all (classic24_GetHandleSize is -1 for a wild or disposed
   one) and keeps the block's address in its own table, since the master pointer the program sees carries the flag byte it sets and
   clears. In a 32-bit application Carbon's GetHandleSize reads *h itself (MacMemory.cpp), so a wild pointer above low memory is not caught. */
static const uint8_t *itl_data(void *h, uint32_t min, int32_t *size)
{
	struct classic_mem *zone = zone_heap();
	int32_t n;

	if (h == NULL || (uintptr_t)h < CLASSIC_GLUE_LOWMEM_SIZE)
		return NULL;
	n = zone != NULL ? classic24_GetHandleSize(h) : GetHandleSize(h);
	if (n < 0 || (uint32_t)n < min)
		return NULL;
	if (size != NULL)
		*size = n;
	if (zone == NULL) {
		const uint8_t *block = *(const uint8_t *const *)h;

		return (uintptr_t)block < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : block;
	} else {
		uint32_t block = classic_zone_deref(zone->zone, cg_guest(zone->env, h));

		return block < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : cg_host(zone->env, block);
	}
}

static void *itl_resource(uint32_t type)
{
	struct classic_mem *zone = zone_heap();

	return zone != NULL ? classic24_GetResource((int32_t)type, 0) : GetResource(type, 0);
}

/* GUESS IU1: only the Roman script's resources, ID 0, and NIL for an ID that is not 0, 1, 2, 4 or 5 */
void *classic_GetIntlResource(int16_t id)
{
	switch (id) {
	case 0: case 1: case 2: case 4: case 5:
		return itl_resource(CLASSIC_FOURCC('i', 't', 'l', (uint8_t)('0' + id)));
	default:
		return NULL;
	}
}

void classic_ClearIntlResourceCache(void)
{
}

uint8_t classic_IsMetric(void)
{
	const uint8_t *itl0 = itl_data(classic_GetIntlResource(0), ITL0_SIZE, NULL);

	return itl0 != NULL && itl0[ITL0_METRIC] != 0;
}

/* The Pascal string being built in a Str255 */
struct pstr {
	uint8_t *dst;
	unsigned len;
};

/* No clamp to 255: the longest result (two 15-byte names, five 4-byte separators, a 14-digit year) is under 100 bytes */
static void put_bytes(struct pstr *b, const uint8_t *s, size_t n)
{
	memcpy(b->dst + 1 + b->len, s, n);
	b->len += (unsigned)n;
}

static void put_char(struct pstr *b, uint8_t c)
{
	put_bytes(b, &c, 1);
}

/* A field of up to 4 bytes that ends at the first NUL (the itl strings are padded) */
static void put_field4(struct pstr *b, const uint8_t *s)
{
	size_t n = 0;

	while (n < 4 && s[n] != 0)
		n++;
	put_bytes(b, s, n);
}

static void put_number(struct pstr *b, int64_t v, int zero_pad_to_2)
{
	char text[24];
	int n = snprintf(text, sizeof text, zero_pad_to_2 ? "%02lld" : "%lld", (long long)v);

	put_bytes(b, (const uint8_t *)text, n > 0 ? (size_t)n : 0);
}

struct civil {
	int64_t year;
	int month, day, weekday;  /* weekday 1 is Sunday */
	int hour, minute, second;
};

/* The proleptic Gregorian date of a count of seconds since 1 January 1904 (Friday). The quotient is corrected after the division, so
   that no intermediate product leaves the 64 bits for the most negative count. CarbonCore's SecondsToDate is 32-bit only (DateTimeUtils.cpp). */
static void civil_from_seconds(int64_t secs, struct civil *c)
{
	int64_t days = secs / SECS_PER_DAY, rem = secs % SECS_PER_DAY, z, era, doe, yoe, doy, mp;

	if (rem < 0) {
		days--;
		rem += SECS_PER_DAY;
	}
	z = days - DAYS_1904_TO_1970 + 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	c->day = (int)(doy - (153 * mp + 2) / 5 + 1);
	c->month = (int)(mp < 10 ? mp + 3 : mp - 9);
	c->year = yoe + era * 400 + (c->month <= 2);
	c->weekday = (int)(((days % 7 + 7) % 7 + FRIDAY - 1) % 7) + 1;
	c->hour = (int)(rem / 3600);
	c->minute = (int)(rem % 3600 / 60);
	c->second = (int)(rem % 60);
}

/* dateOrder 0 to 5: mdy, dmy, ymd, myd, dym, ydm (IM Text, Appendix B) */
static int short_date(const struct civil *c, const uint8_t *itl0, struct pstr *b)
{
	static const uint8_t order[6][3] = {
		{ EL_MONTH, EL_DAY, EL_YEAR }, { EL_DAY, EL_MONTH, EL_YEAR }, { EL_YEAR, EL_MONTH, EL_DAY },
		{ EL_MONTH, EL_YEAR, EL_DAY }, { EL_DAY, EL_YEAR, EL_MONTH }, { EL_YEAR, EL_DAY, EL_MONTH },
	};
	uint8_t fmt = itl0[ITL0_SHORT_FMT], sep = itl0[ITL0_DATE_SEP];
	int i;

	if (itl0[ITL0_DATE_ORDER] > 5)
		return 0;
	for (i = 0; i < 3; i++) {
		uint8_t el = order[itl0[ITL0_DATE_ORDER]][i];
		int64_t year = c->year < 0 ? -c->year : c->year;

		if (i > 0 && sep != 0)
			put_char(b, sep);
		if (el == EL_MONTH)
			put_number(b, c->month, (fmt & FMT_MONTH_ZERO) != 0);
		else if (el == EL_DAY)
			put_number(b, c->day, (fmt & FMT_DAY_ZERO) != 0);
		else if (fmt & FMT_CENTURY)
			put_number(b, c->year, 0);
		else
			put_number(b, year % 100, 1);
	}
	return 1;
}

static void put_name(struct pstr *b, const uint8_t *str15, int abbreviate, uint8_t abbr_len)
{
	size_t n = str15[0] > 15 ? 15 : str15[0];

	if (abbreviate && n > abbr_len)
		n = abbr_len;
	put_bytes(b, str15 + 1, n);
}

/* IM Text, Appendix B, "Long-Date-Format Resource": the elements in the order lngDateFmt gives (0: day name, day, month, year; 255: day
   name, month, day, year; else four 2-bit fields from the low bits), st0 first, and after each element that is not suppressed the
   separator of the same number (st1 after the first, ... st4 after the fourth). suppressDay 0 keeps all, 255 drops the day name, else
   its bits drop the day (1), day name (2), month (4) and year (8). GUESS IU3 (separators) and IU5 (the 0 and 255 orders). */
static void long_date(const struct civil *c, const uint8_t *itl1, int abbreviate, struct pstr *b)
{
	uint8_t suppress = itl1[ITL1_SUPPRESS], fmt = itl1[ITL1_ORDER], order[4];
	unsigned dropped = suppress == 0xFF ? 1u << EL_WEEKDAY : suppress;
	int i;

	if (fmt == 0) {
		order[0] = EL_WEEKDAY; order[1] = EL_DAY; order[2] = EL_MONTH; order[3] = EL_YEAR;
	} else if (fmt == 0xFF) {
		order[0] = EL_WEEKDAY; order[1] = EL_MONTH; order[2] = EL_DAY; order[3] = EL_YEAR;
	} else {
		for (i = 0; i < 4; i++)
			order[i] = (uint8_t)((fmt >> (2 * i)) & 3);
	}
	put_field4(b, itl1 + ITL1_ST);
	for (i = 0; i < 4; i++) {
		if (dropped & (1u << order[i]))
			continue;
		switch (order[i]) {
		case EL_WEEKDAY: put_name(b, itl1 + ITL1_DAYS + 16 * (c->weekday - 1), abbreviate, itl1[ITL1_ABBR]); break;
		case EL_MONTH: put_name(b, itl1 + ITL1_MONTHS + 16 * (c->month - 1), abbreviate, itl1[ITL1_ABBR]); break;
		case EL_DAY: put_number(b, c->day, itl1[ITL1_DAY_LEAD0] != 0); break;
		default: put_number(b, c->year, 0); break;
		}
		put_field4(b, itl1 + ITL1_ST + 4 * (i + 1));
	}
}

/* GUESS IU2: anything that cannot be formatted (no resource, a damaged one, a form that is none of the three) gives the empty string */
static void format_date(int64_t secs, int8_t form, void *result, void *itl)
{
	struct pstr b = { result, 0 };
	const uint8_t *data;
	struct civil c;

	if (result == NULL)
		return;
	b.dst[0] = 0;
	if (form != DATE_SHORT && form != DATE_LONG && form != DATE_ABBREV)
		return;
	if (itl == NULL)
		itl = classic_GetIntlResource(form == DATE_SHORT ? 0 : 1);
	data = itl_data(itl, form == DATE_SHORT ? ITL0_SIZE : ITL1_SIZE, NULL);
	if (data == NULL)
		return;
	civil_from_seconds(secs, &c);
	if (form == DATE_SHORT) {
		if (!short_date(&c, data, &b))
			b.len = 0;
	} else {
		long_date(&c, data, form == DATE_ABBREV, &b);
	}
	b.dst[0] = (uint8_t)b.len;
}

/* IM Text, Appendix B: timeCycle 0 is 24 hours, 1 is A.M./P.M. counting midnight and noon as 0:00, any other (255) counts them as 12:00;
   the suffix is the 24-hour cycle's time1Suff or time5Suff, or the A.M./P.M. string mornStr or eveStr. GUESS IU4 (other cycles) and IU5
   (the suffixes). */
static void format_time(int64_t secs, uint8_t seconds, void *result, void *itl)
{
	struct pstr b = { result, 0 };
	const uint8_t *itl0;
	struct civil c;
	uint8_t cycle, fmt, sep;
	int hour, evening;

	if (result == NULL)
		return;
	b.dst[0] = 0;
	if (itl == NULL)
		itl = classic_GetIntlResource(0);
	itl0 = itl_data(itl, ITL0_SIZE, NULL);
	if (itl0 == NULL)
		return;
	civil_from_seconds(secs, &c);
	cycle = itl0[ITL0_TIME_CYCLE];
	fmt = itl0[ITL0_TIME_FMT];
	sep = itl0[ITL0_TIME_SEP];
	evening = c.hour >= 12;
	hour = cycle == CYCLE_24 ? c.hour : c.hour % 12 == 0 && cycle != CYCLE_ZERO ? 12 : c.hour % 12;
	put_number(&b, hour, (fmt & TIME_HOUR_ZERO) != 0);
	if (sep != 0)
		put_char(&b, sep);
	put_number(&b, c.minute, (fmt & TIME_MIN_ZERO) != 0);
	if (seconds) {
		if (sep != 0)
			put_char(&b, sep);
		put_number(&b, c.second, (fmt & TIME_SEC_ZERO) != 0);
	}
	put_field4(&b, itl0 + (cycle == CYCLE_24 ? (evening ? ITL0_TIME5_SUFF : ITL0_TIME1_SUFF) : (evening ? ITL0_EVE : ITL0_MORN)));
	b.dst[0] = (uint8_t)b.len;
}

/* A LongDateTime in guest byte order */
static int64_t long_secs(const void *date_time)
{
	const uint8_t *p = date_time;

	return (int64_t)((uint64_t)classic_get32(p) << 32 | classic_get32(p + 4));
}

/* A date is a LONGINT of seconds, read as unsigned: the dates run from 1904 to 2040 (GUESS IU4: a LongDateTime has no range check) */
void classic_IUDateString(int32_t date, int8_t form, void *result) { format_date((uint32_t)date, form, result, NULL); }
void classic_IUDatePString(int32_t date, int8_t form, void *result, void *itl) { format_date((uint32_t)date, form, result, itl); }
void classic_IUTimeString(int32_t date, uint8_t seconds, void *result) { format_time((uint32_t)date, seconds, result, NULL); }
void classic_IUTimePString(int32_t date, uint8_t seconds, void *result, void *itl) { format_time((uint32_t)date, seconds, result, itl); }

void classic_IULDateString(void *date_time, int8_t form, void *result, void *itl)
{
	if (date_time == NULL) {
		if (result != NULL)
			*(uint8_t *)result = 0;
		return;
	}
	format_date(long_secs(date_time), form, result, itl);
}

void classic_IULTimeString(void *date_time, uint8_t seconds, void *result, void *itl)
{
	if (date_time == NULL) {
		if (result != NULL)
			*(uint8_t *)result = 0;
		return;
	}
	format_time(long_secs(date_time), seconds, result, itl);
}

static uint32_t guest_of(const void *host)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL ? cg_guest(m->env, host) : (uint32_t)(uintptr_t)host;
}

/* IM Text, Appendix B: the 'itl2' header is words (Figure B-4): the word-selection and line-break table offsets at 22 and 24 and lengths at
   54 and 56, valid when the version flag word at 8 is 0xFFFF (the 6.0.4 format) and the format code at 30 is 1. The 'itl4' header is
   NItl4Rec: long offsets at 32 (untoken), 36 (number parts) and 40 (whitespace) with word lengths at 58, 60 and 62. GUESS IU6. */
static int table_of(int16_t table_code, void *itl, int32_t *offset, int32_t *length)
{
	const uint8_t *d;
	int32_t size, off, len;

	if (table_code == TABLE_WORD_SELECT || table_code == TABLE_WORD_WRAP) {
		int wrap = table_code == TABLE_WORD_WRAP;

		d = itl_data(itl, ITL2_SIZE, &size);
		if (d == NULL || classic_get16(d + 8) != 0xFFFFu || classic_get16(d + 30) != 1)
			return 0;
		off = (int16_t)classic_get16(d + (wrap ? 24 : 22));
		len = classic_get16(d + (wrap ? 56 : 54));
	} else {
		d = itl_data(itl, ITL4_SIZE, &size);
		if (d == NULL)
			return 0;
		off = (int32_t)classic_get32(d + (table_code == TABLE_UNTOKEN ? 32 : table_code == TABLE_NUMBER_PARTS ? 36 : 40));
		len = classic_get16(d + (table_code == TABLE_UNTOKEN ? 58 : table_code == TABLE_NUMBER_PARTS ? 60 : 62));
	}
	if (off < 0 || len == 0 || off > size || len > size - off)
		return 0;
	*offset = off;
	*length = len;
	return 1;
}

void classic_GetIntlResourceTable(int16_t script, int16_t table_code, void *itl_handle, void *offset, void *length)
{
	void *itl = NULL;
	int32_t off = 0, len = 0;

	if ((script == SM_ROMAN || script == SM_SYSTEM || script == SM_CURRENT) && table_code >= TABLE_WORD_SELECT
		&& table_code <= TABLE_WHITESPACE) {
		itl = classic_GetIntlResource(table_code <= TABLE_WORD_WRAP ? 2 : 4);
		if (!table_of(table_code, itl, &off, &len))
			itl = NULL;
	}
	if (itl == NULL)
		off = len = 0;
	if (itl_handle != NULL)
		classic_put32(itl_handle, guest_of(itl));
	if (offset != NULL)
		classic_put32(offset, (uint32_t)off);
	if (length != NULL)
		classic_put32(length, (uint32_t)len);
}

/* GUESS IU7: CarbonCore's Mac Roman collation, whatever itl2 handle the program gives */
int16_t classic_IUMagPString(void *a, void *b, int16_t a_len, int16_t b_len, void *itl2)
{
	(void)itl2;
	return TextOrder(a, b, a_len, b_len, SM_ROMAN, SM_ROMAN, 0, 0);
}

int16_t classic_IUMagString(void *a, void *b, int16_t a_len, int16_t b_len)
{
	return classic_IUMagPString(a, b, a_len, b_len, NULL);
}

int16_t classic_IUMagIDString(void *a, void *b, int16_t a_len, int16_t b_len)
{
	return IdenticalText(a, b, a_len, b_len, NULL);
}
