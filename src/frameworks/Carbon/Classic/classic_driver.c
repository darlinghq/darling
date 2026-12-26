/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * DRVR resources, Device Manager DCEs and the Desk Manager.
 * Sources: Inside Macintosh II, Device Manager; Inside Macintosh I, Desk Manager; and the public
 * DeviceMgr/DeskMgr interfaces. Records in guest memory are big endian.
 */
#include "classic_driver.h"

#include <stddef.h>
#include <string.h>

#include "classic_be.h"
#include "classic_events.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_reshandle.h"

/* The driver-only host test has no WindowRecord alias table. */
extern void *classic_alias_window(const void *storage) __attribute__((weak));

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(void *, GetNamedResource, (uint32_t type, const uint8_t *name), (type, name))
CLASSIC_LATE(void *, Get1Resource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE(void *, Get1IndResource, (uint32_t type, int16_t index), (type, index))
CLASSIC_LATE_VOID(GetResInfo, (void *handle, int16_t *id, uint32_t *type, uint8_t *name), (handle, id, type, name))
CLASSIC_LATE(int32_t, GetHandleSize, (void *handle), (handle))
CLASSIC_LATE_VOID(HLock, (void *handle), (handle))
CLASSIC_LATE_VOID(ReleaseResource, (void *handle), (handle))
CLASSIC_LATE(uint32_t, TickCount, (void), ())
CLASSIC_LATE(void *, FrontWindow, (void), ())
CLASSIC_LATE(int16_t, GetWindowKind, (void *window), (window))
CLASSIC_LATE_VOID(SelectWindow, (void *window), (window))
CLASSIC_LATE(int16_t, FindWindow, (uint32_t where, void *window), (where, window))
#else
extern void *GetNamedResource(uint32_t type, const uint8_t *name);
extern void *Get1Resource(uint32_t type, int16_t id);
extern void *Get1IndResource(uint32_t type, int16_t index);
extern void GetResInfo(void *handle, int16_t *id, uint32_t *type, uint8_t *name);
extern int32_t GetHandleSize(void *handle);
extern void HLock(void *handle);
extern void ReleaseResource(void *handle);
extern uint32_t TickCount(void);
extern void *FrontWindow(void);
extern int16_t GetWindowKind(void *window);
extern void SelectWindow(void *window);
extern int16_t FindWindow(uint32_t where, void *window);
#endif

enum {
	DRVR_TYPE = 0x44525652u,
	UNIT_COUNT = 48,
	DRIVER_HEADER = 18,
	DCE_SIZE = 40,
	PB_SIZE = 50,
	PB_IORESULT = 16,
	PB_IONAMEPTR = 18,
	PB_IOREFNUM = 24,
	PB_CSCODE = 26,
	PB_CSPARAM = 28,
	DCE_DRIVER = 0,
	DCE_FLAGS = 4,
	DCE_STORAGE = 20,
	DCE_REFNUM = 24,
	DCE_CURTICKS = 26,
	DCE_WINDOW = 30,
	DCE_DELAY = 34,
	DCE_EMASK = 36,
	DCE_MENU = 38,
	LM_UTABLE_BASE = 0x11C,
	LM_UNIT_COUNT = 0x1D2,
	LM_MBAR_ENABLE = 0xA20,
	DRVR_OPEN = 8,
	DRVR_PRIME = 10,
	DRVR_CONTROL = 12,
	DRVR_STATUS = 14,
	DRVR_CLOSE = 16,
	DRIVER_PROC_INFO = 0x179822, /* OSErr in D0; ParmBlkPtr in A0 and DCtlPtr in A1 */
	D_NEED_TIME = 0x2000,
	D_NEED_LOCK = 0x4000,
	D_OPENED = 0x20,
	D_ACTIVE = 0x80,
	ACC_EVENT = 64,
	ACC_RUN = 65,
	ACC_CURSOR = 66,
	ACC_MENU = 67,
	ACC_UNDO = 68,
	ACC_CUT = 70,
	ACC_COPY = 71,
	ACC_PASTE = 72,
	ACC_CLEAR = 73,
	GOOD_BYE = -1,
	UPDATE_EVT = 6,
	ACTIVATE_EVT = 8,
	MOUSE_DOWN = 1,
	OPEN_ERR = -23,
	D_INST_ERR = -26,
	BAD_UNIT_ERR = -21,
	UNIT_EMPTY_ERR = -22,
	CONTROL_ERR = -17,
	STATUS_ERR = -18,
	PARAM_ERR = -50,
};

struct driver_entry {
	void *resource;
	void *dce_handle;
	uint32_t resource_at;
	uint32_t dce_at;
	uint16_t routine[5];
	int16_t id, ref_num;
	uint16_t flags;
	uint8_t name[256];
	uint8_t resource_state;
	uint8_t held_lock;
	uint8_t desk;
};

static struct {
	const struct classic_glue_env *env;
	uint8_t *lowmem;
	void *unit_table;
	struct driver_entry unit[UNIT_COUNT];
} drivers;

static uint32_t guest_of(const void *p)
{
	return drivers.env != NULL ? cg_guest(drivers.env, p) : 0;
}

static void *guest_ptr(uint32_t address)
{
	return drivers.env != NULL ? cg_ptr(drivers.env, address) : NULL;
}

static void *native_window(void *window)
{
	void *native = classic_alias_window != NULL ? classic_alias_window(window) : NULL;

	return native != NULL ? native : window;
}

static int zone_heap(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL && m->zone != NULL;
}

static int32_t handle_size(void *handle)
{
	return zone_heap() ? classic24_GetHandleSize(handle) : GetHandleSize(handle);
}

static void lock_handle(void *handle)
{
	if (zone_heap())
		classic24_HLock(handle);
	else
		HLock(handle);
}

static void *named_resource(const uint8_t *name)
{
	return zone_heap() ? classic24_GetNamedResource((int32_t)DRVR_TYPE, (void *)name) : GetNamedResource(DRVR_TYPE, name);
}

static void *id_resource(int16_t id)
{
	return zone_heap() ? classic24_Get1Resource((int32_t)DRVR_TYPE, id) : Get1Resource(DRVR_TYPE, id);
}

static void *indexed_resource(int16_t index)
{
	return zone_heap() ? classic24_Get1IndResource((int32_t)DRVR_TYPE, index) : Get1IndResource(DRVR_TYPE, index);
}

static void resource_info(void *handle, int16_t *id, uint8_t *name)
{
	uint32_t type = 0;
	uint8_t ignored[256];

	if (name == NULL)
		name = ignored;

	if (zone_heap())
		classic24_GetResInfo(handle, id, &type, name);
	else
		GetResInfo(handle, id, &type, name);
}

static void release_resource(void *handle)
{
	if (zone_heap())
		classic24_ReleaseResource(handle);
	else
		ReleaseResource(handle);
}

static uint8_t *handle_bytes(void *handle)
{
	return handle != NULL ? guest_ptr(classic_get32(handle)) : NULL;
}

static struct driver_entry *entry_of(int16_t ref_num)
{
	int unit = ~(int)ref_num;

	return ref_num < 0 && unit >= 0 && unit < UNIT_COUNT && drivers.unit[unit].resource != NULL ? &drivers.unit[unit] : NULL;
}

static uint8_t *dce_bytes(struct driver_entry *entry)
{
	if (entry == NULL || entry->dce_handle == NULL)
		return NULL;
	entry->dce_at = classic_get32(entry->dce_handle);
	return guest_ptr(entry->dce_at);
}

static int valid_routines(const uint8_t *resource, uint32_t size, uint16_t routine[5])
{
	unsigned i;

	if (resource == NULL || size < DRIVER_HEADER + 1u + resource[DRIVER_HEADER])
		return 0;
	for (i = 0; i < 5; i++) {
		routine[i] = classic_get16(resource + DRVR_OPEN + 2 * i);
		if (routine[i] < DRIVER_HEADER || routine[i] >= size || (routine[i] & 1u) != 0)
			return 0;
	}
	return 1;
}

static int16_t call_entry(struct driver_entry *entry, unsigned which, uint8_t *pb)
{
	uint32_t args[2], result = (uint32_t)(int32_t)OPEN_ERR;
	uint8_t *dce, *bytes;
	const char *why;
	int8_t saved_state = 0;
	int temporary_lock;

	if (entry == NULL || which >= 5 || drivers.env == NULL || drivers.env->call68k == NULL || pb == NULL)
		return PARAM_ERR;
	temporary_lock = !entry->held_lock;
	if (temporary_lock) {
		saved_state = classic_HGetState(entry->resource);
		lock_handle(entry->resource);
	}
	bytes = handle_bytes(entry->resource);
	dce = dce_bytes(entry);
	if (bytes == NULL || dce == NULL) {
		if (temporary_lock)
			classic_HSetState(entry->resource, saved_state);
		return OPEN_ERR;
	}
	entry->resource_at = guest_of(bytes);
	classic_put32(dce + DCE_DRIVER, entry->resource_at);
	args[0] = guest_of(pb);
	args[1] = entry->dce_at;
	why = drivers.env->call68k(drivers.env->call_ctx, entry->resource_at + entry->routine[which], DRIVER_PROC_INFO,
		args, NULL, 0, &result);
	if (temporary_lock)
		classic_HSetState(entry->resource, saved_state);
	if (why != NULL)
		result = (uint32_t)(int32_t)OPEN_ERR;
	classic_put16(pb + PB_IORESULT, (uint16_t)result);
	return (int16_t)result;
}

static void clear_entry(struct driver_entry *entry)
{
	int unit;

	if (entry == NULL || entry->resource == NULL)
		return;
	unit = ~(int)entry->ref_num;
	if (drivers.unit_table != NULL && unit >= 0 && unit < UNIT_COUNT)
		classic_put32((uint8_t *)drivers.unit_table + 4 * unit, 0);
	if (entry->held_lock)
		classic_HSetState(entry->resource, (int8_t)entry->resource_state);
	release_resource(entry->resource);
	if (entry->dce_handle != NULL)
		classic_DisposeHandle(entry->dce_handle);
	memset(entry, 0, sizeof *entry);
}

void classic_driver_bind(const struct classic_glue_env *env, uint8_t *lowmem)
{
	classic_driver_shutdown();
	drivers.env = env;
	drivers.lowmem = lowmem;
	drivers.unit_table = classic_NewPtrSysClear(UNIT_COUNT * 4);
	if (lowmem != NULL) {
		classic_put32(lowmem + LM_UTABLE_BASE, guest_of(drivers.unit_table));
		classic_put16(lowmem + LM_UNIT_COUNT, UNIT_COUNT);
		classic_put16(lowmem + LM_MBAR_ENABLE, 0xFFFFu);
	}
}

void classic_driver_shutdown(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++)
		clear_entry(&drivers.unit[i]);
	if (drivers.unit_table != NULL)
		classic_DisposePtr(drivers.unit_table);
	if (drivers.lowmem != NULL) {
		classic_put32(drivers.lowmem + LM_UTABLE_BASE, 0);
		classic_put16(drivers.lowmem + LM_UNIT_COUNT, 0);
		classic_put16(drivers.lowmem + LM_MBAR_ENABLE, 0);
	}
	memset(&drivers, 0, sizeof drivers);
}

