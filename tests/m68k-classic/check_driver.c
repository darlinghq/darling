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

enum { MEM_SIZE = 0x10000, RESOURCE_HANDLE = 0x100, RESOURCE_DATA = 0x200, GUEST_WINDOW = 0x3000 };
static uint8_t memory[MEM_SIZE];
static uint8_t native_window_record[156], other_window_record[156], port_a, port_b;
static uint32_t next_block;
static int failures, released, locks, unlocks, selections, shows, drags, drag_has_bounds, tracks;
static uint32_t ticks;
static int16_t find_part;
static int broken, track_result;
static int16_t close_result;
static void *front_window, *current_port;
static struct { uint32_t proc, pb, dce, param; int16_t code; uint16_t event_what; } log_[64];
static unsigned log_count;
static struct { uint32_t handle; int32_t size; } allocations[32];
static unsigned nallocations;

unsigned classic_alias_count;
void *classic_alias_pointer(const void *host) { (void)host; return NULL; }
void *classic_window_native(const void *window) { return window == memory + GUEST_WINDOW ? native_window_record : (void *)window; }
void *classic_window_guest(const void *window) { return window == native_window_record ? memory + GUEST_WINDOW : (void *)window; }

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
/* A disposed block is poisoned, as memory given to someone else. */
void classic_DisposeHandle(void *handle) { memset(memory + classic_get32(handle), 0xA5, 40); classic_put32(handle, 0); }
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
static int self_close_in, move_dce_in_open, running, released_while_running;
static uint32_t moved_dce;
uint32_t classic_events_ticks_offset(void) { return 1000; }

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
void ReleaseResource(void *handle)
{
	(void)handle;
	released++;
	released_while_running += running != 0;
	memset(memory + RESOURCE_DATA, 0xA5, 96);
	classic_put32(memory + RESOURCE_HANDLE, 0);
}
uint32_t TickCount(void) { return ticks; }
/* one drive with a disk that cannot be read */
int _FSGetFloppyDisk(int16_t drive, uint8_t *disk, int16_t *identity);
int32_t _FSReadFloppyTrack(int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size);
uint8_t _FSEjectFloppy(int16_t drive);
int _FSGetFloppyDisk(int16_t drive, uint8_t *disk, int16_t *identity)
{
	static const uint8_t format[8] = { 1, 0, 80, 2, 1 };

	memcpy(disk, format, sizeof format);
	*identity = -101;
	return drive == 1 ? 1 : -1;
}
int32_t _FSReadFloppyTrack(int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size)
{
	(void)drive; (void)cylinder; (void)side; (void)buffer; (void)size;
	return -1;
}
uint8_t _FSEjectFloppy(int16_t drive) { (void)drive; return 0; }
void *FrontWindow(void) { return front_window; }
void ShowWindow(void *window) { if (window == native_window_record) shows++; }
void SelectWindow(void *window) { if (window == native_window_record) { selections++; front_window = window; } }
int16_t FindWindow(uint32_t where, void *window)
{
	(void)where;
	*(void **)window = native_window_record;
	return find_part;
}
void DragWindow(void *window, uint32_t where, const void *bounds) { (void)where; if (window == native_window_record) { drags++; drag_has_bounds = bounds != NULL; } }
uint8_t TrackGoAway(void *window, uint32_t where) { (void)where; if (window == native_window_record) tracks++; return (uint8_t)track_result; }
void *GetGrayRgn(void) { return other_window_record; }
void *GetRegionBounds(void *region, void *bounds)
{
	int16_t *rect = bounds;

	if (region == other_window_record) {
		rect[0] = 0;
		rect[1] = 0;
		rect[2] = 480;
		rect[3] = 640;
	}
	return bounds;
}
void GetPort(void **port) { *port = current_port; }
void SetPort(void *port) { current_port = port; }

