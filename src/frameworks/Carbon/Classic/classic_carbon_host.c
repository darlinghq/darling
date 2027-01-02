/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_carbon_host.h"

#include <stdint.h>

#include "classic_internal.h"
#include "classic_mem.h"

#define DEFAULT_ADDRESS_LIMIT 0x100000000ULL

/* The Memory Manager and Resource Manager of CarbonCore, as the 32-bit guest declares them (CarbonCore/MacMemory.h,
   Resources.h): Size is long, a handle or pointer is a guest address, OSErr and ResFileRefNum are 16 bits, Boolean is a byte. */
enum { MEM_ERROR, SET_MEM_ERROR, RES_ERROR, SET_RES_ERROR, CUR_RES_FILE, USE_RES_FILE, CLOSE_RES_FILE, SET_RES_LOAD, NEW_HANDLE,
	NEW_HANDLE_CLEAR, NEW_PTR, NEW_PTR_CLEAR, DISPOSE_HANDLE, DISPOSE_PTR, SET_HANDLE_SIZE, GET_HANDLE_SIZE, RELEASE_RESOURCE,
	GET_1_RESOURCE, H_LOCK, H_UNLOCK, LM_GET_RES_LOAD, H_GET_STATE, H_SET_STATE, REALLOCATE_HANDLE, EMPTY_HANDLE,
	/* from here on the routines of the resource handles of a 24-bit application, all optional */
	GET_RESOURCE, GET_NAMED_RESOURCE, GET_1_NAMED_RESOURCE, GET_IND_RESOURCE, GET_1_IND_RESOURCE, GET_STRING, GET_CURSOR, GET_PICTURE,
	GET_ICON, GET_PATTERN, CHANGED_RESOURCE, WRITE_RESOURCE, DETACH_RESOURCE, LOAD_RESOURCE, ADD_RESOURCE, REMOVE_RESOURCE,
	GET_RES_INFO, SET_RES_INFO, GET_RES_ATTRS, SET_RES_ATTRS, HOME_RES_FILE, GET_RESOURCE_SIZE_ON_DISK, SET_PTR_SIZE, NEW_EMPTY_HANDLE, RSRC_MAP_ENTRY,
	COUNT_1_TYPES, GET_1_IND_TYPE, COUNT_1_RESOURCES, RESOURCES_LOCK, RESOURCES_UNLOCK, ROUTINE_COUNT };

#define OPTIONAL_FROM LM_GET_RES_LOAD

static const char *const names[] = {
	[MEM_ERROR] = "MemError", [SET_MEM_ERROR] = "LMSetMemErr", [RES_ERROR] = "ResError", [SET_RES_ERROR] = "LMSetResErr",
	[CUR_RES_FILE] = "CurResFile", [USE_RES_FILE] = "UseResFile", [CLOSE_RES_FILE] = "CloseResFile", [SET_RES_LOAD] = "SetResLoad",
	[NEW_HANDLE] = "NewHandle", [NEW_HANDLE_CLEAR] = "NewHandleClear", [NEW_PTR] = "NewPtr", [NEW_PTR_CLEAR] = "NewPtrClear",
	[DISPOSE_HANDLE] = "DisposeHandle", [DISPOSE_PTR] = "DisposePtr", [SET_HANDLE_SIZE] = "SetHandleSize",
	[GET_HANDLE_SIZE] = "GetHandleSize", [RELEASE_RESOURCE] = "ReleaseResource", [GET_1_RESOURCE] = "Get1Resource",
	[H_LOCK] = "HLock", [H_UNLOCK] = "HUnlock", [LM_GET_RES_LOAD] = "LMGetResLoad", [H_GET_STATE] = "HGetState",
	[H_SET_STATE] = "HSetState", [REALLOCATE_HANDLE] = "ReallocateHandle", [EMPTY_HANDLE] = "EmptyHandle",
	[GET_RESOURCE] = "GetResource", [GET_NAMED_RESOURCE] = "GetNamedResource", [GET_1_NAMED_RESOURCE] = "Get1NamedResource",
	[GET_IND_RESOURCE] = "GetIndResource", [GET_1_IND_RESOURCE] = "Get1IndResource", [GET_STRING] = "GetString", [GET_CURSOR] = "GetCursor",
	[GET_PICTURE] = "GetPicture", [GET_ICON] = "GetIcon", [GET_PATTERN] = "GetPattern", [CHANGED_RESOURCE] = "ChangedResource",
	[WRITE_RESOURCE] = "WriteResource", [DETACH_RESOURCE] = "DetachResource", [LOAD_RESOURCE] = "LoadResource",
	[ADD_RESOURCE] = "AddResource", [REMOVE_RESOURCE] = "RemoveResource", [GET_RES_INFO] = "GetResInfo", [SET_RES_INFO] = "SetResInfo",
	[GET_RES_ATTRS] = "GetResAttrs", [SET_RES_ATTRS] = "SetResAttrs", [HOME_RES_FILE] = "HomeResFile",
	[GET_RESOURCE_SIZE_ON_DISK] = "GetResourceSizeOnDisk", [SET_PTR_SIZE] = "SetPtrSize", [NEW_EMPTY_HANDLE] = "NewEmptyHandle",
	[RSRC_MAP_ENTRY] = "RsrcMapEntry", [COUNT_1_TYPES] = "Count1Types", [GET_1_IND_TYPE] = "Get1IndType",
	[COUNT_1_RESOURCES] = "Count1Resources",
	[RESOURCES_LOCK] = "_ResourceManagerLock", [RESOURCES_UNLOCK] = "_ResourceManagerUnlock",
};
_Static_assert(sizeof names / sizeof names[0] == ROUTINE_COUNT, "a name for every routine");
_Static_assert(ROUTINE_COUNT <= CLASSIC_CARBON_ROUTINES, "room for every routine");