static int install_resource(void *resource, int16_t id, const uint8_t *display_name, int desk, void *pb, int16_t *ref_num, int16_t *result)
{
	struct driver_entry *entry;
	uint8_t *bytes, *dce;
	int32_t size;
	int16_t err;
	int unit = id;
	int own_pb = pb == NULL;

	if (resource == NULL)
		return 0;
	if (unit < 0 || unit >= UNIT_COUNT || drivers.env == NULL || drivers.unit_table == NULL) {
		release_resource(resource);
		*result = D_INST_ERR;
		return 1;
	}
	entry = &drivers.unit[unit];
	if (entry->resource == resource) {
		*ref_num = entry->ref_num;
		*result = 0;
		if (desk) {
			uint8_t *current = dce_bytes(entry);
			void *window = current != NULL ? guest_ptr(classic_get32(current + DCE_WINDOW)) : NULL;

			if (window != NULL)
				SelectWindow(native_window(window));
		}
		return 1;
	}
	if (entry->resource != NULL) {
		release_resource(resource);
		*result = OPEN_ERR;
		return 1;
	}
	entry->resource_state = (uint8_t)classic_HGetState(resource);
	lock_handle(resource);
	bytes = handle_bytes(resource);
	size = handle_size(resource);
	if (size <= 0 || !valid_routines(bytes, (uint32_t)size, entry->routine)
		|| (entry->dce_handle = classic_NewHandleSysClear(DCE_SIZE)) == NULL) {
		classic_HSetState(resource, (int8_t)entry->resource_state);
		release_resource(resource);
		memset(entry, 0, sizeof *entry);
		*result = D_INST_ERR;
		return 1;
	}
	entry->resource = resource;
	entry->resource_at = guest_of(bytes);
	entry->dce_at = classic_get32(entry->dce_handle);
	entry->id = id;
	entry->ref_num = (int16_t)~unit;
	entry->flags = classic_get16(bytes);
	entry->held_lock = (entry->flags & D_NEED_LOCK) != 0;
	entry->desk = (uint8_t)desk;
	if (display_name != NULL)
		memcpy(entry->name, display_name, 1u + display_name[0]);
	else
		resource_info(resource, &entry->id, entry->name);
	if (!(entry->flags & D_NEED_LOCK))
		classic_HSetState(resource, (int8_t)entry->resource_state);
	dce = dce_bytes(entry);
	if (dce == NULL) {
		clear_entry(entry);
		*result = D_INST_ERR;
		return 1;
	}
	classic_put32(dce + DCE_DRIVER, entry->resource_at);
	classic_put16(dce + DCE_FLAGS, entry->flags);
	classic_put16(dce + DCE_REFNUM, (uint16_t)entry->ref_num);
	classic_put16(dce + DCE_DELAY, classic_get16(bytes + 2));
	classic_put16(dce + DCE_EMASK, classic_get16(bytes + 4));
	classic_put16(dce + DCE_MENU, classic_get16(bytes + 6));
	classic_put32(dce + DCE_CURTICKS, TickCount() + classic_get16(bytes + 2));
	classic_put32((uint8_t *)drivers.unit_table + 4 * unit, guest_of(entry->dce_handle));
	if (pb == NULL)
		pb = classic_NewPtrSysClear(PB_SIZE);
	if (pb == NULL) {
		clear_entry(entry);
		*result = OPEN_ERR;
		return 1;
	}
	classic_put16((uint8_t *)pb + PB_IOREFNUM, (uint16_t)entry->ref_num);
	err = call_entry(entry, 0, pb);
	if (own_pb)
		classic_DisposePtr(pb);
	if (err != 0) {
		clear_entry(entry);
		*result = err;
		return 1;
	}
	entry->flags = classic_get16(dce + DCE_FLAGS) | D_OPENED | D_ACTIVE;
	classic_put16(dce + DCE_FLAGS, entry->flags);
	*ref_num = entry->ref_num;
	*result = 0;
	return 1;
}