static const char *call68k(void *ctx, uint32_t proc, uint32_t info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	uint8_t *pb = memory + args[0], *dce = memory + args[1];
	unsigned n = log_count++;

	(void)ctx; (void)bufs; (void)nbufs;
	log_[n].proc = proc;
	log_[n].pb = args[0];
	log_[n].dce = args[1];
	log_[n].code = (int16_t)classic_get16(pb + 26);
	log_[n].param = classic_get32(pb + 28);
	if (log_[n].code == 64 && log_[n].param < MEM_SIZE)
		log_[n].event_what = classic_get16(memory + log_[n].param);
	current_port = &port_b;
	CHECK("driver procInfo has D0 result, A0 parameter block and A1 DCE", info == 0x179822u);
	if (proc == RESOURCE_DATA + 32) {
		classic_put32(dce + 30, GUEST_WINDOW);
		classic_put16(dce + 38, 200);
		classic_put16(memory + GUEST_WINDOW + 108, classic_get16(dce + 24));
		if (move_dce_in_open) {
			uint32_t table = classic_get32(memory + 0x11C), handle = classic_get32(memory + table + 4 * 20);

			moved_dce = next_block;
			next_block += 40;
			memcpy(memory + moved_dce, dce, 40);
			memset(dce, 0xA5, 40);
			classic_put32(memory + handle, moved_dce);
		}
	}
	/* CloseDeskAcc on itself: self_close_in is -1 for the open routine, else the csCode */
	if ((self_close_in == -1 && proc == RESOURCE_DATA + 32)
		|| (self_close_in > 0 && proc == RESOURCE_DATA + 36 && log_[n].code == self_close_in)) {
		running++;
		classic_desk_close((int16_t)classic_get16(dce + 24));
		running--;
		CHECK("the code of a driver that closed itself is still there", classic_get32(memory + RESOURCE_HANDLE) == RESOURCE_DATA
			&& memory[RESOURCE_DATA + 18] == 5);
	}
	*result = proc == RESOURCE_DATA + 40 ? (uint32_t)(int32_t)close_result : 0;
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
	released = locks = unlocks = selections = shows = drags = drag_has_bounds = tracks = 0;
	log_count = 0;
	ticks = 100;
	find_part = 3;
	track_result = 0;
	close_result = 0;
	self_close_in = move_dce_in_open = running = released_while_running = 0;
	front_window = native_window_record;
	current_port = &port_a;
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
	CHECK("JIODone returns to the driver's caller", classic_get32(memory + 0x8FC) != 0
		&& classic_get16(memory + classic_get32(memory + 0x8FC)) == 0x4E75);
	CHECK("the default unit table has 48 entries", classic_get16(memory + 0x1D2) == 48);
	CHECK("MBarEnable is zero while the application owns the menu bar", classic_get16(memory + 0xA20) == 0);
	CHECK("UTableBase points to guest memory", classic_get32(memory + 0x11C) >= 0x4000);
	ref = classic_desk_open(plain);
	CHECK("a name without the resource's leading NUL opens", ref == -21);
	CHECK("OpenDeskAcc restores the calling graphics port", current_port == &port_a);
	CHECK("the DCE's accessory window is visible to the desk host", classic_desk_any_window());
	CHECK("OpenDeskAcc displays the window the accessory made", shows == 1 && selections == 1);
	selections = 0;
	CHECK("open entered the DRVR open offset", log_count == 1 && log_[0].proc == RESOURCE_DATA + 32);
	dce = memory + log_[0].dce;
	CHECK("the DCE fields come from the driver header", classic_get32(dce) == RESOURCE_DATA
		&& classic_get16(dce + 24) == (uint16_t)-21 && classic_get16(dce + 34) == 3
		&& classic_get16(dce + 36) == 0x1234 && classic_get16(dce + 38) == 200);
	table = memory + classic_get32(memory + 0x11C);
	CHECK("the driver's unit table entry is its DCE handle", classic_get32(table + 20 * 4) != 0);
	CHECK("dNeedLock keeps the resource locked", locks == 1 && unlocks == 0);
	CHECK("a native window maps back to the guest WindowRecord and its windowKind", classic_desk_window(native_window_record, NULL));

	ticks = 102;
	classic_desk_task();
	CHECK("accRun is not early, while accCursor is sent to the active accessory", log_count == 2 && log_[1].code == 66);
	ticks = 103;
	classic_desk_task();
	CHECK("accRun is sent at dCtlDelay and accCursor still follows", log_count == 4 && log_[2].code == 65 && log_[3].code == 66
		&& classic_get32(dce + 26) == 106);
	classic_put16(dce + 4, 0);
	classic_put16(dce + 34, 9);
	classic_put32(dce + 26, 104);
	ticks = 104;
	classic_desk_task();
	CHECK("SystemTask reads the live dCtlFlags and suppresses accRun", log_count == 5 && log_[4].code == 66);
	classic_put16(dce + 4, 0x2000);
	classic_desk_task();
	CHECK("SystemTask reads the live dCtlDelay", log_count == 7 && log_[5].code == 65 && log_[6].code == 66
		&& classic_get32(dce + 26) == 113);

	classic_put16(event, 3);
	classic_put16(dce + 36, 1u << 3);
	CHECK("a key event for the front accessory is consumed", classic_desk_event(event) == 1);
	CHECK("accEvent csParam contains a guest pointer to the event, not an inline copy", log_count == 8 && log_[7].code == 64
		&& log_[7].param >= 0x4000 && log_[7].event_what == 3);
	CHECK("desk control restores the calling graphics port", current_port == &port_a);
	classic_put16(dce + 36, 0);
	CHECK("SystemEvent reads the live dCtlEMask", classic_desk_event(event) == 0 && log_count == 8);
	classic_put16(event, 1);
	classic_put16(dce + 36, 0xFFFF);
	CHECK("SystemEvent always leaves mouse-down for FindWindow and SystemClick", classic_desk_event(event) == 0 && log_count == 8);
	classic_put16(event, 7);
	CHECK("SystemEvent leaves disk-inserted events for the application", classic_desk_event(event) == 0 && log_count == 8);
	classic_put16(event, 6);
	classic_put32(event + 2, GUEST_WINDOW);
	classic_put16(dce + 36, 1u << 6);
	front_window = other_window_record;
	CHECK("an update event is routed by its guest window", classic_desk_event(event) == 1 && log_[8].event_what == 6);
	front_window = native_window_record;
	classic_put32(dce + 30, 0);
	CHECK("the guest WindowRecord's negative windowKind identifies the accessory", classic_desk_event(event) == 1 && log_[9].event_what == 6);
	classic_put32(dce + 30, GUEST_WINDOW);

	classic_put16(event, 1);
	classic_put32(event + 10, 0x00100020);
	find_part = 3;
	front_window = native_window_record;
	classic_desk_click(event, memory + GUEST_WINDOW);
	CHECK("SystemClick sends an active content click as accEvent", log_count == 11 && log_[10].event_what == 1);
	front_window = other_window_record;
	classic_desk_click(event, memory + GUEST_WINDOW);
	CHECK("SystemClick brings inactive content to the front without sending the click", selections == 1 && log_count == 11
		&& front_window == native_window_record);
	find_part = 4;
	classic_desk_click(event, memory + GUEST_WINDOW);
	CHECK("SystemClick delegates a title-bar click to DragWindow with screen bounds", drags == 1 && drag_has_bounds);
	find_part = 6;
	track_result = 0;
	classic_desk_click(event, memory + GUEST_WINDOW);
	CHECK("SystemClick tracks the go-away box without closing when released outside", tracks == 1 && classic_desk_any_open());

	classic_put16(memory + 0xA20, 0);
	CHECK("a menu matching dCtlMenu is sent while the application owns the bar", classic_desk_menu_selection((200 << 16) | 7) == 1
		&& log_[11].code == 67 && log_[11].param == ((200u << 16) | 7));
	classic_put16(memory + 0xA20, 200);
	CHECK("MBarEnable routes every current menu to its owning accessory", classic_desk_menu_selection((129 << 16) | 3) == 1
		&& log_[12].code == 67 && log_[12].param == ((129u << 16) | 3));
	CHECK("SystemEdit dispatches the documented Cut selector", classic_desk_edit(2) == 1 && log_[13].code == 70);
	CHECK("a second open selects the existing native window", classic_desk_open(plain) == ref && selections == 2 && log_count == 14);

	close_result = -24;
	classic_desk_close(ref);
	CHECK("closErr leaves the driver installed and sends no goodBye", log_count == 15 && log_[14].proc == RESOURCE_DATA + 40
		&& classic_get32(table + 20 * 4) != 0 && classic_desk_any_open() && released == 0);
	close_result = 0;
	classic_desk_close(ref);
	CHECK("a successful CloseDeskAcc is only the close routine", log_count == 16 && log_[15].proc == RESOURCE_DATA + 40
		&& classic_get32(table + 20 * 4) == 0 && released == 1 && unlocks == 1);
	CHECK("close restores the calling graphics port", current_port == &port_a);
	{
		uint8_t indexed_name[256] = { 0 };

		make_resource();  /* the released resource is loaded again */
		CHECK("the first resource-map accessory opens and returns its display name",
			classic_desk_open_index(1, indexed_name) == -21 && indexed_name[0] == 4
			&& !memcmp(indexed_name + 1, "Test", 4));
		dce = memory + log_[16].dce;
		classic_put16(dce + 4, 0x1000);
		classic_driver_goodbye();
		CHECK("the quit sends goodBye to dNeedGoodBye", log_count == 18 && log_[17].code == -1 && released == 1);
		classic_driver_goodbye();
		classic_driver_shutdown();
		CHECK("goodBye is sent once and shutdown releases the driver without running it", log_count == 18
			&& released == 2 && !classic_desk_any_open());
	}
}