#define FN(c, i, type) ((type)(c)->fn[i])

static struct classic_carbon_host *self(void *ctx)
{
	return ctx;
}

static int in_guest_range(const struct classic_carbon_host *c, const void *block, uint32_t length, uint64_t limit)
{
	const uintptr_t at = (uintptr_t)block - c->guest_base;  /* a block under the base wraps to an address past any limit */

	return at >= CLASSIC_LOWMEM_SIZE && (uint64_t)at < limit && (uint64_t)length <= limit - (uint64_t)at;
}

static int16_t c_mem_error(void *ctx) { return FN(self(ctx), MEM_ERROR, int16_t (*)(void))(); }
static void c_set_mem_error(void *ctx, int16_t e) { FN(self(ctx), SET_MEM_ERROR, void (*)(int16_t))(e); }
static int16_t c_res_error(void *ctx) { return FN(self(ctx), RES_ERROR, int16_t (*)(void))(); }
static void c_set_res_error(void *ctx, int16_t e) { FN(self(ctx), SET_RES_ERROR, void (*)(int16_t))(e); }
static int16_t c_cur_res_file(void *ctx) { return FN(self(ctx), CUR_RES_FILE, int16_t (*)(void))(); }
static void c_use_res_file(void *ctx, int16_t ref) { FN(self(ctx), USE_RES_FILE, void (*)(int16_t))(ref); }
static int c_res_load(void *ctx) { return FN(self(ctx), LM_GET_RES_LOAD, uint8_t (*)(void))() != 0; }
static void c_set_res_load(void *ctx, int load) { FN(self(ctx), SET_RES_LOAD, void (*)(uint8_t))(load != 0); }
static void c_dispose_handle(void *ctx, void *h) { FN(self(ctx), DISPOSE_HANDLE, void (*)(void *))(h); }
static void c_dispose_ptr(void *ctx, void *p) { FN(self(ctx), DISPOSE_PTR, void (*)(void *))(p); }
static void c_set_handle_size(void *ctx, void *h, int32_t size) { FN(self(ctx), SET_HANDLE_SIZE, void (*)(void *, int32_t))(h, size); }
static int32_t c_handle_size(void *ctx, void *h) { return FN(self(ctx), GET_HANDLE_SIZE, int32_t (*)(void *))(h); }
static void c_release_resource(void *ctx, void *h) { FN(self(ctx), RELEASE_RESOURCE, void (*)(void *))(h); }
static int8_t c_h_get_state(void *ctx, void *h) { return FN(self(ctx), H_GET_STATE, int8_t (*)(void *))(h); }
static void c_h_set_state(void *ctx, void *h, int8_t flags) { FN(self(ctx), H_SET_STATE, void (*)(void *, int8_t))(h, flags); }
static void c_reallocate_handle(void *ctx, void *h, int32_t size) { FN(self(ctx), REALLOCATE_HANDLE, void (*)(void *, int32_t))(h, size); }
static void c_empty_handle(void *ctx, void *h) { FN(self(ctx), EMPTY_HANDLE, void (*)(void *))(h); }
static void c_set_ptr_size(void *ctx, void *p, int32_t size) { FN(self(ctx), SET_PTR_SIZE, void (*)(void *, int32_t))(p, size); }
static void *c_new_empty_handle(void *ctx) { return FN(self(ctx), NEW_EMPTY_HANDLE, void *(*)(void))(); }

