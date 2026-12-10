/* SPDX-License-Identifier: GPL-3.0-only */
/* The International Utilities Package of the classic layer (classic_pack6.c) on mocks of Carbon's Resource Manager and Memory Manager: the
   itl resources it finds, what it does with a handle that is NIL, empty, too small or not a handle at all, and the handles of a 24-bit
   application's zone, whose master pointers carry flag bytes. The resources are the ones the classic System file carries: the bytes
   come from the Rez sources of resources/ (T8), so the formatters are tried on what an application would be given. */
#include <stdlib.h>

#include "classic_pack6.h"
#include "mem_test.h"

/* The directory of the Rez sources: CMake gives its path, a syntax check from the top of the tree finds it here */
#ifndef CLASSIC_RESOURCES_DIR
#define CLASSIC_RESOURCES_DIR "src/frameworks/Carbon/Classic/resources"
#endif

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u
#define MASK24 0x00FFFFFFu

/* ---- the itl resources: the bytes of the data blocks of the Rez sources ---- */

/* The bytes of `data 'type' (0, ...) { ... };` in a Rez source: the $"..." hex strings, without // and block comments. Returns the length. */
static size_t rez_data(const char *file, const char *type, uint8_t *out, size_t cap)
{
	static char text[1 << 16];
	char key[32];
	FILE *f = fopen(file, "rb");
	size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0, len = 0;
	char *p;
	int comment = 0;

	if (f)
		fclose(f);
	text[n] = 0;
	snprintf(key, sizeof key, "data '%s' (0", type);
	p = strstr(text, key);
	for (; p != NULL && *p; p++) {
		if (comment) {
			if (p[0] == '*' && p[1] == '/')
				comment = 0, p++;
		} else if (p[0] == '/' && p[1] == '*') {
			comment = 1, p++;
		} else if (p[0] == '/' && p[1] == '/') {
			while (p[1] && p[1] != '\n')
				p++;
		} else if (p[0] == '}' && p[1] == ';') {
			break;
		} else if (p[0] == '$' && p[1] == '"') {
			unsigned hi = 0;
			int half = 0;

			for (p += 2; *p && *p != '"'; p++) {
				int v = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;

				if (v < 0)
					continue;
				if (!half) {
					hi = (unsigned)v;
					half = 1;
				} else if (len < cap) {
					out[len++] = (uint8_t)(hi << 4 | (unsigned)v);
					half = 0;
				}
			}
		}
	}
	return len;
}

enum { MAX_ITL = 4096 };
static uint8_t itl0_bytes[MAX_ITL], itl1_bytes[MAX_ITL], itl2_bytes[MAX_ITL], itl4_bytes[MAX_ITL];
static size_t itl0_len, itl1_len, itl2_len, itl4_len;

static void load_resources(void)
{
	itl0_len = rez_data(CLASSIC_RESOURCES_DIR "/NumberAndDate.r", "itl0", itl0_bytes, sizeof itl0_bytes);
	itl1_len = rez_data(CLASSIC_RESOURCES_DIR "/NumberAndDate.r", "itl1", itl1_bytes, sizeof itl1_bytes);
	itl2_len = rez_data(CLASSIC_RESOURCES_DIR "/StringManipulation.r", "itl2", itl2_bytes, sizeof itl2_bytes);
	itl4_len = rez_data(CLASSIC_RESOURCES_DIR "/Tokens.r", "itl4", itl4_bytes, sizeof itl4_bytes);
}

/* ---- a mock of Carbon's Resource Manager and Memory Manager, for a 32-bit application: a handle is a pointer to its block's pointer ---- */

struct mock_handle {
	uint8_t *block;
	int32_t size;
};
static struct mock_handle handles[64];
static unsigned nhandles;
static struct mock_handle *resource_of[6];  /* the handle GetResource gives for 'itl0' to 'itl5' ID 0, NULL for none */
static unsigned get_resource_calls;
static uint32_t last_type;
static int16_t last_id;

static struct mock_handle *new_handle(const uint8_t *data, size_t len)
{
	struct mock_handle *h = &handles[nhandles++];

	h->block = calloc(1, len + 1);
	memcpy(h->block, data, len);
	h->size = (int32_t)len;
	return h;
}

static void *mock_get_resource(uint32_t type, int16_t id)
{
	get_resource_calls++;
	last_type = type;
	last_id = id;
	if (id != 0 || (type >> 8) != CLASSIC_FOURCC(0, 'i', 't', 'l') || (type & 0xFF) < '0' || (type & 0xFF) > '5')
		return NULL;
	return resource_of[(type & 0xFF) - '0'];
}

/* Carbon's GetHandleSize reads *h itself (MacMemory.cpp), so it would crash on a pointer into low memory: a call that reaches this mock with
   one is counted, and the tests fail on it. For a pointer it did not hand out the mock says 0, as Carbon does for an empty handle
   (nilHandleErr): that proves only what the code does with a 0, not that Carbon would survive a wild pointer. */
static unsigned low_size_calls;

static int32_t mock_get_handle_size(void *h)
{
	unsigned i;

	if ((uintptr_t)h < CLASSIC_GLUE_LOWMEM_SIZE)
		low_size_calls++;
	for (i = 0; i < nhandles; i++)
		if (h == &handles[i])
			return handles[i].block != NULL ? handles[i].size : 0;
	return 0;
}

