/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Host checks of the Device and Desk Managers' DRVR state and calls. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_driver.h"
#include "classic_glue.h"
#include "classic_mem.h"

#define CHECK(what, condition) do { if (!(condition)) { fprintf(stderr, "FAIL: %s\n", what); failures++; } } while (0)

enum { MEM_SIZE = 0x10000, RESOURCE_HANDLE = 0x100, RESOURCE_DATA = 0x200, FRONT_WINDOW = 0x3000 };
static uint8_t memory[MEM_SIZE];
static uint32_t next_block;
static int failures, released, locks, unlocks, selections;
static uint32_t ticks;
static int16_t window_kind;
static int broken;
static struct { uint32_t proc, pb, dce; int16_t code; unsigned calls; } log_[32];
static struct { uint32_t handle; int32_t size; } allocations[32];
static unsigned nallocations;

unsigned classic_alias_count;
void *classic_alias_pointer(const void *host) { (void)host; return NULL; }

static void remember(uint32_t handle, int32_t size)
{
	allocations[nallocations].handle = handle;
	allocations[nallocations].size = size;
	nallocations++;
}

static int32_t size_of(void *handle)
{
	uint32_t at = (uint32_t)((uint8_t *)handle - memory);
	unsigned i;

	if (at == RESOURCE_HANDLE)
		return broken ? 24 : 96;
	for (i = 0; i < nallocations; i++)
		if (allocations[i].handle == at)
			return allocations[i].size;
	return 0;
}

static void *allocate(int32_t size, int handle)
{
	uint32_t at = next_block;

	if (handle) {
		uint32_t data = at + 4;
		classic_put32(memory + at, data);
		memset(memory + data, 0, (size_t)size);
		next_block = (data + (uint32_t)size + 3) & ~3u;
		remember(at, size);
		return memory + at;
	}
	memset(memory + at, 0, (size_t)size);
	next_block = (at + (uint32_t)size + 3) & ~3u;
	return memory + at;
}

struct classic_mem *classic_mem_peek(void) { return NULL; }
void *classic_NewHandleSysClear(int32_t size) { return allocate(size, 1); }
void *classic_NewPtrSysClear(int32_t size) { return allocate(size, 0); }
void classic_DisposeHandle(void *handle) { (void)handle; }
void classic_DisposePtr(void *ptr) { (void)ptr; }
int8_t classic_HGetState(void *handle) { (void)handle; return 0; }
void classic_HSetState(void *handle, int8_t state) { (void)handle; if (!(state & 0x80)) unlocks++; }
void classic24_HLock(void *handle) { (void)handle; }
void classic24_HUnlock(void *handle) { (void)handle; }
int32_t classic24_GetHandleSize(void *handle) { return size_of(handle); }
void *classic24_GetNamedResource(int32_t type, void *name) { (void)type; (void)name; return NULL; }
void *classic24_Get1Resource(int32_t type, int16_t id) { (void)type; (void)id; return NULL; }
void *classic24_Get1IndResource(int32_t type, int16_t index) { (void)type; (void)index; return NULL; }
void classic24_GetResInfo(void *h, void *id, void *type, void *name) { (void)h; (void)id; (void)type; (void)name; }
void classic24_ReleaseResource(void *handle) { (void)handle; }
uint32_t classic_events_ticks_offset(void) { return 0; }

static int pascal_is(const uint8_t *s, const uint8_t *bytes, size_t length)
{
	return s != NULL && s[0] == length && !memcmp(s + 1, bytes, length);
}

void *GetNamedResource(uint32_t type, const uint8_t *name)
{
	static const uint8_t with_nul[] = { 0, 'T', 'e', 's', 't' };

	return type == 0x44525652u && pascal_is(name, with_nul, sizeof with_nul) ? memory + RESOURCE_HANDLE : NULL;
}

void *Get1Resource(uint32_t type, int16_t id)
{
	return type == 0x44525652u && id == 20 ? memory + RESOURCE_HANDLE : NULL;
}

void *Get1IndResource(uint32_t type, int16_t index)
{
	return type == 0x44525652u && index == 1 ? memory + RESOURCE_HANDLE : NULL;
}

