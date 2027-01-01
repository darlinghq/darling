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
#include "classic_floppy.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_reshandle.h"

/* The driver-only host test supplies the small window-mapping seam without linking the Window Manager. */
extern void *classic_window_native(const void *window);
extern void *classic_window_guest(const void *window);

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
CLASSIC_LATE_VOID(SelectWindow, (void *window), (window))
CLASSIC_LATE_VOID(ShowWindow, (void *window), (window))
CLASSIC_LATE(int16_t, FindWindow, (uint32_t where, void *window), (where, window))
CLASSIC_LATE_VOID(DragWindow, (void *window, uint32_t where, const void *bounds), (window, where, bounds))
CLASSIC_LATE(uint8_t, TrackGoAway, (void *window, uint32_t where), (window, where))
CLASSIC_LATE(void *, GetGrayRgn, (void), ())
CLASSIC_LATE(void *, GetRegionBounds, (void *region, void *bounds), (region, bounds))
CLASSIC_LATE_VOID(GetPort, (void **port), (port))
CLASSIC_LATE_VOID(SetPort, (void *port), (port))
CLASSIC_LATE(int, _FSGetFloppyDisk, (int16_t drive, uint8_t *disk, int16_t *identity), (drive, disk, identity))
CLASSIC_LATE(int32_t, _FSReadFloppyTrack, (int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size), (drive, cylinder, side, buffer, size))
CLASSIC_LATE(uint8_t, _FSEjectFloppy, (int16_t drive), (drive))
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
extern void SelectWindow(void *window);
extern void ShowWindow(void *window);
extern int16_t FindWindow(uint32_t where, void *window);
extern void DragWindow(void *window, uint32_t where, const void *bounds);
extern uint8_t TrackGoAway(void *window, uint32_t where);
extern void *GetGrayRgn(void);
extern void *GetRegionBounds(void *region, void *bounds);
extern void GetPort(void **port);
extern void SetPort(void *port);
extern int _FSGetFloppyDisk(int16_t drive, uint8_t *disk, int16_t *identity);
extern int32_t _FSReadFloppyTrack(int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size);
extern uint8_t _FSEjectFloppy(int16_t drive);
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
	LM_JIODONE = 0x8FC,
	OP_RTS = 0x4E75,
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
	D_NEED_GOODBYE = 0x1000,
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
	NULL_EVT = 0,
	MOUSE_UP = 2,
	KEY_DOWN = 3,
	KEY_UP = 4,
	AUTO_KEY = 5,
	UPDATE_EVT = 6,
	ACTIVATE_EVT = 8,
	MOUSE_DOWN = 1,
	IN_CONTENT = 3,
	IN_DRAG = 4,
	IN_GO_AWAY = 6,
	OPEN_ERR = -23,
	D_INST_ERR = -26,
	BAD_UNIT_ERR = -21,
	UNIT_EMPTY_ERR = -22,
	CONTROL_ERR = -17,
	STATUS_ERR = -18,
	READ_ERR = -19,
	WRIT_ERR = -20,
	/* drvrFlags and dCtlFlags: the calls the driver answers */
	D_READ_ENABLE = 0x0100,
	D_WRIT_ENABLE = 0x0200,
	D_CTL_ENABLE = 0x0400,
	D_STAT_ENABLE = 0x0800,
	/* ioTrap of a prime call: the trap word, whose low byte is aRdCmd (2) or aWrCmd (3) */
	PB_IOTRAP = 6,
	TRAP_READ = 0xA002,
	TRAP_WRITE = 0xA003,
	STATUS_GET_DCE = 1,
	LOCK_BIT = 0x80,
	PARAM_ERR = -50,
	REMOV_ERR = -25,        /* dRemovErr: an attempt to remove an open driver */
	NOT_OPEN_ERR = -28,
	MEM_FULL_ERR = -108,
	D_RAM_BASED = 0x0040,   /* dCtlFlags: dCtlDriver is a handle, not a pointer */
	POINTER_DRIVER_MAX = 0x10000,  /* the size of a driver that is not in a handle is not known */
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
	uint8_t said_goodbye;
	uint8_t depth;          /* calls into the driver's code that have not returned */
	uint8_t closed;         /* closed during such a call: freed when the outermost one returns */
	uint8_t installed;      /* its DCE was made by DriverInstall and stays until DriverRemove */
	uint8_t pointer_driver; /* resource is the driver's code itself, not a handle to it */
	uint8_t disk_driver;    /* the Disk Driver, whose calls classic_floppy.c serves */
};

