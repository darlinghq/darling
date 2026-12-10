/* SPDX-License-Identifier: GPL-3.0-only */
/* The International Utilities Package of the classic layer (classic_pack6.c) on mocks of Carbon's Resource Manager and Memory Manager: the
   itl resources it finds, what it does with a handle that is NIL, empty, too small or not a handle at all, and the handles of a 24-bit
   application's zone, whose master pointers carry flag bytes. The resources are the ones the classic System file carries: the bytes
   come from the Rez sources of resources/ (T8), so the formatters are tried on what an application would be given. */
#include <stdlib.h>

#include "classic_pack6.h"
#include "mem_test.h"

/* The directory of the Rez sources: CMake gives its path, a syntax check from the top of the tree finds it here */
#ifndef CLASSIC_RESOURCES_DIR
#define CLASSIC_RESOURCES_DIR "src/frameworks/Carbon/Classic/resources"
#endif

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u
#define MASK24 0x00FFFFFFu

/* ---- the itl resources: the bytes of the data blocks of the Rez sources ---- */

/* The bytes of `data 'type' (0, ...) { ... };` in a Rez source: the $"..." hex strings, without // and block comments. Returns the length. */
static size_t rez_data(const char *file, const char *type, uint8_t *out, size_t cap)
{
	static char text[1 << 16];
	char key[32];
	FILE *f = fopen(file, "rb");
	size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0, len = 0;
	char *p;
	int comment = 0;

	if (f)
		fclose(f);
	text[n] = 0;
	snprintf(key, sizeof key, "data '%s' (0", type);
	p = strstr(text, key);
	for (; p != NULL && *p; p++) {
		if (comment) {
			if (p[0] == '*' && p[1] == '/')
				comment = 0, p++;
		} else if (p[0] == '/' && p[1] == '*') {
			comment = 1, p++;
		} else if (p[0] == '/' && p[1] == '/') {
			while (p[1] && p[1] != '\n')
				p++;
		} else if (p[0] == '}' && p[1] == ';') {
			break;
		} else if (p[0] == '$' && p[1] == '"') {
			unsigned hi = 0;
			int half = 0;

			for (p += 2; *p && *p != '"'; p++) {
				int v = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;

				if (v < 0)
					continue;
				if (!half) {
					hi = (unsigned)v;
					half = 1;
				} else if (len < cap) {
					out[len++] = (uint8_t)(hi << 4 | (unsigned)v);
					half = 0;
				}
			}
		}
	}
	return len;
}

enum { MAX_ITL = 4096 };
static uint8_t itl0_bytes[MAX_ITL], itl1_bytes[MAX_ITL], itl2_bytes[MAX_ITL], itl4_bytes[MAX_ITL];
static size_t itl0_len, itl1_len, itl2_len, itl4_len;

static void load_resources(void)
{
	itl0_len = rez_data(CLASSIC_RESOURCES_DIR "/NumberAndDate.r", "itl0", itl0_bytes, sizeof itl0_bytes);
	itl1_len = rez_data(CLASSIC_RESOURCES_DIR "/NumberAndDate.r", "itl1", itl1_bytes, sizeof itl1_bytes);
	itl2_len = rez_data(CLASSIC_RESOURCES_DIR "/StringManipulation.r", "itl2", itl2_bytes, sizeof itl2_bytes);
	itl4_len = rez_data(CLASSIC_RESOURCES_DIR "/Tokens.r", "itl4", itl4_bytes, sizeof itl4_bytes);
}

/* ---- a mock of Carbon's Resource Manager and Memory Manager, for a 32-bit application: a handle is a pointer to its block's pointer ---- */

struct mock_handle {
	uint8_t *block;
	int32_t size;
};
static struct mock_handle handles[64];
static unsigned nhandles;
static struct mock_handle *resource_of[6];  /* the handle GetResource gives for 'itl0' to 'itl5' ID 0, NULL for none */
static unsigned get_resource_calls;
static uint32_t last_type;
static int16_t last_id;