int classic_driver_open_named(const uint8_t *name, void *pb, int16_t *ref_num, int16_t *result)
{
	uint8_t alternate[256];
	void *resource;
	int16_t id = 0;

	if (name == NULL || ref_num == NULL || result == NULL)
		return 0;
	resource = named_resource(name);
	if (resource == NULL && name[0] < 255) {
		alternate[0] = (uint8_t)(name[0] + 1);
		alternate[1] = 0;
		memcpy(alternate + 2, name + 1, name[0]);
		resource = named_resource(alternate);
	}
	if (resource == NULL && name[0] > 0 && name[1] == 0) {
		alternate[0] = (uint8_t)(name[0] - 1);
		memcpy(alternate + 1, name + 2, alternate[0]);
		resource = named_resource(alternate);
	}
	if (resource == NULL)
		return 0;
	resource_info(resource, &id, NULL);
	return install_resource(resource, id, name, 0, pb, ref_num, result);
}

int classic_driver_open_id(int16_t id, const uint8_t *display_name, int16_t *ref_num, int16_t *result)
{
	return install_resource(id_resource(id), id, display_name, 1, NULL, ref_num, result);
}

int classic_driver_has_ref(int16_t ref_num)
{
	return entry_of(ref_num) != NULL;
}

void *classic_driver_dce(int16_t ref_num)
{
	struct driver_entry *entry = entry_of(ref_num);

	return entry != NULL ? entry->dce_handle : NULL;
}