int16_t TextOrder(const void *a, const void *b, int16_t a_len, int16_t b_len, int16_t a_script, int16_t b_script, int16_t a_lang, int16_t b_lang);
int16_t IdenticalText(const void *a, const void *b, int16_t a_len, int16_t b_len, void *itl2);

void (*classic_glue_import(const char *name))(void)
{
	if (!strcmp(name, "GetResource"))
		return (void (*)(void))mock_get_resource;
	if (!strcmp(name, "GetHandleSize"))
		return (void (*)(void))mock_get_handle_size;
	if (!strcmp(name, "TextOrder"))
		return (void (*)(void))TextOrder;
	if (!strcmp(name, "IdenticalText"))
		return (void (*)(void))IdenticalText;
	return NULL;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static void reset32(void)
{
	unsigned i;

	for (i = 0; i < nhandles; i++)
		free(handles[i].block);
	memset(handles, 0, sizeof handles);
	memset(resource_of, 0, sizeof resource_of);
	nhandles = 0;
	get_resource_calls = 0;
	low_size_calls = 0;
	classic_mem_install(NULL);
	resource_of[0] = new_handle(itl0_bytes, itl0_len);
	resource_of[1] = new_handle(itl1_bytes, itl1_len);
	resource_of[2] = new_handle(itl2_bytes, itl2_len);
	resource_of[4] = new_handle(itl4_bytes, itl4_len);
}

/* ---- the zone of a 24-bit application, with a mock Resource Manager under classic24_GetResource ---- */

static const struct classic_glue_env env24 = { .base = arena, .lowmem = LOWMEM_AT, .addr_mask = MASK24 };
static uint8_t carbon_itl0[32];
static struct { uint8_t *data; } carbon_handle = { carbon_itl0 };
static unsigned carbon_gets;

static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	(void)ctx; (void)name;
	carbon_gets++;
	if (which == CLASSIC_RES_GET && type == CLASSIC_FOURCC('i', 't', 'l', '0') && arg == 0)
		return &carbon_handle;
	carbon_state.res_err = -192;
	return NULL;
}
static const struct classic_res_ops res_ops = { .get = r_get };

static void zone_fixture(void)
{
	struct classic_error err;

	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	memset(arena + ZONE_AT, 0, ZONE_RESERVE);
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the zone heap initialises", classic_mem_init_zone(&mem, &mock_carbon, &env24, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	mem.rh.ops = &res_ops;
}

/* A handle of the zone holding the bytes, as NewHandle and BlockMove give a program one */
static void *zone_handle(const uint8_t *data, size_t len)
{
	void *h = classic_NewHandle((int32_t)len);

	memcpy(gm(classic_get32(h) & MASK24), data, len);
	return h;
}

static void test_resources_32(void)
{
	uint8_t metric[32];
	struct mock_handle *h;
	uint8_t *stale;

	reset32();
	CHECK("the U.S. resources are in the Rez sources", itl0_len == 32 && itl1_len == 332 && itl2_len > 64 && itl4_len > 64);
	CHECK("GetIntlResource(0) asks the Resource Manager for 'itl0' 0", classic_GetIntlResource(0) == resource_of[0]
		&& last_type == CLASSIC_FOURCC('i', 't', 'l', '0') && last_id == 0);
	CHECK("GetIntlResource(1) is 'itl1' 0", classic_GetIntlResource(1) == resource_of[1] && last_type == CLASSIC_FOURCC('i', 't', 'l', '1'));
	CHECK("GetIntlResource(2), (4) and (5) ask for 'itl2', 'itl4' and 'itl5'", classic_GetIntlResource(2) == resource_of[2]
		&& last_type == CLASSIC_FOURCC('i', 't', 'l', '2') && classic_GetIntlResource(4) == resource_of[4] && last_type == CLASSIC_FOURCC('i', 't', 'l', '4')
		&& classic_GetIntlResource(5) == NULL && last_type == CLASSIC_FOURCC('i', 't', 'l', '5'));
	get_resource_calls = 0;
	CHECK("any other ID is NIL without asking", classic_GetIntlResource(3) == NULL && classic_GetIntlResource(6) == NULL
		&& classic_GetIntlResource(-1) == NULL && classic_GetIntlResource(0x130) == NULL && get_resource_calls == 0);
	classic_ClearIntlResourceCache();
	CHECK("ClearIntlResourceCache asks for nothing", get_resource_calls == 0);

	CHECK("IsMetric is false for the U.S. numeric format", classic_IsMetric() == 0);
	memcpy(metric, itl0_bytes, 32);
	metric[29] = 0xFF;
	free(resource_of[0]->block);
	resource_of[0]->block = calloc(1, 32);
	memcpy(resource_of[0]->block, metric, 32);
	CHECK("IsMetric is true when metricSys is 255", classic_IsMetric() == 1);

	/* a handle that is not one: NIL, a pointer into low memory, one the Memory Manager knows nothing of, empty, too small */
	CHECK("a NIL handle gives no data", classic_IsMetric() == 1 && (resource_of[0] = NULL, classic_IsMetric() == 0));
	h = new_handle(metric, 32);
	resource_of[0] = h;
	CHECK("a good handle again", classic_IsMetric() == 1);
	stale = h->block;
	h->block = NULL;
	CHECK("an empty (purged) handle is refused", classic_IsMetric() == 0);
	h->block = stale;
	h->size = 31;
	CHECK("a handle of 31 bytes is too small for an itl0", classic_IsMetric() == 0);
	h->size = 32;
	resource_of[0] = (struct mock_handle *)(uintptr_t)0x1234;
	CHECK("a pointer in low memory is no handle and never reaches the Memory Manager", classic_IsMetric() == 0 && low_size_calls == 0);
	h->block = (uint8_t *)(uintptr_t)0x1234;
	resource_of[0] = h;
	CHECK("a handle whose master pointer is in low memory has no block", classic_IsMetric() == 0);
	h->block = stale;
	resource_of[0] = (struct mock_handle *)&metric;
	CHECK("a pointer the mock Memory Manager reports as 0 bytes is refused", classic_IsMetric() == 0);
}

