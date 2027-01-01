/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: More Macintosh Toolbox, "Scrap Manager" (ZeroScrap, PutScrap, GetScrap, InfoScrap, LoadScrap, UnloadScrap, the
   ScrapStuff record); Scrap Manager Reference (Not Recommended) and Pasteboard Manager Reference for the Carbon calls under it;
   Multiversal ScrapMgr.yaml (MIT) for the trap words and the signatures. See classic_scrap.h. */
#include "classic_scrap.h"

#include <limits.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"

#define NO_ERR 0
#define PARAM_ERR (-50)
#define NO_TYPE_ERR (-102)
#define TRANSLATED_FLAVOR 2u  /* kScrapFlavorMaskTranslated */

struct flavor_info {
	uint32_t type;
	uint32_t flags;
};

#ifdef CLASSIC_LATE_BIND
/* A ScrapRef of Darling's Scrap Manager is a pointer here */
CLASSIC_LATE(uint32_t, _HIScrapClipboardGeneration, (void), ())
CLASSIC_LATE(int32_t, GetCurrentScrap, (void **scrap), (scrap))
CLASSIC_LATE(int32_t, _HIClearClipboardScrap, (uint32_t *current), (current))
CLASSIC_LATE(int32_t, PutScrapFlavor, (void *scrap, uint32_t type, uint32_t flags, int32_t size, const void *data), (scrap, type, flags, size, data))
CLASSIC_LATE(int32_t, GetScrapFlavorSize, (void *scrap, uint32_t type, int32_t *size), (scrap, type, size))
CLASSIC_LATE(int32_t, GetScrapFlavorData, (void *scrap, uint32_t type, int32_t *size, void *data), (scrap, type, size, data))
CLASSIC_LATE(int32_t, GetScrapFlavorCount, (void *scrap, uint32_t *count), (scrap, count))
CLASSIC_LATE(int32_t, GetScrapFlavorInfoList, (void *scrap, uint32_t *count, struct flavor_info *info), (scrap, count, info))
CLASSIC_LATE(int16_t, MemError, (void), ())

static uint8_t *low;
static int32_t put_total;
static uint32_t generation;
static uint32_t last_poll;
static int refreshing;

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
	generation = 0;
	last_poll = 0;
	put_field16("ScrapState", 1);  /* the scrap is in memory */
}

static void record_generation(uint32_t current)
{
	uint32_t step = generation != 0 && current > generation ? current - generation : 1;

	put_field16("ScrapCount", (uint16_t)(get_field16("ScrapCount") + step));
	generation = current;
}

/* The classic scrap contains the stored flavors and one representation of foreign plain text. */
static int32_t scrap_bytes(int *has_flavors)
{
	void *scrap = NULL;
	uint32_t count = 0, i;
	int32_t total = 0;
	struct flavor_info *info;
	int translated_text = 0;

	if (GetCurrentScrap(&scrap) != NO_ERR || GetScrapFlavorCount(scrap, &count) != NO_ERR)
		return put_total;
	*has_flavors = count != 0;
	if (count == 0)
		return 0;
	info = calloc(count, sizeof(*info));
	if (info == NULL)
		return put_total;
	if (GetScrapFlavorInfoList(scrap, &count, info) != NO_ERR) {
		free(info);
		return put_total;
	}
	for (i = 0; i < count; i++) {
		if (info[i].type == 0x54455854u /* 'TEXT' */ && (info[i].flags & TRANSLATED_FLAVOR))
			translated_text = 1;
	}
	for (i = 0; i < count; i++) {
		int32_t size = 0;
		uint32_t type = info[i].type;

		if ((info[i].flags & TRANSLATED_FLAVOR) && type != 0x54455854u)
			continue;
		if (translated_text && (type == 0x75746638u || type == 0x75743136u || type == 0x75747874u))
			continue;  /* 'utf8', 'ut16' and 'utxt' are represented by 'TEXT' */
		if (GetScrapFlavorSize(scrap, type, &size) == NO_ERR && size > 0)
			total = size <= INT32_MAX - total ? total + size : INT32_MAX;
	}
	free(info);
	return total;
}

void classic_scrap_refresh(int point)
{
	struct timespec now;
	uint32_t current, tick;

	if (low == NULL || refreshing)
		return;
	tick = clock_gettime(CLOCK_MONOTONIC, &now) == 0 ?
		(uint32_t)now.tv_sec * 1000u + (uint32_t)now.tv_nsec / 1000000u : last_poll + 100u;
	/* Poll at most ten times per second while idle. Input and explicit scrap calls
	   can observe the current scrap immediately. */
	if (point == CLASSIC_SCRAP_POLL && tick - last_poll < 100u)
		return;
	last_poll = tick;
	refreshing = 1;
	current = _HIScrapClipboardGeneration();
	if (current != 0 && (current != generation || point == CLASSIC_SCRAP_INFO)) {
		int has_flavors = 0;
		int32_t bytes = scrap_bytes(&has_flavors);

		if (current != generation) {
			if (generation != 0 || has_flavors)
				record_generation(current);
			else
				generation = current;
		}
		put_total = bytes;
		put_field32("ScrapSize", (uint32_t)put_total);
	}
	refreshing = 0;
}

int32_t classic_scrap_ZeroScrap(void)
{
	uint32_t current;
	int32_t status = _HIClearClipboardScrap(&current);

	if (status == NO_ERR) {
		record_generation(current);
		put_total = 0;
		put_field32("ScrapSize", 0);
		put_field16("ScrapState", 1);
	}
	return status;
}

void classic_scrap_note_put(int32_t length)
{
	put_total = length <= INT32_MAX - put_total ? put_total + length : INT32_MAX;
	put_field32("ScrapSize", (uint32_t)put_total);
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
	if (status == NO_ERR)
		classic_scrap_note_put(length);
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
			if (got != size)
				return NO_TYPE_ERR;
		}
	}
	if (offset != NULL)
		*offset = 0;
	return size;
}

void *classic_scrap_InfoScrap(void)
{
	uint32_t at;

	classic_scrap_refresh(CLASSIC_SCRAP_INFO);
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
void classic_scrap_refresh(int point) { (void)point; }
void classic_scrap_note_put(int32_t length) { (void)length; }
int32_t classic_scrap_ZeroScrap(void) { return 0; }
int32_t classic_scrap_PutScrap(int32_t length, uint32_t type, void *source) { (void)length; (void)type; (void)source; return 0; }
int32_t classic_scrap_GetScrap(void *h, uint32_t type, int32_t *offset) { (void)h; (void)type; (void)offset; return -102; }
void *classic_scrap_InfoScrap(void) { return NULL; }
int32_t classic_scrap_LoadScrap(void) { return 0; }
int32_t classic_scrap_UnloadScrap(void) { return 0; }

#endif
