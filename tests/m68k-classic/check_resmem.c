/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* RGetResource, GetMaxResourceSize, RsrcMapEntry, SetResPurge, InitResources, RsrcZoneInit, InitApplZone, SetApplBase and the Sys
   forms of NewEmptyHandle, ReserveMem and RecoverHandle, on a mock Carbon, served through the generated glue. Inside Macintosh volume I,
   "The Resource Manager", and More Macintosh Toolbox, "Resource Manager"; volume II, "The Memory Manager". */
#include "classic_mirror.h"
#include "mem_test.h"

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u
#define TYPE_TEST CLASSIC_FOURCC('T', 'E', 'S', 'T')

static const struct classic_glue_env env24 = { arena, LOWMEM_AT, 0x00FFFFFFu };
static struct classic_mirror mir;
static uint8_t fake_data[16];
static struct { uint8_t *data; } fake_h;
static unsigned written;
static int locked, locked_at_write;
static void r_lock(void *ctx) { (void)ctx; locked++; }
static void r_unlock(void *ctx) { (void)ctx; locked--; }

static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	(void)ctx; (void)name;
	if (which == CLASSIC_RES_GET && type == TYPE_TEST && arg == 128)
		return &fake_h;
	carbon_state.res_err = -192;
	return NULL;
}
static void r_changed(void *ctx, void *h) { (void)ctx; (void)h; }
static void r_write(void *ctx, void *h) { (void)ctx; (void)h; written++; locked_at_write = locked; }
static int16_t r_get_attrs(void *ctx, void *h) { (void)ctx; (void)h; return 0x20; }  /* resPurgeable */
static int32_t r_size_on_disk(void *ctx, void *h) { (void)ctx; (void)h; return (int32_t)sizeof fake_data; }
static int32_t r_map_entry(void *ctx, void *h) { (void)ctx; (void)h; return 0x2E; }
static const struct classic_res_ops res_ops = { .get = r_get, .changed = r_changed, .write = r_write, .get_attrs = r_get_attrs,
	.size_on_disk = r_size_on_disk, .map_entry = r_map_entry, .lock = r_lock, .unlock = r_unlock };

static void fixture24(void)
{
	struct classic_error err;

	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	carbon_state.foreign_size = (int32_t)sizeof fake_data;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	memset(arena + ZONE_AT, 0, ZONE_RESERVE);
	memcpy(fake_data, "ABCDEFGHIJKLMNOP", 16);
	fake_h.data = fake_data;
	written = 0;
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the zone heap initialises",
		classic_mem_init_zone(&mem, &mock_carbon, &env24, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	mem.rh.ops = &res_ops;
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
}

/* a Toolbox call with a LONGINT or handle result: the result slot, the arguments, the trap; returns the result */
static uint32_t toolbox(uint16_t word, const uint32_t *longs, int nlongs, int16_t *integer)
{
	struct thread t;

	thread_init(&t);
	push32(&t, 0);
	for (int i = 0; i < nlongs; i++)
		push32(&t, longs[i]);
	if (integer)
		push16(&t, (uint16_t)*integer);
	thread_call(&t);
	CHECK("a glue serves the Toolbox trap", classic_mirror_call(&mir, &env24, word, &t.r) != NULL);
	CHECK("RTS", pc_of(&t) == RET_ADDR);
	return classic_get32(gm(cg_a(&t.r, 7)));
}

static struct thread os_trap(const struct classic_glue_env *e, uint16_t word, uint32_t d0, uint32_t a0)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	thread_call(&t);
	CHECK("a glue serves the OS trap", classic_mirror_call(&mir, e, word, &t.r) != NULL);
	return t;
}

static void test_resources(void)
{
	uint32_t type = TYPE_TEST, h, args[1];
	int16_t id = 128;

	fixture24();
	h = toolbox(0xA80C, &type, 1, &id);  /* RGetResource */
	CHECK("RGetResource gives a handle of the zone", h >= ZONE_AT && h < ZONE_AT + ZONE_RESERVE);
	CHECK("with the resource's bytes", memcmp(gm(classic_get32(gm(h)) & 0xFFFFFF), "ABCDEFGH", 8) == 0);
	args[0] = h;
	CHECK("GetMaxResourceSize is the size", toolbox(0xA821, args, 1, NULL) == sizeof fake_data);
	CHECK("RsrcMapEntry is the entry's offset", toolbox(0xA9C5, args, 1, NULL) == 0x2E);
	classic_LMSetSysMap(&lm, 7);
	CHECK("InitResources gives the System file", classic_InitResources() == 7);
	classic_RsrcZoneInit();
	CHECK("RsrcZoneInit leaves noErr", carbon_state.res_err == 0);
}