static struct mock_handle *new_handle(const uint8_t *data, size_t len)
{
	struct mock_handle *h = &handles[nhandles++];

	h->block = calloc(1, len + 1);
	memcpy(h->block, data, len);
	h->size = (int32_t)len;
	return h;
}

static void *mock_get_resource(uint32_t type, int16_t id)
{
	get_resource_calls++;
	last_type = type;
	last_id = id;
	if (id != 0 || (type >> 8) != CLASSIC_FOURCC(0, 'i', 't', 'l') || (type & 0xFF) < '0' || (type & 0xFF) > '5')
		return NULL;
	return resource_of[(type & 0xFF) - '0'];
}

/* Carbon's GetHandleSize reads *h itself (MacMemory.cpp), so it would crash on a pointer into low memory: a call that reaches this mock with
   one is counted, and the tests fail on it. For a pointer it did not hand out the mock says 0, as Carbon does for an empty handle
   (nilHandleErr): that proves only what the code does with a 0, not that Carbon would survive a wild pointer. */
static unsigned low_size_calls;

static int32_t mock_get_handle_size(void *h)
{
	unsigned i;

	if ((uintptr_t)h < CLASSIC_GLUE_LOWMEM_SIZE)
		low_size_calls++;
	for (i = 0; i < nhandles; i++)
		if (h == &handles[i])
			return handles[i].block != NULL ? handles[i].size : 0;
	return 0;
}

void (*classic_glue_import(const char *name))(void)
{
	if (!strcmp(name, "GetResource"))
		return (void (*)(void))mock_get_resource;
	if (!strcmp(name, "GetHandleSize"))
		return (void (*)(void))mock_get_handle_size;
	return NULL;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static void reset32(void)
{
	unsigned i;

	for (i = 0; i < nhandles; i++)
		free(handles[i].block);
	memset(handles, 0, sizeof handles);
	memset(resource_of, 0, sizeof resource_of);
	nhandles = 0;
	get_resource_calls = 0;
	low_size_calls = 0;
	classic_mem_install(NULL);
	resource_of[0] = new_handle(itl0_bytes, itl0_len);
	resource_of[1] = new_handle(itl1_bytes, itl1_len);
	resource_of[2] = new_handle(itl2_bytes, itl2_len);
	resource_of[4] = new_handle(itl4_bytes, itl4_len);
}

/* ---- the zone of a 24-bit application, with a mock Resource Manager under classic24_GetResource ---- */

static const struct classic_glue_env env24 = { .base = arena, .lowmem = LOWMEM_AT, .addr_mask = MASK24 };
static uint8_t carbon_itl0[32];
static struct { uint8_t *data; } carbon_handle = { carbon_itl0 };
static unsigned carbon_gets;

static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	(void)ctx; (void)name;
	carbon_gets++;
	if (which == CLASSIC_RES_GET && type == CLASSIC_FOURCC('i', 't', 'l', '0') && arg == 0)
		return &carbon_handle;
	carbon_state.res_err = -192;
	return NULL;
}
static const struct classic_res_ops res_ops = { .get = r_get };

static void zone_fixture(void)
{
	struct classic_error err;

	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	memset(arena + ZONE_AT, 0, ZONE_RESERVE);
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the zone heap initialises", classic_mem_init_zone(&mem, &mock_carbon, &env24, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	mem.rh.ops = &res_ops;
}

