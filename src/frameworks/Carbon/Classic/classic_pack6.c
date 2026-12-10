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
#else
void *GetResource(uint32_t type, int16_t id);
int32_t GetHandleSize(void *h);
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