static void test_calls_and_broken_header(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	uint8_t name[] = { 5, 0, 'T', 'e', 's', 't' };
	uint8_t *pb, *dce;
	int16_t ref = 0, err = 0;

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	CHECK("a driver opens by resource ID", classic_driver_open_id(20, name, &ref, &err) && ref == -21 && err == 0);
	pb = classic_NewPtrSysClear(50);
	classic_put16(pb + 24, (uint16_t)ref);
	dce = memory + log_[0].dce;
	CHECK("read is refused without dReadEnable", classic_driver_dispatch(pb, CLASSIC_DRIVER_READ) == -19
		&& (int16_t)classic_get16(pb + 16) == -19);
	CHECK("write is refused without dWritEnable", classic_driver_dispatch(pb, CLASSIC_DRIVER_WRITE) == -20);
	CHECK("control is refused without dCtlEnable", classic_driver_dispatch(pb, CLASSIC_DRIVER_CONTROL) == -17);
	CHECK("status is refused without dStatEnable", classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == -18);
	CHECK("refused calls do not reach the driver", log_count == 1);
	classic_put16(pb + 26, 1);
	CHECK("status code 1 returns the DCE handle without calling the driver",
		classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == 0 && log_count == 1
		&& classic_get32(pb + 28) == classic_get32(memory + classic_get32(memory + 0x11C) + 4 * 20));
	classic_put16(pb + 26, 0);
	classic_put16(dce + 4, classic_get16(dce + 4) | 0x0F00);
	CHECK("read uses drvrPrime with aRdCmd", classic_driver_dispatch(pb, CLASSIC_DRIVER_READ) == 0
		&& log_[1].proc == RESOURCE_DATA + 34 && pb[7] == 2);
	CHECK("write uses drvrPrime with aWrCmd", classic_driver_dispatch(pb, CLASSIC_DRIVER_WRITE) == 0
		&& log_[2].proc == RESOURCE_DATA + 34 && pb[7] == 3);
	log_count = 1;
	CHECK("control uses drvrCtl", classic_driver_dispatch(pb, CLASSIC_DRIVER_CONTROL) == 0 && log_[1].proc == RESOURCE_DATA + 36);
	CHECK("status uses drvrStatus", classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == 0 && log_[2].proc == RESOURCE_DATA + 38);
	CHECK("KillIO uses drvrCtl with code 1", classic_driver_dispatch(pb, CLASSIC_DRIVER_KILL_IO) == 0
		&& log_[3].proc == RESOURCE_DATA + 36 && log_[3].code == 1);
	(void)classic_driver_close(ref);
	classic_driver_shutdown();

	reset();
	broken = 1;
	make_resource();
	classic_driver_bind(&env, memory);
	CHECK("an out-of-range entry offset is refused before code runs", classic_driver_open_id(20, name, &ref, &err)
		&& err == -26 && log_count == 0);
	classic_driver_shutdown();
}