int16_t classic_driver_close(int16_t ref_num)
{
	struct driver_entry *entry = entry_of(ref_num);
	uint8_t *pb;
	int16_t err;

	if (entry == NULL)
		return ref_num < 0 && ~(int)ref_num < UNIT_COUNT ? UNIT_EMPTY_ERR : BAD_UNIT_ERR;
	pb = classic_NewPtrSysClear(PB_SIZE);
	if (pb == NULL)
		return OPEN_ERR;
	classic_put16(pb + PB_IOREFNUM, (uint16_t)ref_num);
	err = call_entry(entry, 4, pb);
	classic_DisposePtr(pb);
	clear_entry(entry);
	return err;
}

int16_t classic_driver_dispatch(void *block, enum classic_driver_call call)
{
	uint8_t *pb = block;
	struct driver_entry *entry;
	unsigned routine;

	if (pb == NULL)
		return PARAM_ERR;
	entry = entry_of((int16_t)classic_get16(pb + PB_IOREFNUM));
	if (entry == NULL)
		return BAD_UNIT_ERR;
	switch (call) {
	case CLASSIC_DRIVER_PRIME: routine = 1; break;
	case CLASSIC_DRIVER_CONTROL:
	case CLASSIC_DRIVER_KILL_IO:
		routine = 2;
		if (call == CLASSIC_DRIVER_KILL_IO)
			classic_put16(pb + PB_CSCODE, 1);
		break;
	case CLASSIC_DRIVER_STATUS: routine = 3; break;
	default: return PARAM_ERR;
	}
	return call_entry(entry, routine, pb);
}