void GetResInfo(void *handle, int16_t *id, uint32_t *type, uint8_t *name)
{
	static const uint8_t resource_name[] = { 5, 0, 'T', 'e', 's', 't' };

	(void)handle;
	if (id) *id = 20;
	if (type) *type = 0x44525652u;
	if (name) memcpy(name, resource_name, sizeof resource_name);
}

int32_t GetHandleSize(void *handle) { return size_of(handle); }
void HLock(void *handle) { (void)handle; locks++; }
void HUnlock(void *handle) { (void)handle; unlocks++; }
void ReleaseResource(void *handle) { (void)handle; released++; }
uint32_t TickCount(void) { return ticks; }
void *FrontWindow(void) { return memory + FRONT_WINDOW; }
int16_t GetWindowKind(void *window) { return window == memory + FRONT_WINDOW ? window_kind : 0; }
void SelectWindow(void *window) { if (window == memory + FRONT_WINDOW) selections++; }
int16_t FindWindow(uint32_t where, void *window)
{
	(void)where;
	*(void **)window = memory + FRONT_WINDOW;
	return 3;
}

static const char *call68k(void *ctx, uint32_t proc, uint32_t info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	uint8_t *pb = memory + args[0], *dce = memory + args[1];
	unsigned n = log_[0].calls++;

	(void)ctx; (void)bufs; (void)nbufs;
	log_[n].proc = proc;
	log_[n].pb = args[0];
	log_[n].dce = args[1];
	log_[n].code = (int16_t)classic_get16(pb + 26);
	CHECK("driver procInfo has D0 result, A0 parameter block and A1 DCE", info == 0x179822u);
	if (proc == RESOURCE_DATA + 32) {
		classic_put32(dce + 30, FRONT_WINDOW);
		classic_put16(dce + 38, 200);
		window_kind = (int16_t)classic_get16(dce + 24);
	}
	*result = 0;
	return NULL;
}

static void make_resource(void)
{
	uint8_t *d = memory + RESOURCE_DATA;
	static const uint8_t name[] = { 5, 0, 'T', 'e', 's', 't' };

	memset(d, 0, 96);
	classic_put32(memory + RESOURCE_HANDLE, RESOURCE_DATA);
	classic_put16(d, 0x6000);       /* dNeedTime | dNeedLock */
	classic_put16(d + 2, 3);
	classic_put16(d + 4, 0x1234);
	classic_put16(d + 6, 200);
	classic_put16(d + 8, broken ? 95 : 32);
	classic_put16(d + 10, 34);
	classic_put16(d + 12, 36);
	classic_put16(d + 14, 38);
	classic_put16(d + 16, 40);
	memcpy(d + 18, name, sizeof name);
}

static void reset(void)
{
	memset(memory, 0, sizeof memory);
	memset(log_, 0, sizeof log_);
	memset(allocations, 0, sizeof allocations);
	next_block = 0x4000;
	nallocations = 0;
	released = locks = unlocks = selections = 0;
	ticks = 100;
	window_kind = 0;
	broken = 0;
	make_resource();
}