static void *c_new_handle(void *ctx, int32_t size, int clear)
{
	struct classic_carbon_host *c = self(ctx);
	void **h = FN(c, clear ? NEW_HANDLE_CLEAR : NEW_HANDLE, void **(*)(int32_t))(size);
	uint32_t bytes = size > 0 ? (uint32_t)size : 1u;

	if (h && (!in_guest_range(c, h, (uint32_t)sizeof *h, c->address_limit)
		|| (*h && !in_guest_range(c, *h, bytes, c->address_limit)))) {
		c_dispose_handle(c, h);
		c_set_mem_error(c, CLASSIC_MEM_FULL);
		return NULL;
	}
	return h;
}

static void *c_new_ptr(void *ctx, int32_t size, int clear)
{
	struct classic_carbon_host *c = self(ctx);
	void *p = FN(c, clear ? NEW_PTR_CLEAR : NEW_PTR, void *(*)(int32_t))(size);
	uint32_t bytes = size > 0 ? (uint32_t)size : 1u;

	if (p && !in_guest_range(c, p, bytes, c->address_limit)) {
		c_dispose_ptr(c, p);
		c_set_mem_error(c, CLASSIC_MEM_FULL);
		return NULL;
	}
	return p;
}

/* ---- the Resource Manager on Carbon handles (classic_res_ops) ---- */

static void *r_new_handle(void *ctx, int32_t size)
{
	struct classic_carbon_host *c = self(ctx);

	return FN(c, NEW_HANDLE, void *(*)(int32_t))(size);
}

static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	struct classic_carbon_host *c = self(ctx);
	void *h = NULL;

	switch (which) {
	case CLASSIC_RES_GET: if (c->fn[GET_RESOURCE]) h = FN(c, GET_RESOURCE, void *(*)(uint32_t, int16_t))(type, (int16_t)arg); break;
	case CLASSIC_RES_GET1: if (c->fn[GET_1_RESOURCE]) h = FN(c, GET_1_RESOURCE, void *(*)(uint32_t, int16_t))(type, (int16_t)arg); break;
	case CLASSIC_RES_GET_NAMED:
		if (c->fn[GET_NAMED_RESOURCE]) h = FN(c, GET_NAMED_RESOURCE, void *(*)(uint32_t, const uint8_t *))(type, name);
		break;
	case CLASSIC_RES_GET1_NAMED:
		if (c->fn[GET_1_NAMED_RESOURCE]) h = FN(c, GET_1_NAMED_RESOURCE, void *(*)(uint32_t, const uint8_t *))(type, name);
		break;
	case CLASSIC_RES_GET_IND:
		if (c->fn[GET_IND_RESOURCE]) h = FN(c, GET_IND_RESOURCE, void *(*)(uint32_t, int16_t))(type, (int16_t)arg);
		break;
	case CLASSIC_RES_GET1_IND:
		if (c->fn[GET_1_IND_RESOURCE]) h = FN(c, GET_1_IND_RESOURCE, void *(*)(uint32_t, int16_t))(type, (int16_t)arg);
		break;
	case CLASSIC_RES_GET_STRING: if (c->fn[GET_STRING]) h = FN(c, GET_STRING, void *(*)(int16_t))((int16_t)arg); break;
	case CLASSIC_RES_GET_CURSOR: if (c->fn[GET_CURSOR]) h = FN(c, GET_CURSOR, void *(*)(int16_t))((int16_t)arg); break;
	case CLASSIC_RES_GET_PICTURE: if (c->fn[GET_PICTURE]) h = FN(c, GET_PICTURE, void *(*)(int16_t))((int16_t)arg); break;
	case CLASSIC_RES_GET_ICON: if (c->fn[GET_ICON]) h = FN(c, GET_ICON, void *(*)(int16_t))((int16_t)arg); break;
	case CLASSIC_RES_GET_PATTERN: if (c->fn[GET_PATTERN]) h = FN(c, GET_PATTERN, void *(*)(int16_t))((int16_t)arg); break;
	}
	return h;
}