static void test_resources_24(void)
{
	void *h;

	zone_fixture();
	memcpy(carbon_itl0, itl0_bytes, 32);
	carbon_state.foreign_size = 32;
	h = classic_GetIntlResource(0);
	CHECK("in a 24-bit application GetIntlResource gives a handle of the zone", h != NULL && carbon_gets == 1
		&& classic_mem_in_zone(&mem, (uint32_t)((uint8_t *)h - arena)));
	CHECK("IsMetric reads it: not metric", classic_IsMetric() == 0);
	carbon_itl0[29] = 0xFF;
	memcpy(gm(classic_get32(h) & MASK24), carbon_itl0, 32);
	CHECK("IsMetric reads the zone's copy: metric", classic_IsMetric() == 1);
	classic24_HLock(h);
	gm((uint32_t)((uint8_t *)h - arena))[0] |= 0x40;  /* BSET #6,(A0): the program sets flag bits in the master pointer itself */
	CHECK("a locked handle with flag bits set by the program still reads", classic_IsMetric() == 1);
	classic_mem_install(NULL);
}

/* ---- dates and times ---- */

/* Seconds since 1 January 1904 of the moments the tests use (computed with Python's datetime) and the day each falls on */
#define T_1946_12_03_0915 1354526100
#define T_1946_12_03_2305_07 1354575907
#define T_1992_01_31 2779660800u
#define T_2000_02_29_NOON 3034670400u
#define T_1917_10_21_0030 435630600
#define T_1900_03_01 (-121046400LL)
#define T_9999_12_31_END 255485145599LL
#define T_0001_01_01 (-60052752000LL)

static char shown[300];

static const char *show(const uint8_t *p)
{
	memcpy(shown, p + 1, p[0]);
	shown[p[0]] = 0;
	return shown;
}

static uint8_t res[256];

#define SAYS(call, want) (memset(res, 0xEE, sizeof res), (call), !strcmp(show(res), (want)))

static void long_secs_be(uint8_t out[8], int64_t v)
{
	classic_put32(out, (uint32_t)((uint64_t)v >> 32));
	classic_put32(out + 4, (uint32_t)v);
}

static struct mock_handle *itl0_with(uint8_t order, uint8_t fmt, uint8_t sep, uint8_t cycle, uint8_t tfmt, uint8_t tsep)
{
	uint8_t b[32];

	memcpy(b, itl0_bytes, 32);
	b[7] = order;
	b[8] = fmt;
	b[9] = sep;
	b[10] = cycle;
	b[11] = tfmt;
	b[20] = tsep;
	return new_handle(b, 32);
}

static struct mock_handle *itl1_with(uint8_t suppress, uint8_t order, uint8_t lead0, uint8_t abbr, const char *st0, const char *st1,
	const char *st2, const char *st3, const char *st4)
{
	uint8_t b[332];
	const char *st[5] = { st0, st1, st2, st3, st4 };
	int i;

	memcpy(b, itl1_bytes, 332);
	b[304] = suppress;
	b[305] = order;
	b[306] = lead0;
	b[307] = abbr;
	for (i = 0; i < 5; i++) {
		memset(b + 308 + 4 * i, 0, 4);
		memcpy(b + 308 + 4 * i, st[i], strlen(st[i]));
	}
	return new_handle(b, 332);
}