static void test_resources_32(void)
{
	uint8_t metric[32];
	struct mock_handle *h;
	uint8_t *stale;

	reset32();
	CHECK("the U.S. resources are in the Rez sources", itl0_len == 32 && itl1_len == 332 && itl2_len > 64 && itl4_len > 64);
	CHECK("GetIntlResource(0) asks the Resource Manager for 'itl0' 0", classic_GetIntlResource(0) == resource_of[0]
		&& last_type == CLASSIC_FOURCC('i', 't', 'l', '0') && last_id == 0);
	CHECK("GetIntlResource(1) is 'itl1' 0", classic_GetIntlResource(1) == resource_of[1] && last_type == CLASSIC_FOURCC('i', 't', 'l', '1'));
	CHECK("GetIntlResource(2), (4) and (5) ask for 'itl2', 'itl4' and 'itl5'", classic_GetIntlResource(2) == resource_of[2]
		&& last_type == CLASSIC_FOURCC('i', 't', 'l', '2') && classic_GetIntlResource(4) == resource_of[4] && last_type == CLASSIC_FOURCC('i', 't', 'l', '4')
		&& classic_GetIntlResource(5) == NULL && last_type == CLASSIC_FOURCC('i', 't', 'l', '5'));
	get_resource_calls = 0;
	CHECK("any other ID is NIL without asking", classic_GetIntlResource(3) == NULL && classic_GetIntlResource(6) == NULL
		&& classic_GetIntlResource(-1) == NULL && classic_GetIntlResource(0x130) == NULL && get_resource_calls == 0);
	classic_ClearIntlResourceCache();
	CHECK("ClearIntlResourceCache asks for nothing", get_resource_calls == 0);

	CHECK("IsMetric is false for the U.S. numeric format", classic_IsMetric() == 0);
	memcpy(metric, itl0_bytes, 32);
	metric[29] = 0xFF;
	free(resource_of[0]->block);
	resource_of[0]->block = calloc(1, 32);
	memcpy(resource_of[0]->block, metric, 32);
	CHECK("IsMetric is true when metricSys is 255", classic_IsMetric() == 1);

	/* a handle that is not one: NIL, a pointer into low memory, one the Memory Manager knows nothing of, empty, too small */
	CHECK("a NIL handle gives no data", classic_IsMetric() == 1 && (resource_of[0] = NULL, classic_IsMetric() == 0));
	h = new_handle(metric, 32);
	resource_of[0] = h;
	CHECK("a good handle again", classic_IsMetric() == 1);
	stale = h->block;
	h->block = NULL;
	CHECK("an empty (purged) handle is refused", classic_IsMetric() == 0);
	h->block = stale;
	h->size = 31;
	CHECK("a handle of 31 bytes is too small for an itl0", classic_IsMetric() == 0);
	h->size = 32;
	resource_of[0] = (struct mock_handle *)(uintptr_t)0x1234;
	CHECK("a pointer in low memory is no handle and never reaches the Memory Manager", classic_IsMetric() == 0 && low_size_calls == 0);
	h->block = (uint8_t *)(uintptr_t)0x1234;
	resource_of[0] = h;
	CHECK("a handle whose master pointer is in low memory has no block", classic_IsMetric() == 0);
	h->block = stale;
	resource_of[0] = (struct mock_handle *)&metric;
	CHECK("a pointer the mock Memory Manager reports as 0 bytes is refused", classic_IsMetric() == 0);
}

static void test_resources_24(void)
{
	void *h;

	zone_fixture();
	memcpy(carbon_itl0, itl0_bytes, 32);
	carbon_state.foreign_size = 32;
	h = classic_GetIntlResource(0);
	CHECK("in a 24-bit application GetIntlResource gives a handle of the zone", h != NULL && carbon_gets == 1
		&& classic_mem_in_zone(&mem, (uint32_t)((uint8_t *)h - arena)));
	CHECK("IsMetric reads it: not metric", classic_IsMetric() == 0);
	carbon_itl0[29] = 0xFF;
	memcpy(gm(classic_get32(h) & MASK24), carbon_itl0, 32);
	CHECK("IsMetric reads the zone's copy: metric", classic_IsMetric() == 1);
	classic24_HLock(h);
	gm((uint32_t)((uint8_t *)h - arena))[0] |= 0x40;  /* BSET #6,(A0): the program sets flag bits in the master pointer itself */
	CHECK("a locked handle with flag bits set by the program still reads", classic_IsMetric() == 1);
	classic_mem_install(NULL);
}

int main(void)
{
	load_resources();
	test_resources_32();
	test_resources_24();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