static void r_changed(void *ctx, void *h) { if (self(ctx)->fn[CHANGED_RESOURCE]) FN(self(ctx), CHANGED_RESOURCE, void (*)(void *))(h); }
static void r_write(void *ctx, void *h) { if (self(ctx)->fn[WRITE_RESOURCE]) FN(self(ctx), WRITE_RESOURCE, void (*)(void *))(h); }
static void r_detach(void *ctx, void *h) { if (self(ctx)->fn[DETACH_RESOURCE]) FN(self(ctx), DETACH_RESOURCE, void (*)(void *))(h); }
static void r_load(void *ctx, void *h) { if (self(ctx)->fn[LOAD_RESOURCE]) FN(self(ctx), LOAD_RESOURCE, void (*)(void *))(h); }
static void r_remove(void *ctx, void *h) { if (self(ctx)->fn[REMOVE_RESOURCE]) FN(self(ctx), REMOVE_RESOURCE, void (*)(void *))(h); }
static void r_add(void *ctx, void *h, uint32_t type, int16_t id, const uint8_t *name)
{
	if (self(ctx)->fn[ADD_RESOURCE])
		FN(self(ctx), ADD_RESOURCE, void (*)(void *, uint32_t, int16_t, const uint8_t *))(h, type, id, name);
}
static void r_get_info(void *ctx, void *h, int16_t *id, uint32_t *type, uint8_t *name)
{
	if (self(ctx)->fn[GET_RES_INFO])
		FN(self(ctx), GET_RES_INFO, void (*)(void *, int16_t *, uint32_t *, uint8_t *))(h, id, type, name);
}
static void r_set_info(void *ctx, void *h, int16_t id, const uint8_t *name)
{
	if (self(ctx)->fn[SET_RES_INFO])
		FN(self(ctx), SET_RES_INFO, void (*)(void *, int16_t, const uint8_t *))(h, id, name);
}
static int16_t r_get_attrs(void *ctx, void *h)
{
	return self(ctx)->fn[GET_RES_ATTRS] ? FN(self(ctx), GET_RES_ATTRS, int16_t (*)(void *))(h) : 0;
}
static void r_set_attrs(void *ctx, void *h, int16_t a)
{
	if (self(ctx)->fn[SET_RES_ATTRS])
		FN(self(ctx), SET_RES_ATTRS, void (*)(void *, int16_t))(h, a);
}
static int16_t r_home_file(void *ctx, void *h)
{
	return self(ctx)->fn[HOME_RES_FILE] ? FN(self(ctx), HOME_RES_FILE, int16_t (*)(void *))(h) : -1;
}
static void r_lock(void *ctx) { FN(self(ctx), RESOURCES_LOCK, void (*)(void))(); }
static void r_unlock(void *ctx) { FN(self(ctx), RESOURCES_UNLOCK, void (*)(void))(); }
static int32_t r_size_on_disk(void *ctx, void *h)
{
	return self(ctx)->fn[GET_RESOURCE_SIZE_ON_DISK] ? FN(self(ctx), GET_RESOURCE_SIZE_ON_DISK, int32_t (*)(void *))(h) : -1;
}

static int32_t r_map_entry(void *ctx, void *h)
{
	return self(ctx)->fn[RSRC_MAP_ENTRY] ? FN(self(ctx), RSRC_MAP_ENTRY, int32_t (*)(void *))(h) : 0;
}

enum classic_status classic_carbon_host_bind(struct classic_carbon_host *c, const struct cfm_host *host, struct classic_error *err)
{
	int i;

	*c = (struct classic_carbon_host){
		.carbon = { .ctx = c, c_mem_error, c_set_mem_error, c_res_error, c_set_res_error, c_cur_res_file, c_use_res_file,
			c_res_load, c_set_res_load, c_new_handle, c_new_ptr, c_dispose_handle, c_dispose_ptr, c_set_handle_size,
			c_handle_size, c_release_resource, c_h_get_state, c_h_set_state, c_reallocate_handle, c_empty_handle, c_set_ptr_size,
			c_new_empty_handle },
		.address_limit = DEFAULT_ADDRESS_LIMIT,
		.guest_base = host->guest_base,
	};
	if (!host->find_routine)
		return classic_fail(err, CLASSIC_ERR_HOST, "the host has no CarbonCore to find the Memory Manager and the Resource Manager in");
	for (i = 0; i < ROUTINE_COUNT; i++) {
		c->fn[i] = host->find_routine(host->ctx, names[i]);
		if (!c->fn[i] && i < OPTIONAL_FROM)
			return classic_fail(err, CLASSIC_ERR_HOST, "%s is not in CarbonCore", names[i]);
	}
	if (!c->fn[LM_GET_RES_LOAD])
		c->carbon.res_load = NULL;
	if (!c->fn[REALLOCATE_HANDLE])
		c->carbon.reallocate_handle = NULL;
	if (!c->fn[EMPTY_HANDLE])
		c->carbon.empty_handle = NULL;
	if (!c->fn[SET_PTR_SIZE])
		c->carbon.set_ptr_size = NULL;
	if (!c->fn[NEW_EMPTY_HANDLE])
		c->carbon.new_empty_handle = NULL;
	c->res = (struct classic_res_ops){ .ctx = c, r_get, r_changed, r_write, r_detach, r_load, r_add, r_remove, r_get_info, r_set_info,
		r_get_attrs, r_set_attrs, r_home_file, r_size_on_disk, r_new_handle, r_map_entry,
		c->fn[RESOURCES_LOCK] ? r_lock : NULL, c->fn[RESOURCES_UNLOCK] ? r_unlock : NULL };
	return CLASSIC_OK;
}