static void test_dates_32(void)
{
	uint8_t when[8];
	struct mock_handle *h, *bad;

	reset32();
	CHECK("short date: 12/3/46 (IM Text, Appendix B)", SAYS(classic_IUDateString(T_1946_12_03_0915, 0, res), "12/3/46"));
	CHECK("long date: Tuesday, December 3, 1946 (IM Text, Appendix B)", SAYS(classic_IUDateString(T_1946_12_03_0915, 1, res), "Tuesday, December 3, 1946"));
	CHECK("abbreviated date", SAYS(classic_IUDateString(T_1946_12_03_0915, 2, res), "Tue, Dec 3, 1946"));
	CHECK("a date is unsigned seconds: Friday, January 31, 1992 (IM Text, DateString)",
		SAYS(classic_IUDateString((int32_t)T_1992_01_31, 1, res), "Friday, January 31, 1992")
		&& SAYS(classic_IUDateString((int32_t)T_1992_01_31, 2, res), "Fri, Jan 31, 1992")
		&& SAYS(classic_IUDateString((int32_t)T_1992_01_31, 0, res), "1/31/92"));
	CHECK("1904 starts on a Friday", SAYS(classic_IUDateString(0, 1, res), "Friday, January 1, 1904"));
	CHECK("a leap day", SAYS(classic_IUDateString((int32_t)T_2000_02_29_NOON, 1, res), "Tuesday, February 29, 2000"));
	CHECK("the last second of a 32-bit date: Monday, February 6, 2040",
		SAYS(classic_IUDateString(-1, 1, res), "Monday, February 6, 2040"));
	CHECK("a form that is none of the three gives an empty string", SAYS(classic_IUDateString(0, 3, res), "") && SAYS(classic_IUDateString(0, -1, res), ""));
	classic_IUDateString(0, 0, NULL);

	h = itl0_with(0, 0x80, '/', 255, 0x60, ':');
	CHECK("century: 10/21/1917 and 12/3/1946", SAYS(classic_IUDatePString(T_1917_10_21_0030, 0, res, h), "10/21/1917")
		&& SAYS(classic_IUDatePString(T_1946_12_03_0915, 0, res, h), "12/3/1946"));
	h = itl0_with(0, 0x60, '/', 255, 0x60, ':');
	CHECK("leading zeros in day and month: 12/03/46 and 10/21/17", SAYS(classic_IUDatePString(T_1946_12_03_0915, 0, res, h), "12/03/46")
		&& SAYS(classic_IUDatePString(T_1917_10_21_0030, 0, res, h), "10/21/17"));
	CHECK("a date at the turn of a century has two-digit year 00 and 05", SAYS(classic_IUDatePString((int32_t)T_2000_02_29_NOON, 0, res, h), "02/29/00"));
	{
		static const char *want[6] = { "12/3/46", "3.12.46", "46.12.3", "12.46.3", "3.46.12", "46.3.12" };
		int o;

		for (o = 0; o < 6; o++) {
			h = itl0_with((uint8_t)o, 0, o == 0 ? '/' : '.', 255, 0x60, ':');
			CHECK("dateOrder mdy, dmy, ymd, myd, dym, ydm", SAYS(classic_IUDatePString(T_1946_12_03_0915, 0, res, h), want[o]));
		}
		h = itl0_with(6, 0, '/', 255, 0x60, ':');
		CHECK("a dateOrder beyond ydm is a damaged resource: an empty string", SAYS(classic_IUDatePString(T_1946_12_03_0915, 0, res, h), ""));
	}

	h = itl1_with(0, 0, 0, 3, "", ", ", ". ", " ", "");
	CHECK("lngDateFmt 0: day name, day, month, year (IM Figure B-3)", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "Tuesday, 3. December 1946"));
	h = itl1_with(0xFF, 0, 0, 3, "", ", ", ". ", " ", "");
	CHECK("suppressDay 255 drops the day name and its separator", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "3. December 1946"));
	h = itl1_with(4, 0, 0, 3, "", ", ", ". ", " ", "");
	CHECK("a suppressed element in the middle drops only its own separator", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "Tuesday, 3. 1946"));
	h = itl1_with(1, 0, 0, 3, "", ", ", ". ", " ", "");
	CHECK("suppressDay bit 0 drops the day of the month", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "Tuesday, December 1946"));
	h = itl1_with(2, 0xFF, 0, 3, "", ", ", " ", ", ", "");
	CHECK("suppressDay 2 is the same as 255: December 3, 1946", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "December 3, 1946"));
	h = itl1_with(8, 0xFF, 0, 3, "", ", ", " ", ", ", ".");
	CHECK("the year suppressed: its separator st4 goes, st3 after the day stays", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h),
		"Tuesday, December 3, "));
	h = itl1_with(0, 75, 0, 3, "[", ",", ",", ",", "]");
	CHECK("lngDateFmt as four 2-bit fields from the low bits: year, month, day, week", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h),
		"[1946,December,3,Tuesday]"));
	h = itl1_with(0, 0xFF, 0xFF, 3, "", ", ", " ", ", ", "");
	CHECK("dayLeading0 255 gives a leading zero in the day", SAYS(classic_IUDatePString(T_1946_12_03_0915, 1, res, h), "Tuesday, December 03, 1946"));
	h = itl1_with(0, 0xFF, 0, 20, "", ", ", " ", ", ", "");
	CHECK("an abbrLen longer than the name abbreviates nothing", SAYS(classic_IUDatePString(T_1946_12_03_0915, 2, res, h), "Tuesday, December 3, 1946"));
	h = itl1_with(0, 0xFF, 0, 0, "", ", ", " ", ", ", "");
	CHECK("an abbrLen of 0 leaves the separators alone", SAYS(classic_IUDatePString(T_1946_12_03_0915, 2, res, h), ",  3, 1946"));

	CHECK("a time of day does not change the date", SAYS(classic_IUDateString(T_1946_12_03_2305_07, 1, res), "Tuesday, December 3, 1946"));

	long_secs_be(when, T_1900_03_01);
	CHECK("a LongDateTime before 1904: Thursday, March 1, 1900", SAYS(classic_IULDateString(when, 1, res, NULL), "Thursday, March 1, 1900"));
	long_secs_be(when, T_1900_03_01 - 1);
	CHECK("1900 is not a leap year: the second before is February 28", SAYS(classic_IULDateString(when, 1, res, NULL), "Wednesday, February 28, 1900"));
	{
		static const char *week[7] = { "Thu, Mar 1, 1900", "Fri, Mar 2, 1900", "Sat, Mar 3, 1900", "Sun, Mar 4, 1900", "Mon, Mar 5, 1900",
			"Tue, Mar 6, 1900", "Wed, Mar 7, 1900" };
		int d;

		for (d = 0; d < 7; d++) {
			long_secs_be(when, T_1900_03_01 + d * 86400LL + 43200);
			CHECK("seven consecutive days before 1904 run through the week", SAYS(classic_IULDateString(when, 2, res, NULL), week[d]));
		}
	}
	long_secs_be(when, 4294967296LL);
	CHECK("a LongDateTime beyond 32 bits: Monday, February 6, 2040", SAYS(classic_IULDateString(when, 1, res, NULL), "Monday, February 6, 2040"));
	long_secs_be(when, T_9999_12_31_END);
	CHECK("year 9999", SAYS(classic_IULDateString(when, 1, res, NULL), "Friday, December 31, 9999"));
	long_secs_be(when, T_0001_01_01);
	CHECK("1 January of year 1 was a Monday (proleptic Gregorian)", SAYS(classic_IULDateString(when, 1, res, NULL), "Monday, January 1, 1"));
	long_secs_be(when, INT64_MIN);
	CHECK("the most negative LongDateTime is a string, not an overflow", SAYS(classic_IULDateString(when, 1, res, NULL), show(res)) && res[0] > 0);
	long_secs_be(when, INT64_MAX);
	CHECK("the most positive LongDateTime too", SAYS(classic_IULDateString(when, 0, res, NULL), show(res)) && res[0] > 0);
	CHECK("a NIL LongDateTime gives an empty string", SAYS(classic_IULDateString(NULL, 1, res, NULL), ""));
	long_secs_be(when, 0);
	h = itl0_with(0, 0, '/', 255, 0x60, ':');
	CHECK("IULDateString takes the short date's itl0", SAYS(classic_IULDateString(when, 0, res, h), "1/1/04"));

	/* what GetResource finds is used when the handle is NIL, and the handle given is used without asking */
	get_resource_calls = 0;
	CHECK("a given handle is used without asking the Resource Manager", SAYS(classic_IUDatePString(0, 0, res, h), "1/1/04") && get_resource_calls == 0);
	CHECK("a NIL handle asks for 'itl0' for a short date", SAYS(classic_IUDatePString(0, 0, res, NULL), "1/1/04") && get_resource_calls == 1
		&& last_type == CLASSIC_FOURCC('i', 't', 'l', '0'));
	CHECK("and for 'itl1' for a long date", SAYS(classic_IUDatePString(0, 1, res, NULL), "Friday, January 1, 1904") && last_type == CLASSIC_FOURCC('i', 't', 'l', '1'));

	/* damaged or missing resources give an empty string and read nothing they should not */
	bad = new_handle(itl1_bytes, 331);
	CHECK("an itl1 handle of 331 bytes is too small", SAYS(classic_IUDatePString(0, 1, res, bad), ""));
	bad = new_handle(itl0_bytes, 31);
	CHECK("an itl0 handle of 31 bytes is too small", SAYS(classic_IUDatePString(0, 0, res, bad), "") && SAYS(classic_IUTimePString(0, 0, res, bad), ""));
	free(bad->block);
	bad->block = NULL;
	CHECK("an empty handle gives an empty string", SAYS(classic_IUDatePString(0, 0, res, bad), "") && SAYS(classic_IUTimePString(0, 1, res, bad), ""));
	CHECK("a pointer in low memory is no handle and never reaches the Memory Manager", SAYS(classic_IUDatePString(0, 0, res, (void *)(uintptr_t)0x1234), "")
		&& low_size_calls == 0);
	CHECK("a pointer the mock Memory Manager reports as 0 bytes is refused", SAYS(classic_IUTimePString(0, 0, res, when), ""));
	resource_of[0] = NULL;
	CHECK("no itl0 in the chain: an empty string", SAYS(classic_IUDateString(0, 0, res), "") && SAYS(classic_IUTimeString(0, 0, res), ""));
}

