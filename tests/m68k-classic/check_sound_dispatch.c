/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The _SoundDispatch calls that take a handle (classic_sound.c): with a zone of the program's own, CarbonSound gets a copy in a handle of
   Darling's and the program's handle gets what changed; without one, the program's handle goes to CarbonSound as it is. CarbonSound, the
   Memory Manager and the zone are mocks. Plain C11, no guest. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_mem.h"
#include "classic_sound.h"
#include "classic_sounddrv.h"

static int checks, failures;
#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

/* the guest's memory: a master pointer at MASTER_AT and the blocks it points at */
enum { ARENA = 0x40000, MASTER_AT = 0x20000, BLOCK_AT = 0x20100, MOVED_AT = 0x21000, ADDRESS = 0x00FFFFFF };
#define FLAGS 0x80000000u

static uint8_t arena[ARENA];
static struct classic_glue_env env = { .base = arena, .addr_mask = ADDRESS };
static struct classic_zone zone;
static struct classic_mem mem;
static int with_zone, no_room, darling_handles;
static int32_t zone_size;

struct classic_mem *classic_mem_peek(void)
{
	mem.env = &env;
	mem.zone = with_zone ? &zone : NULL;
	return &mem;
}

uint32_t classic_zone_deref(const struct classic_zone *z, uint32_t h)
{
	(void)z;
	return classic_get32(arena + h) & ADDRESS;
}

int32_t classic24_GetHandleSize(void *h) { (void)h; return zone_size; }

/* the block moves, as a relocatable block that grows may */
void classic_SetHandleSize(void *h, int32_t size)
{
	uint32_t from = classic_get32(h) & ADDRESS;

	if (no_room)
		return;
	memmove(arena + MOVED_AT, arena + from, (size_t)(size < zone_size ? size : zone_size));
	classic_put32(h, FLAGS | MOVED_AT);
	zone_size = size;
}

/* Darling's Memory Manager: the size is kept before the master pointer */
struct handle {
	void *data;
	long size;
};

static void *mock_NewHandle(long size)
{
	struct handle *h = malloc(sizeof *h);

	h->data = calloc(1, (size_t)size + 1);
	h->size = size;
	darling_handles++;
	return h;
}

static long mock_GetHandleSize(void *h) { return ((struct handle *)h)->size; }

static void mock_DisposeHandle(void *h)
{
	free(((struct handle *)h)->data);
	free(h);
	darling_handles--;
}

/* CarbonSound */
static void *seen_handle;
static uint8_t seen[128];
static long seen_size;
static int16_t answer;

static void see(void *h)
{
	seen_handle = h;
	seen_size = 0;
	if (with_zone && h != NULL) {
		seen_size = mock_GetHandleSize(h);
		memcpy(seen, ((struct handle *)h)->data, (size_t)seen_size);
	}
}

static int16_t mock_GetSoundHeaderOffset(void *sound, void *offset)
{
	(void)offset;
	see(sound);
	return answer;
}

static int16_t mock_SetSoundPreference(int32_t type, void *name, void *settings)
{
	(void)type, (void)name;
	see(settings);
	return answer;
}

static void replace(void *h, const char *bytes, long size)
{
	struct handle *to = h;

	free(to->data);
	to->data = malloc((size_t)size);
	memcpy(to->data, bytes, (size_t)size);
	to->size = size;
}

static int16_t mock_GetSoundPreference(int32_t type, void *name, void *settings)
{
	(void)type, (void)name;
	see(settings);
	if (with_zone && answer == 0)
		replace(settings, "preference", 10);
	return answer;
}

static int16_t mock_SetupSndHeader(void *sound, int16_t channels, int32_t rate, int16_t sample_size, int32_t compression,
	int16_t base_note, long bytes, void *header_length)
{
	(void)channels, (void)rate, (void)sample_size, (void)compression, (void)base_note, (void)bytes, (void)header_length;
	see(sound);
	if (with_zone && sound != NULL && answer == 0)
		replace(sound, "header of a sound", 17);
	return sound == NULL ? -109 : answer;
}

static void *seen_filter;