/* The Disk Driver is there from the start; its calls are answered without 68k code (check_floppy.c has the answers). */
static void test_disk_driver(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	static const uint8_t name[] = { 5, '.', 's', 'o', 'n', 'y' };
	int16_t ref = 0, err = 1;
	uint8_t *pb, *dce, *driver;
	uint32_t handle;

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	handle = classic_get32(memory + classic_get32(memory + 0x11C) + 4 * 4);
	CHECK("the Disk Driver has a DCE in unit 4", handle != 0 && classic_driver_has_ref(-5));
	dce = memory + classic_get32(memory + handle);
	driver = memory + classic_get32(dce);
	CHECK("its reference number and flags", classic_get16(dce + 24) == (uint16_t)-5 && classic_get16(dce + 4) == 0x4F20);
	CHECK("its header has the name", !memcmp(driver + 18, "\005.Sony", 6));
	CHECK("it opens by name, in either case", classic_driver_open_named(name, NULL, &ref, &err) && ref == -5 && err == 0);
	CHECK("DriverInstall cannot take its unit", classic_driver_install(-5) == -21);
	CHECK("DriverRemove cannot remove it", classic_driver_remove(-5) == -25);
	pb = classic_NewPtrSysClear(50);
	classic_put16(pb + 22, 1);
	classic_put16(pb + 24, (uint16_t)-5);
	classic_put32(pb + 32, 0x100);
	classic_put32(pb + 36, 512);
	classic_put16(pb + 44, 1);
	CHECK("a read reaches the disk", classic_driver_dispatch(pb, CLASSIC_DRIVER_READ) == -36 && (int16_t)classic_get16(pb + 16) == -36);
	CHECK("a write", classic_driver_dispatch(pb, CLASSIC_DRIVER_WRITE) == -44);
	classic_put16(pb + 26, 7);
	CHECK("a control call", classic_driver_dispatch(pb, CLASSIC_DRIVER_CONTROL) == -17);
	classic_put16(pb + 26, 8);
	CHECK("a status call", classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == 0 && pb[31] == 2);
	classic_put16(pb + 26, 1);
	CHECK("status 1 is the Device Manager's", classic_driver_dispatch(pb, CLASSIC_DRIVER_STATUS) == 0 && classic_get32(pb + 28) == handle);
	CHECK("KillIO", classic_driver_dispatch(pb, CLASSIC_DRIVER_KILL_IO) == -1);
	CHECK("it stays open", classic_driver_close(-5) == 0 && classic_driver_has_ref(-5));
	CHECK("no 68k code ran", log_count == 0);
	classic_driver_shutdown();
	CHECK("no driver is left", !classic_driver_has_ref(-5));
}