static void test_times_32(void)
{
	uint8_t when[8];
	struct mock_handle *h;

	reset32();
	CHECK("9:15 AM (IM Text, Appendix B)", SAYS(classic_IUTimeString(T_1946_12_03_0915, 0, res), "9:15 AM"));
	CHECK("with seconds", SAYS(classic_IUTimeString(T_1946_12_03_0915, 1, res), "9:15:00 AM"));
	CHECK("11:05:07 PM", SAYS(classic_IUTimeString(T_1946_12_03_2305_07, 1, res), "11:05:07 PM"));
	CHECK("00:30 is 12:30 AM with timeCycle12", SAYS(classic_IUTimeString(T_1917_10_21_0030, 0, res), "12:30 AM"));
	CHECK("noon is 12:00 PM with timeCycle12", SAYS(classic_IUTimeString((int32_t)T_2000_02_29_NOON, 0, res), "12:00 PM"));
	CHECK("midnight is 12:00 AM", SAYS(classic_IUTimeString(0, 0, res), "12:00 AM"));
	h = itl0_with(0, 0, '/', 1, 0x60, ':');
	CHECK("timeCycleZero: midnight and noon are 0:00", SAYS(classic_IUTimePString(0, 0, res, h), "0:00 AM")
		&& SAYS(classic_IUTimePString((int32_t)T_2000_02_29_NOON, 0, res, h), "0:00 PM") && SAYS(classic_IUTimePString(T_1946_12_03_2305_07, 1, res, h), "11:05:07 PM"));
	h = itl0_with(0, 0, '/', 0, 0xE0, '.');
	CHECK("24-hour cycle with leading zeros in all three", SAYS(classic_IUTimePString(T_1946_12_03_0915, 1, res, h), "09.15.00")
		&& SAYS(classic_IUTimePString(T_1946_12_03_2305_07, 1, res, h), "23.05.07") && SAYS(classic_IUTimePString(0, 0, res, h), "00.00"));
	h = itl0_with(0, 0, '/', 255, 0x00, ':');
	CHECK("no leading zeros in minutes and seconds: 11:5:7 PM", SAYS(classic_IUTimePString(T_1946_12_03_2305_07, 1, res, h), "11:5:7 PM"));
	h = itl0_with(0, 0, '/', 255, 0x80, 0);
	CHECK("a timeSep of 0 leaves no separator", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, h), "0915 AM"));
	{
		uint8_t b[32];

		memcpy(b, itl0_bytes, 32);
		b[10] = 0;
		memcpy(b + 21, "Uhr", 3);
		memcpy(b + 25, "Abds", 4);
		h = new_handle(b, 32);
		CHECK("a 24-hour cycle ends with time1Suff before noon and time5Suff after", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, h), "9:15Uhr")
			&& SAYS(classic_IUTimePString(T_1946_12_03_2305_07, 0, res, h), "23:05Abds"));
	}

	long_secs_be(when, T_1900_03_01 + 3661);
	CHECK("IULTimeString before 1904: 1:01:01 AM", SAYS(classic_IULTimeString(when, 1, res, NULL), "1:01:01 AM"));
	long_secs_be(when, T_1900_03_01 - 1);
	CHECK("the second before midnight: 11:59 PM", SAYS(classic_IULTimeString(when, 0, res, NULL), "11:59 PM"));
	long_secs_be(when, INT64_MIN);
	CHECK("the most negative LongDateTime has a time", SAYS(classic_IULTimeString(when, 1, res, NULL), show(res)) && res[0] > 0);
	long_secs_be(when, INT64_MAX);
	CHECK("the most positive LongDateTime has a time", SAYS(classic_IULTimeString(when, 1, res, NULL), show(res)) && res[0] > 0);
	CHECK("a NIL LongDateTime gives an empty string", SAYS(classic_IULTimeString(NULL, 1, res, NULL), ""));
	classic_IUTimeString(0, 0, NULL);
	classic_IULTimeString(when, 0, NULL, NULL);
	classic_IULDateString(NULL, 0, NULL, NULL);
}