static int16_t mock_SndRecord(void *filter, uint32_t corner, uint32_t quality, void *sound)
{
	seen_filter = filter;
	return corner == 0x00100020u && quality == 0x62657374u && sound != NULL ? -2004 : -50;
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct {
		const char *name;
		void (*fn)(void);
	} table[] = {
#define ENTRY(f) { #f, (void (*)(void))mock_##f }
		ENTRY(NewHandle), ENTRY(GetHandleSize), ENTRY(DisposeHandle), ENTRY(GetSoundHeaderOffset), ENTRY(SetSoundPreference),
		ENTRY(GetSoundPreference), ENTRY(SetupSndHeader), ENTRY(SndRecord),
	};
	size_t i;

	for (i = 0; i < sizeof table / sizeof table[0]; i++)
		if (!strcmp(table[i].name, name))
			return table[i].fn;
	printf("FAIL: unexpected import %s\n", name);
	exit(1);
}

/* what the rest of classic_sound.c needs and these calls do not reach */
unsigned classic_alias_count;
void *classic_alias_window(const void *storage) { (void)storage; return NULL; }
void *classic_alias_pointer(const void *host) { (void)host; return NULL; }
const struct classic_glue_env *classic_callable_enter(void) { return NULL; }
void classic_callable_leave(void) {}
void classic_sd_bind(const struct classic_glue_env *e) { (void)e; }
void classic_sd_start(void) {}
void classic_sd_set_sink(classic_sd_sink_fn sink) { (void)sink; }
void classic_sd_set_completion(classic_sd_done_fn fn) { (void)fn; }

static void *program_handle(const char *bytes, int32_t size)
{
	memset(arena + BLOCK_AT, 0, 64);
	memcpy(arena + BLOCK_AT, bytes, (size_t)size);
	classic_put32(arena + MASTER_AT, FLAGS | BLOCK_AT);
	zone_size = size;
	return arena + MASTER_AT;
}

static const uint8_t *block(void) { return arena + (classic_get32(arena + MASTER_AT) & ADDRESS); }

int main(void)
{
	void *h = program_handle("sound", 5);
	long offset = 0;

	answer = 0;
	with_zone = 0;
	CHECK("no zone: the handle itself", classic_GetSoundHeaderOffset(h, &offset) == 0 && seen_handle == h);
	CHECK("no zone: preference", classic_GetSoundPreference(1, NULL, h) == 0 && seen_handle == h && darling_handles == 0);

	with_zone = 1;
	CHECK("offset from a copy", classic_GetSoundHeaderOffset(h, &offset) == 0 && seen_handle != h && seen_size == 5 && !memcmp(seen, "sound", 5));
	CHECK("set preference copies the settings", classic_SetSoundPreference(1, NULL, h) == 0 && seen_size == 5 && !memcmp(seen, "sound", 5));
	CHECK("NULL settings stay NULL", classic_SetSoundPreference(1, NULL, NULL) == 0 && seen_handle == NULL);

	CHECK("get preference resizes and fills the handle",
		classic_GetSoundPreference(1, NULL, h) == 0 && zone_size == 10 && !memcmp(block(), "preference", 10));
	answer = -192;
	h = program_handle("old", 3);
	CHECK("a failed call leaves the handle", classic_GetSoundPreference(1, NULL, h) == -192 && zone_size == 3 && !memcmp(block(), "old", 3));
	answer = 0;
	no_room = 1;
	CHECK("no room in the zone is memFullErr", classic_GetSoundPreference(1, NULL, h) == -108);
	no_room = 0;

	h = program_handle("sound", 5);
	CHECK("sound header into the handle",
		classic_SetupSndHeader(h, 1, 0, 8, 0, 60, 0, NULL) == 0 && seen_size == 5 && zone_size == 17 && !memcmp(block(), "header of a sound", 17));
	classic_put32(arena + MASTER_AT, 0);
	CHECK("an empty handle is nilHandleErr", classic_SetupSndHeader(h, 1, 0, 8, 0, 60, 0, NULL) == -109);
	CHECK("every copy is disposed", darling_handles == 0);
	seen_filter = arena;
	CHECK("SndRecord answers as CarbonSound does, without the 68k filter",
		classic_SndRecord(0x1000, 0x00100020u, 0x62657374u, arena) == -2004 && seen_filter == NULL);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