int16_t classic_carbon_host_count1_types(struct classic_carbon_host *c)
{
	return c->fn[COUNT_1_TYPES] ? FN(c, COUNT_1_TYPES, int16_t (*)(void))() : 0;
}

uint32_t classic_carbon_host_get1_ind_type(struct classic_carbon_host *c, int16_t index)
{
	uint32_t type = 0;

	if (c->fn[GET_1_IND_TYPE])
		FN(c, GET_1_IND_TYPE, void (*)(uint32_t *, int16_t))(&type, index);
	return type;
}

int16_t classic_carbon_host_count1_resources(struct classic_carbon_host *c, uint32_t type)
{
	return c->fn[COUNT_1_RESOURCES] ? FN(c, COUNT_1_RESOURCES, int16_t (*)(uint32_t))(type) : 0;
}

void classic_carbon_host_close_res_file(struct classic_carbon_host *c, int16_t ref)
{
	if (c->fn[CLOSE_RES_FILE] && ref != -1)
		FN(c, CLOSE_RES_FILE, void (*)(int16_t))(ref);
}

int classic_carbon_host_get_resource(struct classic_carbon_host *c, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length)
{
	void **h = FN(c, GET_1_RESOURCE, void **(*)(uint32_t, int16_t))(type, id);
	int32_t size;

	if (!h || !*h)
		return 0;
	size = c_handle_size(c, h);
	if (size < 0)
		return 0;
	*data = (const uint8_t *)*h;
	*length = (uint32_t)size;
	return 1;
}

/* The CODE resource of a segment. The application's own resource file comes first, whichever file is current: a program that opened another
   resource file has made that one current. A segment that the application's file does not have is looked up with GetResource, from the
   current file down, as an application that keeps segments in a second file it has opened relies on. */
static void **get_app_code(struct classic_carbon_host *c, int16_t id)
{
	int16_t current = c->app_ref != 0 && c->fn[CUR_RES_FILE] && c->fn[USE_RES_FILE] ? FN(c, CUR_RES_FILE, int16_t (*)(void))() : 0;
	void **h;

	if (current != 0 && current != c->app_ref)
		FN(c, USE_RES_FILE, void (*)(int16_t))(c->app_ref);
	else
		current = 0;
	h = FN(c, GET_1_RESOURCE, void **(*)(uint32_t, int16_t))(CLASSIC_RES_CODE, id);
	if (current != 0)
		FN(c, USE_RES_FILE, void (*)(int16_t))(current);
	if (!h && c->fn[GET_RESOURCE])
		h = FN(c, GET_RESOURCE, void **(*)(uint32_t, int16_t))(CLASSIC_RES_CODE, id);
	return h;
}

int classic_carbon_host_get_code(struct classic_carbon_host *c, int16_t id, const uint8_t **data, uint32_t *length)
{
	void **h = get_app_code(c, id);
	int32_t size;

	if (!h || !*h)
		return 0;
	size = c_handle_size(c, h);
	if (size < 0)
		return 0;
	*data = (const uint8_t *)*h;
	*length = (uint32_t)size;
	return 1;
}

int classic_carbon_host_load_code(struct classic_carbon_host *c, int16_t id, uint64_t limit, uint8_t **host, uint32_t *address,
	uint32_t *length)
{
	void **h = get_app_code(c, id);
	int32_t size;

	if (!h || !*h)
		return 0;
	size = c_handle_size(c, h);
	if (size <= 0)
		return 0;
	FN(c, H_LOCK, void (*)(void *))(h);
	if (!in_guest_range(c, *h, (uint32_t)size, limit)) {
		FN(c, H_UNLOCK, void (*)(void *))(h);
		return 0;
	}
	*host = (uint8_t *)*h;
	*address = (uint32_t)((uintptr_t)*h - c->guest_base);
	*length = (uint32_t)size;
	return 1;
}

void classic_carbon_host_release_code(struct classic_carbon_host *c, int16_t id)
{
	void **h = get_app_code(c, id);

	if (h)
		FN(c, H_UNLOCK, void (*)(void *))(h);
}