static struct {
	const struct classic_glue_env *env;
	uint8_t *lowmem;
	void *unit_table;
	void *io_done;
	struct driver_entry unit[UNIT_COUNT];
	void *installed[UNIT_COUNT];  /* the DCE handles that DriverInstall made */
	uint8_t was_closed[UNIT_COUNT];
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
	return classic_window_native(window);
}

static void *guest_window(void *window)
{
	return classic_window_guest(window);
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

/* A driver that programs can still call: installed and not closed. */
static int is_open(const struct driver_entry *entry)
{
	return entry->resource != NULL && !entry->closed;
}

static struct driver_entry *entry_of(int16_t ref_num)
{
	int unit = ~(int)ref_num;

	return ref_num < 0 && unit >= 0 && unit < UNIT_COUNT && is_open(&drivers.unit[unit]) ? &drivers.unit[unit] : NULL;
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

static uint8_t *driver_bytes(const struct driver_entry *entry)
{
	return entry->pointer_driver ? (uint8_t *)entry->resource : handle_bytes(entry->resource);
}

static void free_entry(struct driver_entry *entry)
{
	if (entry->held_lock && !entry->pointer_driver)
		classic_HSetState(entry->resource, (int8_t)entry->resource_state);
	/* an installed driver keeps its DCE and its code until DriverRemove */
	if (entry->installed) {
		uint8_t *dce = dce_bytes(entry);

		if (dce != NULL)
			classic_put16(dce + DCE_FLAGS, (uint16_t)(classic_get16(dce + DCE_FLAGS) & ~(D_OPENED | D_ACTIVE)));
	} else {
		if (entry->disk_driver)
			classic_DisposePtr(entry->resource);
		else
			release_resource(entry->resource);
		if (entry->dce_handle != NULL)
			classic_DisposeHandle(entry->dce_handle);
	}
	memset(entry, 0, sizeof *entry);
}

static int16_t call_entry(struct driver_entry *entry, unsigned which, uint8_t *pb)
{
	uint32_t args[2], result = (uint32_t)(int32_t)OPEN_ERR;
	uint8_t *dce, *bytes;
	const char *why;
	int8_t saved_state = 0;
	int temporary_lock;
	void *resource;

	if (entry == NULL || which >= 5 || drivers.env == NULL || drivers.env->call68k == NULL || pb == NULL)
		return PARAM_ERR;
	resource = entry->resource;
	temporary_lock = !entry->held_lock;
	if (temporary_lock) {
		saved_state = classic_HGetState(resource);
		lock_handle(resource);
	}
	bytes = driver_bytes(entry);
	dce = dce_bytes(entry);
	if (bytes == NULL || dce == NULL) {
		if (temporary_lock)
			classic_HSetState(resource, saved_state);
		return OPEN_ERR;
	}
	entry->resource_at = guest_of(bytes);
	if (!entry->installed)  /* dCtlDriver of an installed driver is what the program put there */
		classic_put32(dce + DCE_DRIVER, entry->resource_at);
	args[0] = guest_of(pb);
	args[1] = entry->dce_at;
	entry->depth++;
	why = drivers.env->call68k(drivers.env->call_ctx, entry->resource_at + entry->routine[which], DRIVER_PROC_INFO,
		args, NULL, 0, &result);
	if (temporary_lock)
		classic_HSetState(resource, saved_state);
	/* the entry is no longer this driver's if the drivers were shut down during the call */
	if (entry->resource == resource && --entry->depth == 0 && entry->closed)
		free_entry(entry);
	if (why != NULL)
		result = (uint32_t)(int32_t)OPEN_ERR;
	classic_put16(pb + PB_IORESULT, (uint16_t)result);
	return (int16_t)result;
}

static int16_t call_desk_entry(struct driver_entry *entry, unsigned which, uint8_t *pb)
{
	void *port = NULL;
	int16_t result;
	int desk = entry != NULL && entry->desk;

	if (desk)
		GetPort(&port);
	result = call_entry(entry, which, pb);
	if (desk)
		SetPort(port);
	return result;
}

static int16_t desk_control(struct driver_entry *entry, int16_t code, const void *param, size_t length);

static void clear_entry(struct driver_entry *entry)
{
	int unit;

	if (entry == NULL || entry->resource == NULL)
		return;
	unit = ~(int)entry->ref_num;
	if (!entry->installed && drivers.unit_table != NULL && unit >= 0 && unit < UNIT_COUNT) {
		classic_put32((uint8_t *)drivers.unit_table + 4 * unit, 0);
		drivers.was_closed[unit] = 1;
	}
	/* A driver may close itself (a desk accessory calling CloseDeskAcc): its code stays until it has returned. */
	if (entry->depth != 0)
		entry->closed = 1;
	else
		free_entry(entry);
}

/* The Disk Driver is open from the system's start (Inside Macintosh volume II, "The Disk Driver"). Its code is a driver header whose routines
   make the same call of the Device Manager again, for a program that finds them through the DCE; the calls themselves are ours. */
static void open_disk_driver(void)
{
	static const uint16_t code[] = {
		D_READ_ENABLE | D_WRIT_ENABLE | D_CTL_ENABLE | D_STAT_ENABLE | D_NEED_LOCK, 0, 0, 0,
		24, 28, 44, 48, 24,           /* open, prime, control, status, close */
		0x052E, 0x536F, 0x6E79,       /* ".Sony" */
		0x7000, 0x4E75,               /* 24: moveq #0,d0; rts */
		0x0C28, 0x0003, 0x0007,       /* 28: cmpi.b #3,ioTrap+1(a0) */
		0x6704,                       /*     beq.s 40 */
		0xA002, 0x4E75,               /*     _Read; rts */
		0xA003, 0x4E75,               /* 40: _Write; rts */
		0xA004, 0x4E75,               /* 44: _Control; rts */
		0xA005, 0x4E75,               /* 48: _Status; rts */
	};
	static const struct classic_floppy_source source = { _FSGetFloppyDisk, _FSReadFloppyTrack, _FSEjectFloppy };
	const int unit = ~CLASSIC_FLOPPY_REF_NUM;
	struct driver_entry *entry = &drivers.unit[unit];
	uint8_t *bytes, *dce;
	unsigned i;

	if (drivers.unit_table == NULL || (bytes = classic_NewPtrSysClear(sizeof code)) == NULL)
		return;
	if ((entry->dce_handle = classic_NewHandleSysClear(DCE_SIZE)) == NULL) {
		classic_DisposePtr(bytes);
		return;
	}
	for (i = 0; i < sizeof code / sizeof *code; i++)
		classic_put16(bytes + 2 * i, code[i]);
	entry->resource = bytes;
	entry->pointer_driver = 1;
	entry->disk_driver = 1;
	entry->resource_at = guest_of(bytes);
	entry->id = (int16_t)unit;
	entry->ref_num = CLASSIC_FLOPPY_REF_NUM;
	entry->flags = (uint16_t)(code[0] | D_OPENED);
	memcpy(entry->name, bytes + DRIVER_HEADER, 6);
	classic_HSetState(entry->dce_handle, (int8_t)(classic_HGetState(entry->dce_handle) | LOCK_BIT));
	dce = dce_bytes(entry);
	classic_put32(dce + DCE_DRIVER, entry->resource_at);
	classic_put16(dce + DCE_FLAGS, entry->flags);
	classic_put16(dce + DCE_REFNUM, (uint16_t)entry->ref_num);
	classic_put32((uint8_t *)drivers.unit_table + 4 * unit, guest_of(entry->dce_handle));
	classic_floppy_bind(&source, drivers.lowmem, guest_ptr);
}

void classic_driver_bind(const struct classic_glue_env *env, uint8_t *lowmem)
{
	classic_driver_shutdown();
	drivers.env = env;
	drivers.lowmem = lowmem;
	drivers.unit_table = classic_NewPtrSysClear(UNIT_COUNT * 4);
	/* A control, status or prime routine may end by jumping through JIODone instead of returning (Inside
	   Macintosh: Devices, IODone). Requests complete before the call returns, so IODone is a return to the caller. */
	drivers.io_done = classic_NewPtrSysClear(2);
	if (lowmem != NULL) {
		if (drivers.io_done != NULL) {
			classic_put16(drivers.io_done, OP_RTS);
			classic_put32(lowmem + LM_JIODONE, guest_of(drivers.io_done));
		}
		classic_put32(lowmem + LM_UTABLE_BASE, guest_of(drivers.unit_table));
		classic_put16(lowmem + LM_UNIT_COUNT, UNIT_COUNT);
		classic_put16(lowmem + LM_MBAR_ENABLE, 0);
	}
	open_disk_driver();
}

void classic_driver_goodbye(void)
{
	unsigned i;

	/* The good-bye message belongs to process teardown, not CloseDeskAcc. The DCE flag is live state. */
	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce = dce_bytes(entry);

		if (is_open(entry) && dce != NULL && !entry->said_goodbye
			&& (classic_get16(dce + DCE_FLAGS) & D_NEED_GOODBYE)) {
			entry->said_goodbye = 1;  /* a driver that quits the program from here is not told again */
			(void)desk_control(entry, GOOD_BYE, NULL, 0);
		}
	}
}

/* Frees the drivers without running their code: the engine may be gone (see classic_driver_goodbye). */
void classic_driver_shutdown(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++)
		if (drivers.unit[i].resource != NULL)
			free_entry(&drivers.unit[i]);
	for (i = 0; i < UNIT_COUNT; i++)
		if (drivers.installed[i] != NULL)
			classic_DisposeHandle(drivers.installed[i]);
	if (drivers.unit_table != NULL)
		classic_DisposePtr(drivers.unit_table);
	if (drivers.io_done != NULL)
		classic_DisposePtr(drivers.io_done);
	if (drivers.lowmem != NULL) {
		classic_put32(drivers.lowmem + LM_JIODONE, 0);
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
	if (entry->closed) {  /* its code is still running */
		if (entry->resource != resource)
			release_resource(resource);
		*result = OPEN_ERR;
		return 1;
	}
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
	if (entry->resource != NULL || drivers.installed[unit] != NULL) {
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
	/* Locked while the driver is open: programs keep the DCE's address (A1). */
	classic_HSetState(entry->dce_handle, (int8_t)(classic_HGetState(entry->dce_handle) | LOCK_BIT));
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
	*ref_num = entry->ref_num;
	err = call_desk_entry(entry, 0, pb);
	if (own_pb)
		classic_DisposePtr(pb);
	if (entry->resource != resource) {  /* the open routine closed it */
		*result = err;
		return 1;
	}
	if (err != 0) {
		clear_entry(entry);
		*result = err;
		return 1;
	}
	dce = dce_bytes(entry);  /* the open routine may have moved it */
	if (dce == NULL) {
		clear_entry(entry);
		*result = D_INST_ERR;
		return 1;
	}
	entry->flags = classic_get16(dce + DCE_FLAGS) | D_OPENED | D_ACTIVE;
	classic_put16(dce + DCE_FLAGS, entry->flags);
	/* An accessory makes its window invisible and OpenDeskAcc displays it (Inside Macintosh: Devices,
	   "Opening and Closing a Desk Accessory"). */
	if (desk && classic_get32(dce + DCE_WINDOW) != 0) {
		void *window = native_window(guest_ptr(classic_get32(dce + DCE_WINDOW)));

		ShowWindow(window);
		SelectWindow(window);
	}
	*result = 0;
	return 1;
}

/* The DRVR of a name: the name as given, else with or without the NUL with which a desk accessory's name starts. */
static void *driver_named(const uint8_t *name)
{
	uint8_t alternate[256];
	void *resource = named_resource(name);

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
	return resource;
}

/* The unit of a reference number, -1 for one outside the unit table. */
static int unit_of(int16_t ref_num)
{
	int unit = ~(int)ref_num;

	return ref_num < 0 && unit < UNIT_COUNT ? unit : -1;
}

/* DriverInstall (_DrvrInstall): a DCE in the unit table with dCtlRefNum and dRAMBased set and every other field clear. The driver
   pointer it is given is not stored: the program fills dCtlDriver and the flags (Inside Macintosh: Devices, DriverInstall). */
int16_t classic_driver_install(int16_t ref_num)
{
	const int unit = unit_of(ref_num);
	uint8_t *dce;
	void *handle;

	if (unit < 0 || drivers.unit_table == NULL || drivers.unit[unit].resource != NULL)
		return BAD_UNIT_ERR;
	handle = classic_NewHandleSysClear(DCE_SIZE);
	if (handle == NULL || classic_get32(handle) == 0)
		return MEM_FULL_ERR;
	/* locked: programs keep the DCE's address */
	classic_HSetState(handle, (int8_t)(classic_HGetState(handle) | LOCK_BIT));
	dce = guest_ptr(classic_get32(handle));
	classic_put16(dce + DCE_FLAGS, D_RAM_BASED);
	classic_put16(dce + DCE_REFNUM, (uint16_t)ref_num);
	if (drivers.installed[unit] != NULL)
		classic_DisposeHandle(drivers.installed[unit]);
	drivers.installed[unit] = handle;
	classic_put32((uint8_t *)drivers.unit_table + 4 * unit, guest_of(handle));
	return 0;
}

/* DriverRemove (_DrvrRemove): the DCE is disposed and, for a driver in a resource handle, the resource released. */
int16_t classic_driver_remove(int16_t ref_num)
{
	const int unit = unit_of(ref_num);
	void *handle;
	uint8_t *dce;

	if (unit < 0 || drivers.unit_table == NULL)
		return BAD_UNIT_ERR;
	if (drivers.unit[unit].resource != NULL)
		return REMOV_ERR;
	handle = drivers.installed[unit];
	if (handle == NULL)  /* a driver that OpenDriver installed lost its DCE when it was closed */
		return drivers.was_closed[unit] ? 0 : UNIT_EMPTY_ERR;
	dce = guest_ptr(classic_get32(handle));
	if (dce != NULL && (classic_get16(dce + DCE_FLAGS) & D_RAM_BASED) && classic_get32(dce + DCE_DRIVER) != 0)
		release_resource(guest_ptr(classic_get32(dce + DCE_DRIVER)));
	classic_DisposeHandle(handle);
	drivers.installed[unit] = NULL;
	classic_put32((uint8_t *)drivers.unit_table + 4 * unit, 0);
	return 0;
}

static int same_name(const uint8_t *a, const uint8_t *b)
{
	unsigned i;

	if (a[0] != b[0])
		return 0;
	for (i = 1; i <= a[0]; i++) {
		uint8_t x = a[i], y = b[i];

		if (x >= 'a' && x <= 'z')
			x -= 'a' - 'A';
		if (y >= 'a' && y <= 'z')
			y -= 'a' - 'A';
		if (x != y)
			return 0;
	}
	return 1;
}

/* A driver that DriverInstall made a DCE for is opened by the name in its header: OpenDriver calls its open routine (Inside
   Macintosh: Devices, "Installing a Device Driver"). */
static int open_installed(const uint8_t *name, void *pb, int16_t *ref_num, int16_t *result)
{
	struct driver_entry *entry;
	uint8_t *dce = NULL, *bytes = NULL;
	void *code = NULL;
	uint16_t flags = 0;
	int unit, own_pb = pb == NULL;
	int32_t size;
	int16_t err;

	for (unit = 0; unit < UNIT_COUNT; unit++) {
		if (drivers.installed[unit] == NULL || (dce = guest_ptr(classic_get32(drivers.installed[unit]))) == NULL
			|| classic_get32(dce + DCE_DRIVER) == 0)
			continue;
		flags = classic_get16(dce + DCE_FLAGS);
		code = guest_ptr(classic_get32(dce + DCE_DRIVER));
		bytes = flags & D_RAM_BASED ? handle_bytes(code) : code;
		if (bytes != NULL && same_name(bytes + DRIVER_HEADER, name))
			break;
	}
	if (unit == UNIT_COUNT)
		return 0;
	entry = &drivers.unit[unit];
	if (entry->resource != NULL) {
		*ref_num = entry->ref_num;
		*result = entry->closed ? OPEN_ERR : 0;
		return 1;
	}
	size = flags & D_RAM_BASED ? handle_size(code) : POINTER_DRIVER_MAX;
	if (size <= 0 || !valid_routines(bytes, (uint32_t)size, entry->routine)) {
		memset(entry, 0, sizeof *entry);
		*result = OPEN_ERR;
		return 1;
	}
	entry->installed = 1;
	entry->resource = code;
	entry->pointer_driver = !(flags & D_RAM_BASED);
	entry->dce_handle = drivers.installed[unit];
	entry->resource_at = guest_of(bytes);
	entry->dce_at = classic_get32(entry->dce_handle);
	entry->ref_num = (int16_t)~unit;
	entry->flags = flags;
	memcpy(entry->name, name, 1u + name[0]);
	if (!entry->pointer_driver) {
		entry->resource_state = (uint8_t)classic_HGetState(code);
		entry->held_lock = (flags & D_NEED_LOCK) != 0;
		if (entry->held_lock)
			lock_handle(code);
	}
	if (pb == NULL)
		pb = classic_NewPtrSysClear(PB_SIZE);
	if (pb == NULL) {
		clear_entry(entry);
		*result = OPEN_ERR;
		return 1;
	}
	classic_put16((uint8_t *)pb + PB_IOREFNUM, (uint16_t)entry->ref_num);
	*ref_num = entry->ref_num;
	err = call_entry(entry, 0, pb);
	if (own_pb)
		classic_DisposePtr(pb);
	if (entry->resource == code) {  /* the open routine did not close it */
		if (err != 0) {
			clear_entry(entry);
		} else if ((dce = dce_bytes(entry)) != NULL) {
			entry->flags = classic_get16(dce + DCE_FLAGS) | D_OPENED | D_ACTIVE;
			classic_put16(dce + DCE_FLAGS, entry->flags);
		}
	}
	*result = err;
	return 1;
}

int classic_driver_open_named(const uint8_t *name, void *pb, int16_t *ref_num, int16_t *result)
{
	void *resource;
	int16_t id = 0;

	if (name == NULL || ref_num == NULL || result == NULL)
		return 0;
	if (drivers.unit[~CLASSIC_FLOPPY_REF_NUM].disk_driver && same_name(drivers.unit[~CLASSIC_FLOPPY_REF_NUM].name, name)) {
		*ref_num = CLASSIC_FLOPPY_REF_NUM;  /* open already */
		*result = 0;
		return 1;
	}
	if (open_installed(name, pb, ref_num, result))
		return 1;
	resource = driver_named(name);
	if (resource == NULL)
		return 0;
	resource_info(resource, &id, NULL);
	return install_resource(resource, id, name, 0, pb, ref_num, result);
}

int classic_driver_open_id(int16_t id, const uint8_t *display_name, int16_t *ref_num, int16_t *result)
{
	return install_resource(id_resource(id), id, display_name, 1, NULL, ref_num, result);
}

/* Whether the calls for this reference number are the Device Manager's: a driver is open, or DriverInstall made its DCE. */
int classic_driver_has_ref(int16_t ref_num)
{
	const int unit = unit_of(ref_num);

	return entry_of(ref_num) != NULL || (unit >= 0 && drivers.installed[unit] != NULL);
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

	if (entry == NULL) {
		if (unit_of(ref_num) < 0)
			return BAD_UNIT_ERR;
		return drivers.installed[unit_of(ref_num)] != NULL ? NOT_OPEN_ERR : UNIT_EMPTY_ERR;
	}
	if (entry->disk_driver)  /* the File Manager's volumes use it too: it stays open */
		return 0;
	pb = classic_NewPtrSysClear(PB_SIZE);
	if (pb == NULL)
		return OPEN_ERR;
	classic_put16(pb + PB_IOREFNUM, (uint16_t)ref_num);
	err = call_desk_entry(entry, 4, pb);
	classic_DisposePtr(pb);
	/* A negative close result, including closErr, leaves the driver and its DCE installed. */
	if (err >= 0)
		clear_entry(entry);
	return err;
}

int16_t classic_driver_dispatch(void *block, enum classic_driver_call call)
{
	uint8_t *pb = block;
	struct driver_entry *entry;
	uint8_t *dce;
	uint16_t flags;
	int16_t refusal = 0;
	unsigned routine;

	if (pb == NULL)
		return PARAM_ERR;
	entry = entry_of((int16_t)classic_get16(pb + PB_IOREFNUM));
	if (entry == NULL) {
		const int unit = unit_of((int16_t)classic_get16(pb + PB_IOREFNUM));

		return unit >= 0 && drivers.installed[unit] != NULL ? NOT_OPEN_ERR : BAD_UNIT_ERR;
	}
	dce = dce_bytes(entry);
	if (dce == NULL)
		return BAD_UNIT_ERR;
	flags = classic_get16(dce + DCE_FLAGS);
	/* The Device Manager itself refuses a call the driver does not say it answers (Inside Macintosh: Devices). */
	switch (call) {
	case CLASSIC_DRIVER_READ:
	case CLASSIC_DRIVER_WRITE:
		routine = 1;
		classic_put16(pb + PB_IOTRAP, call == CLASSIC_DRIVER_READ ? TRAP_READ : TRAP_WRITE);
		if (!(flags & (call == CLASSIC_DRIVER_READ ? D_READ_ENABLE : D_WRIT_ENABLE)))
			refusal = call == CLASSIC_DRIVER_READ ? READ_ERR : WRIT_ERR;
		break;
	case CLASSIC_DRIVER_CONTROL:
		routine = 2;
		if (!(flags & D_CTL_ENABLE))
			refusal = CONTROL_ERR;
		break;
	case CLASSIC_DRIVER_KILL_IO:
		routine = 2;
		classic_put16(pb + PB_CSCODE, 1);
		break;
	case CLASSIC_DRIVER_STATUS:
		routine = 3;
		/* status code 1 is answered with the handle of the DCE and does not reach the driver */
		if (classic_get16(pb + PB_CSCODE) == STATUS_GET_DCE) {
			classic_put32(pb + PB_CSPARAM, guest_of(entry->dce_handle));
			classic_put16(pb + PB_IORESULT, 0);
			return 0;
		}
		if (!(flags & D_STAT_ENABLE))
			refusal = STATUS_ERR;
		break;
	default: return PARAM_ERR;
	}
	if (entry->disk_driver && refusal == 0) {
		const int16_t result = classic_floppy_call(pb, dce, call);

		classic_put16(pb + PB_IORESULT, (uint16_t)result);
		return result;
	}
	if (refusal != 0) {
		classic_put16(pb + PB_IORESULT, (uint16_t)refusal);
		return refusal;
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
	err = call_desk_entry(entry, 2, pb);
	classic_DisposePtr(pb);
	return err;
}

int16_t classic_desk_open(const uint8_t *name)
{
	int16_t ref_num = 0, result = D_INST_ERR, id = 0;
	void *resource;

	if (name == NULL)
		return 0;
	resource = driver_named(name);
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

	if (entry != NULL && entry->desk)
		(void)classic_driver_close(ref_num);
}

int classic_desk_window(void *window, int16_t *ref_num)
{
	void *guest;
	int16_t kind;
	unsigned i;

	if (window == NULL)
		return 0;
	/* The program's storage of the window, else the window itself: a 32-bit WindowPtr is its WindowRecord, also
	   for Darling's own windows, whose windowKind is positive. */
	guest = guest_window(window);
	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (is_open(entry) && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& classic_get32(dce + DCE_WINDOW) == guest_of(guest)) {
			if (ref_num != NULL)
				*ref_num = entry->ref_num;
			return 1;
		}
	}
	/* A desk accessory writes windowKind directly in its guest WindowRecord. */
	kind = (int16_t)classic_get16((uint8_t *)guest + 108);
	if (kind >= 0 || entry_of(kind) == NULL || !entry_of(kind)->desk)
		return 0;
	if (ref_num != NULL)
		*ref_num = kind;
	return 1;
}

static int16_t desk_event(struct driver_entry *entry, const void *event)
{
	uint8_t param[4], *copy;
	int16_t result;

	if (event == NULL)
		return PARAM_ERR;
	copy = classic_NewPtrSysClear(16);
	if (copy == NULL)
		return OPEN_ERR;
	memcpy(copy, event, 16);
	classic_put32(param, guest_of(copy));
	result = desk_control(entry, ACC_EVENT, param, sizeof param);
	classic_DisposePtr(copy);
	return result;
}

void classic_desk_click(void *event, void *window)
{
	struct { int16_t top, left, bottom, right; } bounds = { -32767, -32767, 32767, 32767 };
	int16_t ref_num;
	struct driver_entry *entry;
	void *native, *found = NULL;
	uint32_t where;
	int16_t part;

	if (event == NULL || !classic_desk_window(window, &ref_num) || (entry = entry_of(ref_num)) == NULL)
		return;
	native = native_window(guest_window(window));
	where = classic_get32((uint8_t *)event + 10);
	part = FindWindow(where, &found);
	if (found != NULL && native_window(guest_window(found)) != native)
		return;
	if (part == IN_CONTENT) {
		if (FrontWindow() != native)
			SelectWindow(native);
		else
			(void)desk_event(entry, event);
	} else if (part == IN_DRAG) {
		void *gray = GetGrayRgn();

		if (gray != NULL)
			(void)GetRegionBounds(gray, &bounds);
		DragWindow(native, where, &bounds);
	} else if (part == IN_GO_AWAY && TrackGoAway(native, where))
		classic_desk_close(ref_num);
}

uint8_t classic_desk_event(void *event)
{
	uint8_t *e = event;
	void *window;
	struct driver_entry *entry;
	int16_t ref_num;
	uint16_t what, mask;

	if (e == NULL)
		return 0;
	what = classic_get16(e);
	if (what == NULL_EVT || what == MOUSE_DOWN)
		return 0;
	if (what == UPDATE_EVT || what == ACTIVATE_EVT)
		window = guest_ptr(classic_get32(e + 2));
	else if (what == MOUSE_UP || what == KEY_DOWN || what == KEY_UP || what == AUTO_KEY)
		window = guest_window(FrontWindow());
	else
		return 0;
	if (!classic_desk_window(window, &ref_num) || (entry = entry_of(ref_num)) == NULL)
		return 0;
	{
		uint8_t *dce = dce_bytes(entry);

		if (dce == NULL)
			return 0;
		mask = classic_get16(dce + DCE_EMASK);
	}
	if (what >= 16 || (mask & (1u << what)) == 0)
		return 0;
	(void)desk_event(entry, event);
	return 1;
}

void classic_desk_task(void)
{
	uint32_t now = TickCount();
	void *front = guest_window(FrontWindow());
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;
		uint32_t due;
		int16_t delay;

		if (!is_open(entry) || !entry->desk)
			continue;
		dce = dce_bytes(entry);
		if (dce == NULL)
			continue;
		if (classic_get16(dce + DCE_FLAGS) & D_NEED_TIME) {
			due = classic_get32(dce + DCE_CURTICKS);
			if ((int32_t)(now - due) >= 0) {
				(void)desk_control(entry, ACC_RUN, NULL, 0);
				dce = dce_bytes(entry);
				if (dce == NULL || !is_open(entry))
					continue;
				delay = (int16_t)classic_get16(dce + DCE_DELAY);
				classic_put32(dce + DCE_CURTICKS, now + (uint16_t)(delay > 0 ? delay : 1));
			}
		}
		if (classic_get32(dce + DCE_WINDOW) == guest_of(front))
			(void)desk_control(entry, ACC_CURSOR, NULL, 0);
	}
}

static struct driver_entry *menu_owner(uint16_t selected_menu)
{
	uint16_t owner_menu = drivers.lowmem != NULL ? classic_get16(drivers.lowmem + LM_MBAR_ENABLE) : 0;
	unsigned i;

	if (owner_menu == 0)
		owner_menu = selected_menu;
	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (is_open(entry) && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& classic_get16(dce + DCE_MENU) == owner_menu)
			return entry;
	}
	return NULL;
}