static void test_go_away_closes(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	uint8_t name[] = { 4, 'T', 'e', 's', 't' }, event[16] = { 0 };

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	CHECK("the go-away test opens its accessory", classic_desk_open(name) == -21);
	classic_put16(event, 1);
	classic_put32(event + 10, 0x00100020);
	find_part = 6;
	track_result = 1;
	classic_desk_click(event, memory + GUEST_WINDOW);
	CHECK("SystemClick closes after TrackGoAway accepts the release", tracks == 1 && log_count == 2
		&& log_[1].proc == RESOURCE_DATA + 40 && !classic_desk_any_open());
	classic_driver_shutdown();
}

static void test_self_close(void)
{
	struct classic_glue_env env = { .base = memory, .call68k = call68k };
	uint8_t name[] = { 4, 'T', 'e', 's', 't' }, event[16] = { 0 };
	uint8_t *table;
	uint8_t *dce;
	int16_t ref;

	reset();
	env.call_ctx = &env;
	classic_driver_bind(&env, memory);
	ref = classic_desk_open(name);
	table = memory + classic_get32(memory + 0x11C);
	dce = memory + log_[0].dce;
	classic_put16(dce + 36, 1u << 3);
	classic_put16(event, 3);
	self_close_in = 64;
	CHECK("an accessory that closes itself in accEvent consumes the event", classic_desk_event(event) == 1);
	CHECK("it is released once, after it has returned", released == 1 && released_while_running == 0
		&& classic_get32(table + 4 * 20) == 0 && !classic_desk_any_open() && !classic_driver_has_ref(ref));

	reset();
	classic_driver_bind(&env, memory);
	ref = classic_desk_open(name);
	table = memory + classic_get32(memory + 0x11C);
	ticks = 103;
	self_close_in = 65;
	classic_desk_task();
	CHECK("an accessory that closes itself in accRun gets no accCursor", log_count == 3 && log_[1].code == 65);
	CHECK("it is released once, after accRun has returned", released == 1 && released_while_running == 0
		&& classic_get32(table + 4 * 20) == 0 && !classic_driver_has_ref(ref));

	reset();
	classic_driver_bind(&env, memory);
	self_close_in = -1;
	ref = classic_desk_open(name);
	CHECK("an accessory may close itself in its open routine", ref == -21 && released == 1 && released_while_running == 0
		&& !classic_desk_any_open() && shows == 0);

	reset();
	classic_driver_bind(&env, memory);
	move_dce_in_open = 1;
	ref = classic_desk_open(name);
	CHECK("a DCE moved by the open routine is found again", ref == -21 && shows == 1
		&& (classic_get16(memory + moved_dce + 4) & 0x20));
	classic_driver_shutdown();
}

int main(void)
{
	test_self_close();
	test_driver_and_desk();
	test_calls_and_broken_header();
	test_disk_driver();
	test_go_away_closes();
	return failures != 0;
}