static void test_driver_and_desk(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	uint8_t plain[] = { 4, 'T', 'e', 's', 't' }, event[16] = { 0 };
	uint8_t *dce, *table;
	int16_t ref;

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	CHECK("the default unit table has 48 entries", classic_get16(memory + 0x1D2) == 48);
	CHECK("MBarEnable permits the host and accessory menus", classic_get16(memory + 0xA20) == 0xFFFF);
	CHECK("UTableBase points to guest memory", classic_get32(memory + 0x11C) >= 0x4000);
	ref = classic_desk_open(plain);
	CHECK("a name without the resource's leading NUL opens", ref == -21);
	CHECK("the DCE's accessory window is visible to the desk host", classic_desk_any_window());
	CHECK("open entered the DRVR open offset", log_[0].calls == 1 && log_[0].proc == RESOURCE_DATA + 32);
	dce = memory + log_[0].dce;
	CHECK("the DCE fields come from the driver header", classic_get32(dce) == RESOURCE_DATA
		&& classic_get16(dce + 24) == (uint16_t)-21 && classic_get16(dce + 34) == 3
		&& classic_get16(dce + 36) == 0x1234 && classic_get16(dce + 38) == 200);
	table = memory + classic_get32(memory + 0x11C);
	CHECK("the driver's unit table entry is its DCE handle", classic_get32(table + 20 * 4) != 0);
	CHECK("dNeedLock keeps the resource locked", locks == 1 && unlocks == 0);

	ticks = 102;
	classic_desk_task();
	CHECK("accRun is not early", log_[0].calls == 1);
	ticks = 103;
	classic_desk_task();
	CHECK("accRun is sent at dCtlDelay", log_[0].calls == 2 && log_[1].code == 65 && classic_get32(dce + 26) == 106);

	classic_put16(event, 3);
	CHECK("a key event for the front accessory is consumed", classic_desk_event(event) == 1);
	CHECK("accEvent receives the event in csParam", log_[0].calls == 3 && log_[2].code == 64
		&& !memcmp(memory + log_[2].pb + 28, event, sizeof event));
	CHECK("SystemEdit dispatches the documented Cut selector", classic_desk_edit(2) == 1 && log_[3].code == 70);
	CHECK("an accessory menu selection is consumed", classic_desk_menu_selection((200 << 16) | 7) == 1 && log_[4].code == 67
		&& classic_get32(memory + log_[4].pb + 28) == ((200u << 16) | 7));
	CHECK("a second open selects the existing window", classic_desk_open(plain) == ref && selections == 1 && log_[0].calls == 5);

	classic_desk_close(ref);
	CHECK("close sends goodBye before the close routine", log_[0].calls == 7 && log_[5].code == -1 && log_[6].proc == RESOURCE_DATA + 40);
	CHECK("close empties the unit and releases the resource", classic_get32(table + 20 * 4) == 0 && released == 1 && unlocks == 1);
	{
		uint8_t indexed_name[256] = { 0 };

		CHECK("the first resource-map accessory opens and returns its display name",
			classic_desk_open_index(1, indexed_name) == -21 && indexed_name[0] == 4
			&& !memcmp(indexed_name + 1, "Test", 4));
		classic_desk_close_all();
		CHECK("closing all accessories empties the desk host", !classic_desk_any_open());
	}
	classic_driver_shutdown();
}

static void test_calls_and_broken_header(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	uint8_t name[] = { 5, 0, 'T', 'e', 's', 't' };
	uint8_t *pb;
	int16_t ref = 0, err = 0;

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	CHECK("a driver opens by resource ID", classic_driver_open_id(20, name, &ref, &err) && ref == -21 && err == 0);
	pb = classic_NewPtrSysClear(50);
	classic_put16(pb + 24, (uint16_t)ref);
	CHECK("prime uses drvrPrime", classic_driver_dispatch(pb, CLASSIC_DRIVER_PRIME) == 0 && log_[1].proc == RESOURCE_DATA + 34);
	CHECK("control uses drvrCtl", classic_driver_dispatch(pb, CLASSIC_DRIVER_CONTROL) == 0 && log_[2].proc == RESOURCE_DATA + 36);
	CHECK("status uses drvrStatus", classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == 0 && log_[3].proc == RESOURCE_DATA + 38);
	CHECK("KillIO uses drvrCtl with code 1", classic_driver_dispatch(pb, CLASSIC_DRIVER_KILL_IO) == 0
		&& log_[4].proc == RESOURCE_DATA + 36 && log_[4].code == 1);
	(void)classic_driver_close(ref);
	classic_driver_shutdown();

	reset();
	broken = 1;
	make_resource();
	classic_driver_bind(&env, memory);
	CHECK("an out-of-range entry offset is refused before code runs", classic_driver_open_id(20, name, &ref, &err)
		&& err == -26 && log_[0].calls == 0);
	classic_driver_shutdown();
}

int main(void)
{
	test_driver_and_desk();
	test_calls_and_broken_header();
	return failures != 0;
}