static void test_dates_24(void)
{
	void *h, *gone;
	uint8_t b[32];

	zone_fixture();
	memcpy(b, itl0_bytes, 32);
	h = zone_handle(b, 32);
	CHECK("a zone handle's itl0 gives the time", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, h), "9:15 AM"));
	classic24_HLock(h);
	gm((uint32_t)((uint8_t *)h - arena))[0] |= 0x40;  /* the program's own BSET #6,(A0) on the master pointer */
	CHECK("a locked handle whose master pointer carries flag bits", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, h), "9:15 AM"));
	gone = zone_handle(b, 32);
	classic_DisposeHandle(gone);
	CHECK("a disposed zone handle is no handle", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, gone), ""));
	CHECK("a pointer into the zone that is not a handle is no handle", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, gm(ZONE_AT + 0x10010)), ""));
	CHECK("and a pointer outside the zone", SAYS(classic_IUTimePString(T_1946_12_03_0915, 0, res, gm(0x50000)), ""));
	classic_mem_install(NULL);
}

/* ---- GetIntlResourceTable ---- */

static int table_is(int16_t script, int16_t code, void *handle, uint32_t off, uint32_t len)
{
	uint8_t h[4] = { 1, 2, 3, 4 }, o[4] = { 5, 6, 7, 8 }, l[4] = { 9, 10, 11, 12 };

	classic_GetIntlResourceTable(script, code, h, o, l);
	return classic_get32(h) == (uint32_t)(uintptr_t)handle && classic_get32(o) == off && classic_get32(l) == len;
}