static int16_t desk_control(struct driver_entry *entry, int16_t code, const void *param, size_t length)
{
	uint8_t *pb = classic_NewPtrSysClear(PB_SIZE);
	int16_t err;

	if (pb == NULL)
		return OPEN_ERR;
	classic_put16(pb + PB_IOREFNUM, (uint16_t)entry->ref_num);
	classic_put16(pb + PB_CSCODE, (uint16_t)code);
	if (param != NULL && length != 0) {
		if (length > PB_SIZE - PB_CSPARAM)
			length = PB_SIZE - PB_CSPARAM;
		memcpy(pb + PB_CSPARAM, param, length);
	}
	err = call_entry(entry, 2, pb);
	classic_DisposePtr(pb);
	return err;
}

int16_t classic_desk_open(const uint8_t *name)
{
	int16_t ref_num = 0, result = D_INST_ERR, id = 0;
	void *resource;
	uint8_t alternate[256];

	if (name == NULL)
		return 0;
	resource = named_resource(name);
	if (resource == NULL && name[0] < 255) {
		alternate[0] = (uint8_t)(name[0] + 1);
		alternate[1] = 0;
		memcpy(alternate + 2, name + 1, name[0]);
		resource = named_resource(alternate);
	}
	if (resource == NULL && name[0] > 0 && name[1] == 0) {
		alternate[0] = (uint8_t)(name[0] - 1);
		memcpy(alternate + 1, name + 2, alternate[0]);
		resource = named_resource(alternate);
	}
	if (resource == NULL)
		return 0;
	resource_info(resource, &id, NULL);
	(void)install_resource(resource, id, name, 1, NULL, &ref_num, &result);
	return result == 0 ? ref_num : 0;
}

int16_t classic_desk_open_index(int16_t index, uint8_t *name)
{
	void *resource;
	int16_t id = 0, ref_num = 0, result = D_INST_ERR;
	uint8_t resource_name[256] = { 0 }, display_name[256] = { 0 };

	if (index <= 0)
		return 0;
	resource = indexed_resource(index);
	if (resource == NULL)
		return 0;
	resource_info(resource, &id, resource_name);
	if (resource_name[0] > 0 && resource_name[1] == 0) {
		display_name[0] = (uint8_t)(resource_name[0] - 1);
		memcpy(display_name + 1, resource_name + 2, display_name[0]);
	} else
		memcpy(display_name, resource_name, 1u + resource_name[0]);
	if (name != NULL)
		memcpy(name, display_name, 1u + display_name[0]);
	(void)install_resource(resource, id, display_name, 1, NULL, &ref_num, &result);
	return result == 0 ? ref_num : 0;
}

void classic_desk_close(int16_t ref_num)
{
	struct driver_entry *entry = entry_of(ref_num);

	if (entry != NULL && entry->desk) {
		(void)desk_control(entry, GOOD_BYE, NULL, 0);
		(void)classic_driver_close(ref_num);
	}
}