static void test_res_purge(void)
{
	uint8_t *p, *zh;

	fixture24();
	zh = classic24_GetResource((int32_t)TYPE_TEST, 128);
	CHECK("loaded", zh != NULL);
	p = gm(classic_get32(zh) & 0xFFFFFF);
	classic24_ChangedResource(zh);
	p[0] = 'z';  /* a change after ChangedResource, which only the purge warning keeps */
	classic_SetResPurge(1);
	classic_PurgeMem((int32_t)PARTITION);
	CHECK("purged", classic_get32(zh) == 0);
	CHECK("the warning is queued, not given inside the Memory Manager", written == 0);
	classic24_LoadResource(zh);  /* a reload before anything gave the warning, as another thread's would be */
	CHECK("the changed resource was written first", written == 1 && fake_data[0] == 'z' && locked_at_write == 1 && locked == 0);
	CHECK("and is what is loaded again", classic_get32(zh) != 0 && gm(classic_get32(zh) & 0xFFFFFF)[0] == 'z');

	fixture24();
	zh = classic24_GetResource((int32_t)TYPE_TEST, 128);
	classic24_ChangedResource(zh);
	gm(classic_get32(zh) & 0xFFFFFF)[0] = 'y';
	classic_SetResPurge(1);
	classic_PurgeMem((int32_t)PARTITION);
	{  /* any Toolbox trap, one that closes the file among them, finds the file written */
		uint32_t arg = cg_guest(&env24, zh);

		toolbox(0xA9C5, &arg, 1, NULL);
	}
	CHECK("the next trap writes what was purged", written == 1 && fake_data[0] == 'y');

	fixture24();
	zh = classic24_GetResource((int32_t)TYPE_TEST, 128);
	classic24_ChangedResource(zh);
	classic_SetResPurge(1);
	classic_PurgeMem((int32_t)PARTITION);
	classic_reshandles_forget(&mem.rh, cg_guest(&env24, zh));
	classic_reshandles_run_warnings(&mem);
	CHECK("a warning for a resource that is gone is dropped", written == 0 && !classic_zone_warnings_pending());

	fixture24();
	zh = classic24_GetResource((int32_t)TYPE_TEST, 128);
	classic24_ChangedResource(zh);
	classic_SetResPurge(1);
	classic_SetResPurge(0);
	classic_PurgeMem((int32_t)PARTITION);
	CHECK("no warning procedure: nothing is written", classic_get32(zh) == 0 && written == 0);
}

static void test_zone(void)
{
	struct thread t;
	int32_t total, contig;
	uint32_t h;

	fixture24();
	CHECK("MaxBlock is within the partition", classic_MaxBlock() > 0 && classic_MaxBlock() <= (int32_t)PARTITION);
	classic_PurgeSpace(&total, &contig);
	CHECK("PurgeSpace", contig > 0 && contig <= total && total <= (int32_t)PARTITION);
	t = os_trap(&env24, 0xA02C, 0, 0);  /* InitApplZone */
	CHECK("InitApplZone reports noErr", (int16_t)cg_d(&t.r, 0) == 0);
	t = os_trap(&env24, 0xA057, 0, cg_guest(&env24, mem.app_zone));  /* SetApplBase */
	CHECK("SetApplBase at the present start", (int16_t)cg_d(&t.r, 0) == 0);
	t = os_trap(&env24, 0xA057, 0, ZONE_AT + 0x1000);
	CHECK("SetApplBase elsewhere is memFullErr", (int16_t)cg_d(&t.r, 0) == -108);
	t = os_trap(&env24, 0xA566, 0, 0);  /* NewEmptyHandle ,SYS */
	h = cg_a(&t.r, 0);
	CHECK("NewEmptyHandleSys", h != 0 && classic_get32(gm(h)) == 0);
	t = os_trap(&env24, 0xA440, 64, 0);  /* ReserveMem ,SYS */
	CHECK("ReserveMemSys", (int16_t)cg_d(&t.r, 0) == 0);
	t = os_trap(&env24, 0xA122, 32, 0);  /* NewHandle */
	h = cg_a(&t.r, 0);
	t = os_trap(&env24, 0xA528, 0, classic_get32(gm(h)) & 0xFFFFFF);  /* RecoverHandle ,SYS */
	CHECK("RecoverHandleSys", cg_a(&t.r, 0) == h);
}

static void test_32bit(void)
{
	uint32_t type = TYPE_TEST;
	int16_t id = 128;
	struct thread t;

	fixture();
	mem.rh.ops = NULL;
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
	carbon_state.resources = (int)TYPE_TEST;
	thread_init(&t);
	push32(&t, 0);
	push32(&t, type);
	push16(&t, (uint16_t)id);
	thread_call(&t);
	CHECK("a glue serves RGetResource", classic_mirror_call(&mir, &env, 0xA80C, &t.r) != NULL);
	CHECK("RGetResource is the chain's GetResource", classic_get32(gm(cg_a(&t.r, 7))) == 0x50000);
	classic_SetResPurge(1);
	CHECK("SetResPurge leaves noErr", carbon_state.res_err == 0);
}

int main(void)
{
	test_resources();
	test_res_purge();
	test_zone();
	test_32bit();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