static void test_tables(void)
{
	struct mock_handle *h;
	uint8_t b[MAX_ITL];

	reset32();
	CHECK("word-selection table: itl2 header words at 22 and 54 (IM Text, Figure B-4)", table_is(0, 0, resource_of[2], classic_get16(itl2_bytes + 22),
		classic_get16(itl2_bytes + 54)) && classic_get16(itl2_bytes + 22) == 0x54 && classic_get16(itl2_bytes + 54) == 0x24A);
	CHECK("line-break table: words at 24 and 56", table_is(0, 1, resource_of[2], classic_get16(itl2_bytes + 24), classic_get16(itl2_bytes + 56))
		&& classic_get16(itl2_bytes + 24) == 0x29E);
	CHECK("number-parts table: itl4 long at 36 and word at 60 (NItl4Rec)", table_is(0, 2, resource_of[4], classic_get32(itl4_bytes + 36),
		classic_get16(itl4_bytes + 60)) && classic_get32(itl4_bytes + 36) != 0);
	CHECK("untoken table: long at 32 and word at 58", table_is(0, 3, resource_of[4], classic_get32(itl4_bytes + 32), classic_get16(itl4_bytes + 58))
		&& classic_get32(itl4_bytes + 32) != 0);
	CHECK("whitespace table: long at 40 and word at 62", table_is(0, 4, resource_of[4], classic_get32(itl4_bytes + 40), classic_get16(itl4_bytes + 62))
		&& classic_get32(itl4_bytes + 40) != 0);
	CHECK("smSystemScript and smCurrentScript are Roman here", table_is(-1, 0, resource_of[2], 0x54, 0x24A) && table_is(-2, 3, resource_of[4],
		classic_get32(itl4_bytes + 32), classic_get16(itl4_bytes + 58)));
	CHECK("a script Darling does not have: NIL handle, offset 0, length 0", table_is(1, 0, NULL, 0, 0) && table_is(8, 4, NULL, 0, 0));
	CHECK("a table code that is not one: the same", table_is(0, 5, NULL, 0, 0) && table_is(0, -1, NULL, 0, 0));
	classic_GetIntlResourceTable(0, 0, NULL, NULL, NULL);

	memcpy(b, itl2_bytes, itl2_len);
	b[8] = 0xFF, b[9] = 0xFE;
	h = new_handle(b, itl2_len);
	resource_of[2] = h;
	CHECK("an itl2 whose version flag word is not $FFFF has no word-break tables", table_is(0, 0, NULL, 0, 0));
	b[9] = 0xFF;
	free(h->block);
	h->block = calloc(1, itl2_len);
	memcpy(h->block, b, itl2_len);
	CHECK("with the flag $FFFF the table is found", table_is(0, 0, h, 0x54, 0x24A));
	h->block[30] = 0, h->block[31] = 0;
	CHECK("an itl2 of format code 0 (the 6.0.4 header ends at word 30) has none", table_is(0, 0, NULL, 0, 0));
	h->block[31] = 1;
	h->block[22] = 0x80;
	CHECK("an offset is a signed word: $8054 is negative", table_is(0, 0, NULL, 0, 0));
	h->block[22] = 0, h->block[23] = 0x54;
	h->block[54] = 0x7F;
	CHECK("a table that runs past the end of the resource is refused", table_is(0, 0, NULL, 0, 0));
	h->block[54] = 0, h->block[55] = 0;
	CHECK("a table of length 0 is refused", table_is(0, 0, NULL, 0, 0));
	h->block[55] = 0x4A, h->block[54] = 0x02;
	h->size = 63;
	CHECK("an itl2 handle too short for its header is refused", table_is(0, 0, NULL, 0, 0));
	resource_of[2] = NULL;
	CHECK("no itl2 at all", table_is(0, 0, NULL, 0, 0));

	memcpy(b, itl4_bytes, itl4_len);
	classic_put32(b + 36, 0xFFFFFFF0u);
	h = new_handle(b, itl4_len);
	resource_of[4] = h;
	CHECK("an itl4 offset that is negative as a LONGINT is refused", table_is(0, 2, NULL, 0, 0));
	classic_put32(b + 36, (uint32_t)itl4_len - 1);
	free(h->block);
	h->block = calloc(1, itl4_len);
	memcpy(h->block, b, itl4_len);
	h->block[61] = 2;
	CHECK("an itl4 table one byte from the end with length 2 is refused", table_is(0, 2, NULL, 0, 0));
}

/* ---- the comparisons ---- */

static struct { const void *a, *b; int16_t a_len, b_len, a_script, b_script, a_lang, b_lang; const void *itl2; unsigned order_calls, ident_calls; } seen;

int16_t TextOrder(const void *a, const void *b, int16_t a_len, int16_t b_len, int16_t a_script, int16_t b_script, int16_t a_lang, int16_t b_lang)
{
	seen.a = a; seen.b = b; seen.a_len = a_len; seen.b_len = b_len; seen.a_script = a_script; seen.b_script = b_script;
	seen.a_lang = a_lang; seen.b_lang = b_lang;
	seen.order_calls++;
	return -1;
}

int16_t IdenticalText(const void *a, const void *b, int16_t a_len, int16_t b_len, void *itl2)
{
	seen.a = a; seen.b = b; seen.a_len = a_len; seen.b_len = b_len; seen.itl2 = itl2;
	seen.ident_calls++;
	return 1;
}

int16_t ScriptOrder(int16_t a, int16_t b) { return (int16_t)(a * 10 + b); }
int16_t LanguageOrder(int16_t a, int16_t b) { return (int16_t)(a * 100 + b); }

static void test_compares(void)
{
	int itl;
	uint8_t a[2], b[2];

	memset(&seen, 0, sizeof seen);
	CHECK("IUMagString is CompareText on Roman text: TextOrder of script 0 and language 0", classic_IUMagString(a, b, 2, 3) == -1 && seen.a == a
		&& seen.b == b && seen.a_len == 2 && seen.b_len == 3 && seen.a_script == 0 && seen.b_script == 0 && seen.a_lang == 0 && seen.b_lang == 0);
	memset(&seen, 0, sizeof seen);
	CHECK("IUMagPString is the same, whatever itl2 handle", classic_IUMagPString(b, a, 4, 5, &itl) == -1 && seen.a == b && seen.a_len == 4
		&& seen.b_len == 5 && seen.order_calls == 1);
	memset(&seen, 0, sizeof seen);
	CHECK("IUMagIDString is IdenticalText with no itl2", classic_IUMagIDString(a, b, 6, 7) == 1 && seen.a == a && seen.b == b && seen.a_len == 6
		&& seen.b_len == 7 && seen.itl2 == NULL && seen.ident_calls == 1);
}

/* ---- the traps, through the generated glue and the stack the 68k builds ---- */

/* Pushes a call to _Pack6 with the selector on top of the arguments and returns the glue row that serves it, NULL if none */
static const struct classic_glue *pack6_glue(struct thread *t, uint16_t selector)
{
	push16(t, selector);
	thread_call(t);
	return classic_glue_find_selector(&env, 0xA9ED, 0, t->sp + 4, 0);
}

#define STR_AT 0x30000u
#define BUF_A 0x31000u
#define BUF_B 0x31100u

