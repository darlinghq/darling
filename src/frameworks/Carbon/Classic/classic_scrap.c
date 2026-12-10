/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: More Macintosh Toolbox, "Scrap Manager" (ZeroScrap, PutScrap, GetScrap, InfoScrap, LoadScrap, UnloadScrap, the
   ScrapStuff record); Scrap Manager Reference (Not Recommended) and Pasteboard Manager Reference for the Carbon calls under it;
   Multiversal ScrapMgr.yaml (MIT) for the trap words and the signatures. See classic_scrap.h. */
#include "classic_scrap.h"

#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"

#define NO_ERR 0
#define PARAM_ERR (-50)
#define NO_TYPE_ERR (-102)  /* the stub's answer for a scrap with no such flavor, as Carbon's noTypeErr */
#define MAX_FLAVORS 64u

struct flavor_info {
	uint32_t type;
	uint32_t flags;
};

#ifdef CLASSIC_LATE_BIND
/* A ScrapRef of Darling's Scrap Manager is a pointer here */
CLASSIC_LATE(int32_t, GetCurrentScrap, (void **scrap), (scrap))
CLASSIC_LATE(int32_t, ClearCurrentScrap, (void), ())
CLASSIC_LATE(int32_t, PutScrapFlavor, (void *scrap, uint32_t type, uint32_t flags, int32_t size, const void *data), (scrap, type, flags, size, data))
CLASSIC_LATE(int32_t, GetScrapFlavorSize, (void *scrap, uint32_t type, int32_t *size), (scrap, type, size))
CLASSIC_LATE(int32_t, GetScrapFlavorData, (void *scrap, uint32_t type, int32_t *size, void *data), (scrap, type, size, data))
CLASSIC_LATE(int32_t, GetScrapFlavorCount, (void *scrap, uint32_t *count), (scrap, count))
CLASSIC_LATE(int32_t, GetScrapFlavorInfoList, (void *scrap, uint32_t *count, struct flavor_info *info), (scrap, count, info))
CLASSIC_LATE(int16_t, MemError, (void), ())

static uint8_t *low;
static int32_t put_total;  /* what the program put since it last cleared the scrap */

static int32_t field_at(const char *name, uint32_t size, uint32_t *at)
{
	struct classic_error err;

	return low != NULL && classic_lowmem_address(name, size, at, &err) == CLASSIC_OK;
}

static void put_field32(const char *name, uint32_t v)
{
	uint32_t at;

	if (field_at(name, 4, &at))
		classic_put32(low + at, v);
}

static void put_field16(const char *name, uint16_t v)
{
	uint32_t at;

	if (field_at(name, 2, &at))
		classic_put16(low + at, v);
}

static uint32_t get_field16(const char *name)
{
	uint32_t at;

	return field_at(name, 2, &at) ? classic_get16(low + at) : 0;
}

void classic_scrap_bind(uint8_t *lowmem)
{
	low = lowmem;
	put_total = 0;
	put_field16("ScrapState", 1);  /* the scrap is in memory */
}

/* The scrap's size: the bytes of all of its flavors (the Carbon scrap is the clipboard, which another program may have filled) */
static int32_t scrap_bytes(void *scrap)
{
	struct flavor_info info[MAX_FLAVORS];
	uint32_t count = MAX_FLAVORS, i;
	int32_t total = 0;

	if (GetScrapFlavorInfoList(scrap, &count, info) != NO_ERR)
		return put_total;
	for (i = 0; i < count && i < MAX_FLAVORS; i++) {
		int32_t size = 0;

		if (GetScrapFlavorSize(scrap, info[i].type, &size) == NO_ERR && size > 0)
			total += size;
	}
	return total;
}

static void refresh_stuff(void)
{
	void *scrap = NULL;

	if (GetCurrentScrap(&scrap) == NO_ERR && scrap != NULL)
		put_total = scrap_bytes(scrap);
	put_field32("ScrapSize", (uint32_t)put_total);
}

int32_t classic_scrap_ZeroScrap(void)
{
	int32_t status = ClearCurrentScrap();

	if (status == NO_ERR) {
		put_total = 0;
		put_field32("ScrapSize", 0);
		put_field16("ScrapCount", (uint16_t)(get_field16("ScrapCount") + 1u));
		put_field16("ScrapState", 1);
	}
	return status;
}

/* A negative length is paramErr with no Carbon call: -1 would be Carbon's kScrapFlavorSizeUnknown, a promise Darling cannot keep. The
   scrap has to have been cleared first, as for the classic call; Carbon answers needClearScrapErr if it was not. */
int32_t classic_scrap_PutScrap(int32_t length, uint32_t type, void *source)
{
	void *scrap = NULL;
	int32_t status;

	if (length < 0)
		return PARAM_ERR;
	status = GetCurrentScrap(&scrap);
	if (status != NO_ERR)
		return status;
	status = PutScrapFlavor(scrap, type, 0, length, source);
	if (status == NO_ERR) {
		put_total += length;
		put_field32("ScrapSize", (uint32_t)put_total);
	}
	return status;
}

int32_t classic_scrap_GetScrap(void *h, uint32_t type, int32_t *offset)
{
	void *scrap = NULL;
	int32_t size = 0, status = GetCurrentScrap(&scrap);

	if (status != NO_ERR)
		return status;
	status = GetScrapFlavorSize(scrap, type, &size);
	if (status != NO_ERR)
		return status;
	if (h != NULL) {
		int16_t err;

		classic_SetHandleSize(h, size);
		err = MemError();
		if (err != 0)
			return err;
		if (size != 0) {
			int32_t got = size;

			status = GetScrapFlavorData(scrap, type, &got, *(void **)h);
			if (status != NO_ERR)
				return status;
		}
	}
	if (offset != NULL)
		*offset = 0;
	return size;
}

void *classic_scrap_InfoScrap(void)
{
	uint32_t at;

	refresh_stuff();
	return field_at("ScrapSize", 4, &at) ? low + at : NULL;
}

/* The scrap stays in memory: LoadScrap and UnloadScrap, which move it between the scrap file and memory, have nothing to do */
int32_t classic_scrap_LoadScrap(void)
{
	put_field16("ScrapState", 1);
	return NO_ERR;
}

int32_t classic_scrap_UnloadScrap(void)
{
	return NO_ERR;
}

#else

void classic_scrap_bind(uint8_t *lowmem) { (void)lowmem; }
int32_t classic_scrap_ZeroScrap(void) { return 0; }
int32_t classic_scrap_PutScrap(int32_t length, uint32_t type, void *source) { (void)length; (void)type; (void)source; return 0; }
int32_t classic_scrap_GetScrap(void *h, uint32_t type, int32_t *offset) { (void)h; (void)type; (void)offset; return -102; }
void *classic_scrap_InfoScrap(void) { return NULL; }
int32_t classic_scrap_LoadScrap(void) { return 0; }
int32_t classic_scrap_UnloadScrap(void) { return 0; }

#endif