int classic_desk_window(void *window, int16_t *ref_num)
{
	int16_t kind;
	unsigned i;

	if (window == NULL)
		return 0;
	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (entry->resource != NULL && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& classic_get32(dce + DCE_WINDOW) == guest_of(window)) {
			if (ref_num != NULL)
				*ref_num = entry->ref_num;
			return 1;
		}
	}
	kind = GetWindowKind(native_window(window));
	if (kind >= 0 || entry_of(kind) == NULL || !entry_of(kind)->desk)
		return 0;
	if (ref_num != NULL)
		*ref_num = kind;
	return 1;
}

void classic_desk_click(void *event, void *window)
{
	int16_t ref_num;
	struct driver_entry *entry;

	if (classic_desk_window(window, &ref_num) && (entry = entry_of(ref_num)) != NULL)
		(void)desk_control(entry, ACC_EVENT, event, 16);
}

uint8_t classic_desk_event(void *event)
{
	uint8_t *e = event;
	void *window = NULL;
	int16_t ref_num;
	uint16_t what;

	if (e == NULL)
		return 0;
	what = classic_get16(e);
	if (what == UPDATE_EVT || what == ACTIVATE_EVT)
		window = guest_ptr(classic_get32(e + 2));
	else if (what == MOUSE_DOWN) {
		void *found = NULL;

		(void)FindWindow(classic_get32(e + 10), &found);
		window = found;
	} else
		window = FrontWindow();
	if (!classic_desk_window(window, &ref_num))
		return 0;
	classic_desk_click(event, window);
	return 1;
}

void classic_desk_task(void)
{
	uint32_t now = TickCount() + classic_events_ticks_offset();
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;
		uint32_t due;
		int16_t delay;

		if (entry->resource == NULL || !entry->desk || !(entry->flags & D_NEED_TIME))
			continue;
		dce = dce_bytes(entry);
		if (dce == NULL)
			continue;
		due = classic_get32(dce + DCE_CURTICKS);
		if ((int32_t)(now - due) < 0)
			continue;
		(void)desk_control(entry, ACC_RUN, NULL, 0);
		delay = (int16_t)classic_get16(dce + DCE_DELAY);
		classic_put32(dce + DCE_CURTICKS, now + (uint16_t)(delay > 0 ? delay : 1));
	}
}

void classic_desk_menu(int32_t selection)
{
	uint16_t menu = (uint16_t)((uint32_t)selection >> 16);
	uint8_t param[4];
	unsigned i;

	classic_put32(param, (uint32_t)selection);
	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (entry->resource == NULL || !entry->desk || (dce = dce_bytes(entry)) == NULL)
			continue;
		if ((uint16_t)classic_get16(dce + DCE_MENU) == menu) {
			(void)desk_control(entry, ACC_MENU, param, sizeof param);
			break;
		}
	}
}

int classic_desk_menu_selection(int32_t selection)
{
	uint16_t menu = (uint16_t)((uint32_t)selection >> 16);
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (entry->resource != NULL && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& (uint16_t)classic_get16(dce + DCE_MENU) == menu) {
			classic_desk_menu(selection);
			return 1;
		}
	}
	return 0;
}

uint8_t classic_desk_edit(int16_t command)
{
	static const int16_t code[] = { ACC_UNDO, -1, ACC_CUT, ACC_COPY, ACC_PASTE, ACC_CLEAR };
	void *window = FrontWindow();
	int16_t ref_num;
	struct driver_entry *entry;

	if (command < 0 || command >= (int16_t)(sizeof code / sizeof code[0]) || code[command] < 0
		|| !classic_desk_window(window, &ref_num) || (entry = entry_of(ref_num)) == NULL)
		return 0;
	(void)desk_control(entry, code[command], NULL, 0);
	return 1;
}

int classic_desk_any_open(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++)
		if (drivers.unit[i].resource != NULL && drivers.unit[i].desk)
			return 1;
	return 0;
}

int classic_desk_any_window(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (entry->resource != NULL && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& classic_get32(dce + DCE_WINDOW) != 0)
			return 1;
	}
	return 0;
}

void classic_desk_close_all(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++)
		if (drivers.unit[i].resource != NULL && drivers.unit[i].desk)
			classic_desk_close(drivers.unit[i].ref_num);
}
