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
	GET_1_RESOURCE, H_LOCK, H_UNLOCK, LM_GET_RES_LOAD, H_GET_STATE, H_SET_STATE, ROUTINE_COUNT };

#define OPTIONAL_FROM LM_GET_RES_LOAD

static const char *const names[] = {
	[MEM_ERROR] = "MemError", [SET_MEM_ERROR] = "LMSetMemErr", [RES_ERROR] = "ResError", [SET_RES_ERROR] = "LMSetResErr",
	[CUR_RES_FILE] = "CurResFile", [USE_RES_FILE] = "UseResFile", [CLOSE_RES_FILE] = "CloseResFile", [SET_RES_LOAD] = "SetResLoad",
	[NEW_HANDLE] = "NewHandle", [NEW_HANDLE_CLEAR] = "NewHandleClear", [NEW_PTR] = "NewPtr", [NEW_PTR_CLEAR] = "NewPtrClear",
	[DISPOSE_HANDLE] = "DisposeHandle", [DISPOSE_PTR] = "DisposePtr", [SET_HANDLE_SIZE] = "SetHandleSize",
	[GET_HANDLE_SIZE] = "GetHandleSize", [RELEASE_RESOURCE] = "ReleaseResource", [GET_1_RESOURCE] = "Get1Resource",
	[H_LOCK] = "HLock", [H_UNLOCK] = "HUnlock", [LM_GET_RES_LOAD] = "LMGetResLoad", [H_GET_STATE] = "HGetState",
	[H_SET_STATE] = "HSetState",
};
_Static_assert(sizeof names / sizeof names[0] == ROUTINE_COUNT, "a name for every routine");
_Static_assert(ROUTINE_COUNT <= CLASSIC_CARBON_ROUTINES, "room for every routine");

#define FN(c, i, type) ((type)(c)->fn[i])

static struct classic_carbon_host *self(void *ctx)
{
	return ctx;
}

static int in_guest_range(uintptr_t at, uint32_t length, uint64_t limit)
{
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

static void *c_new_handle(void *ctx, int32_t size, int clear)
{
	struct classic_carbon_host *c = self(ctx);
	void **h = FN(c, clear ? NEW_HANDLE_CLEAR : NEW_HANDLE, void **(*)(int32_t))(size);
	uint32_t bytes = size > 0 ? (uint32_t)size : 1u;

	if (h && (!in_guest_range((uintptr_t)h, (uint32_t)sizeof *h, c->address_limit)
		|| (*h && !in_guest_range((uintptr_t)*h, bytes, c->address_limit)))) {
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

	if (p && !in_guest_range((uintptr_t)p, bytes, c->address_limit)) {
		c_dispose_ptr(c, p);
		c_set_mem_error(c, CLASSIC_MEM_FULL);
		return NULL;
	}
	return p;
}

enum classic_status classic_carbon_host_bind(struct classic_carbon_host *c, const struct cfm_host *host, struct classic_error *err)
{
	int i;

	*c = (struct classic_carbon_host){
		.carbon = { .ctx = c, c_mem_error, c_set_mem_error, c_res_error, c_set_res_error, c_cur_res_file, c_use_res_file,
			c_res_load, c_set_res_load, c_new_handle, c_new_ptr, c_dispose_handle, c_dispose_ptr, c_set_handle_size,
			c_handle_size, c_release_resource, c_h_get_state, c_h_set_state },
		.address_limit = DEFAULT_ADDRESS_LIMIT,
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
	return CLASSIC_OK;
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

int classic_carbon_host_load_code(struct classic_carbon_host *c, int16_t id, uint64_t limit, uint8_t **host, uint32_t *address,
	uint32_t *length)
{
	void **h = FN(c, GET_1_RESOURCE, void **(*)(uint32_t, int16_t))(CLASSIC_RES_CODE, id);
	uintptr_t at;
	int32_t size;

	if (!h || !*h)
		return 0;
	size = c_handle_size(c, h);
	if (size <= 0)
		return 0;
	FN(c, H_LOCK, void (*)(void *))(h);
	at = (uintptr_t)*h;
	if (!in_guest_range(at, (uint32_t)size, limit)) {
		FN(c, H_UNLOCK, void (*)(void *))(h);
		return 0;
	}
	*host = (uint8_t *)*h;
	*address = (uint32_t)at;
	*length = (uint32_t)size;
	return 1;
}

void classic_carbon_host_release_code(struct classic_carbon_host *c, int16_t id)
{
	void **h = FN(c, GET_1_RESOURCE, void **(*)(uint32_t, int16_t))(CLASSIC_RES_CODE, id);

	if (h)
		FN(c, H_UNLOCK, void (*)(void *))(h);
}