void classic_desk_menu(int32_t selection)
{
	uint16_t menu = (uint16_t)((uint32_t)selection >> 16);
	uint8_t param[4];
	struct driver_entry *entry;

	classic_put32(param, (uint32_t)selection);
	entry = menu_owner(menu);
	if (entry != NULL)
		(void)desk_control(entry, ACC_MENU, param, sizeof param);
}

int classic_desk_menu_selection(int32_t selection)
{
	uint16_t menu = (uint16_t)((uint32_t)selection >> 16);

	if (selection == 0 || menu_owner(menu) == NULL)
		return 0;
	classic_desk_menu(selection);
	return 1;
}

uint8_t classic_desk_edit(int16_t command)
{
	static const int16_t code[] = { ACC_UNDO, -1, ACC_CUT, ACC_COPY, ACC_PASTE, ACC_CLEAR };
	void *window = guest_window(FrontWindow());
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
		if (is_open(&drivers.unit[i]) && drivers.unit[i].desk)
			return 1;
	return 0;
}

int classic_desk_any_window(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++) {
		struct driver_entry *entry = &drivers.unit[i];
		uint8_t *dce;

		if (is_open(entry) && entry->desk && (dce = dce_bytes(entry)) != NULL
			&& classic_get32(dce + DCE_WINDOW) != 0)
			return 1;
	}
	return 0;
}

void classic_desk_close_all(void)
{
	unsigned i;

	for (i = 0; i < UNIT_COUNT; i++)
		if (is_open(&drivers.unit[i]) && drivers.unit[i].desk)
			classic_desk_close(drivers.unit[i].ref_num);
}