static void test_glue(void)
{
	struct thread t;
	const struct classic_glue *g;
	uint32_t res_at;
	unsigned sel;
	static const struct { uint16_t sel; const char *name; } served[] = {
		{ 0x00, "IUDateString" }, { 0x02, "IUTimeString" }, { 0x04, "IsMetric" }, { 0x06, "GetIntlResource" }, { 0x0A, "IUMagString" },
		{ 0x0C, "IUMagIDString" }, { 0x0E, "IUDatePString" }, { 0x10, "IUTimePString" }, { 0x14, "IULDateString" }, { 0x16, "IULTimeString" },
		{ 0x18, "ClearIntlResourceCache" }, { 0x1A, "IUMagPString" }, { 0x1C, "IUMagIDPString" }, { 0x1E, "IUScriptOrder" },
		{ 0x20, "IULangOrder" }, { 0x22, "IUTextOrder" }, { 0x24, "GetIntlResourceTable" } };

	reset32();
	thread_init(&t);
	for (sel = 0; sel < sizeof served / sizeof served[0]; sel++) {
		thread_init(&t);
		g = pack6_glue(&t, served[sel].sel);
		CHECK("the selector finds its routine", g != NULL && !strcmp(g->name, served[sel].name));
	}
	thread_init(&t);
	CHECK("SetIntlResource (8) and the undocumented selector 0x12 are not served", pack6_glue(&t, 0x08) == NULL);
	thread_init(&t);
	CHECK("IUMystery", pack6_glue(&t, 0x12) == NULL);
	thread_init(&t);
	CHECK("a selector past the last one", pack6_glue(&t, 0x26) == NULL);

	thread_init(&t);
	push32(&t, T_1946_12_03_0915);
	push16(&t, 1 << 8);   /* longDate: a Pascal byte is the high byte of its word */
	push32(&t, STR_AT);
	g = pack6_glue(&t, 0x00);
	CHECK("IUDateString is found", g != NULL);
	memset(gm(STR_AT), 0xEE, 256);
	g->fn(&env, &t.r);
	CHECK("IUDateString: the string is in the caller's buffer", !strcmp(show(gm(STR_AT)), "Tuesday, December 3, 1946"));
	CHECK("the trap returns and pops the selector and the 10 bytes of arguments", pc_of(&t) == RET_ADDR && cg_a(&t.r, 7) == STACK_TOP);

	thread_init(&t);
	push32(&t, T_1946_12_03_2305_07);
	push16(&t, 1 << 8);   /* wantSeconds */
	push32(&t, STR_AT);
	g = pack6_glue(&t, 0x02);
	g->fn(&env, &t.r);
	CHECK("IUTimeString with seconds", !strcmp(show(gm(STR_AT)), "11:05:07 PM") && cg_a(&t.r, 7) == STACK_TOP);

	thread_init(&t);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	g = pack6_glue(&t, 0x04);
	g->fn(&env, &t.r);
	CHECK("IsMetric: the Boolean is the high byte of the result word, FALSE for the U.S.", classic_get16(gm(res_at)) == 0 && cg_a(&t.r, 7) == res_at);

	thread_init(&t);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	push32(&t, BUF_A);
	push32(&t, BUF_B);
	push16(&t, 7);
	push16(&t, 9);
	g = pack6_glue(&t, 0x0A);
	memset(&seen, 0, sizeof seen);
	g->fn(&env, &t.r);
	CHECK("IUMagString: the pointers, the lengths in order, the INTEGER result", classic_get16(gm(res_at)) == 0xFFFF && seen.a == gm(BUF_A)
		&& seen.b == gm(BUF_B) && seen.a_len == 7 && seen.b_len == 9 && cg_a(&t.r, 7) == res_at);

	thread_init(&t);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	push16(&t, 3);
	push16(&t, 4);
	g = pack6_glue(&t, 0x1E);
	g->fn(&env, &t.r);
	CHECK("IUScriptOrder is CarbonCore's ScriptOrder, argument order kept", classic_get16(gm(res_at)) == 34 && cg_a(&t.r, 7) == res_at);

	thread_init(&t);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	push16(&t, 5);
	push16(&t, 6);
	g = pack6_glue(&t, 0x20);
	g->fn(&env, &t.r);
	CHECK("IULangOrder is LanguageOrder", classic_get16(gm(res_at)) == 506);

	thread_init(&t);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	push32(&t, BUF_A);
	push32(&t, BUF_B);
	push16(&t, 1);
	push16(&t, 2);
	push16(&t, 3);
	push16(&t, 4);
	push16(&t, 5);
	push16(&t, 6);
	g = pack6_glue(&t, 0x22);
	memset(&seen, 0, sizeof seen);
	g->fn(&env, &t.r);
	CHECK("IUTextOrder is TextOrder with its eight arguments in order", seen.a == gm(BUF_A) && seen.b == gm(BUF_B) && seen.a_len == 1 && seen.b_len == 2
		&& seen.a_script == 3 && seen.b_script == 4 && seen.a_lang == 5 && seen.b_lang == 6 && classic_get16(gm(res_at)) == 0xFFFF);

	thread_init(&t);
	push16(&t, 0xEEEE);
	push16(&t, 0xEEEE);
	res_at = t.sp;
	push16(&t, 0);
	g = pack6_glue(&t, 0x06);
	g->fn(&env, &t.r);
	CHECK("GetIntlResource takes an INTEGER and returns a handle", g != NULL && cg_a(&t.r, 7) == res_at);
}

int main(void)
{
	load_resources();
	test_resources_32();
	test_resources_24();
	test_dates_32();
	test_times_32();
	test_dates_24();
	test_tables();
	test_compares();
	test_glue();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
