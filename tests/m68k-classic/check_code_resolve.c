/* SPDX-License-Identifier: GPL-3.0-only */
/* The code of a definition procedure ('WDEF', 'CDEF', 'LDEF' resources of the program), from its resource to the address that 68k code is run at:
   classic_windows.c, classic_controls.c and classic_lists.c on the real zone heap (toolbox_mocks.h) and mocks of Darling's Resource and
   Window Managers. Over a base the code is the copy in the program's zone, locked; at base 0 (the 32-bit process) Darling's own handle, whose
   master pointer is the address. A handle of Darling's, read as a 4-byte master pointer in a 64-bit host, would be half of a host address. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_controls.h"
#include "classic_glue.h"
#include "classic_lists.h"
#include "classic_mem.h"
#include "classic_reshandle.h"
#include "classic_test.h"
#include "classic_windows.h"
#include "events_mock.h"
#include "toolbox_mocks.h"

#define TYPE(a, b, c, d) CLASSIC_FOURCC(a, b, c, d)

static void *wdef_resolver, *cdef_loader, *ldef_resolver, *cdef_thunk, *proc_ldef;
static unsigned unresolved;

static void mock_SetClassicWindowDefinitions(void *r) { wdef_resolver = r; }
static void mock_SetWindowListObserver(void *o) { (void)o; }
static void mock_SetClassicControlDefinitions(void *l) { cdef_loader = l; }
static void mock_SetClassicResourceLoader(void *l) { (void)l; }
static void mock_SetClassicListDefinitions(void *l) { ldef_resolver = l; }
static int32_t mock_RegisterControlDefinition(int16_t id, const void *spec, void *conversion)
{
	(void)id;
	(void)conversion;
	cdef_thunk = ((const struct { uint32_t def_type; void *proc; } *)spec)->proc;
	return 0;
}
static void unresolved_import(void) { unresolved++; }

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
		{ "_HISetClassicWindowDefinitions", (void (*)(void))mock_SetClassicWindowDefinitions },
		{ "_HISetWindowListObserver", (void (*)(void))mock_SetWindowListObserver },
		{ "_HISetClassicControlDefinitions", (void (*)(void))mock_SetClassicControlDefinitions },
		{ "_HISetClassicResourceLoader", (void (*)(void))mock_SetClassicResourceLoader },
		{ "_HISetClassicListDefinitions", (void (*)(void))mock_SetClassicListDefinitions },
		{ "RegisterControlDefinition", (void (*)(void))mock_RegisterControlDefinition } };
	void (*f)(void) = tb_import(name);
	size_t i;

	for (i = 0; f == NULL && i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			f = t[i].f;
	return f != NULL ? f : unresolved_import;
}

void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

/* the routine of the program that a definition function runs: where 68k code would be started, and the arguments it was given */
static uint32_t ran_at, ran_args[7], ran_list;
static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx;
	(void)proc_info;
	(void)bufs;
	(void)nbufs;
	ran_at = proc;
	memcpy(ran_args, args, sizeof ran_args);
	*result = 0;
	return NULL;
}

/* What the code address of a resource must be, read now: over a base or with a mask the zone's copy that classic24_GetResource gives, else the
   block of Darling's handle. *zh is the zone handle, NULL for Darling's. */
static uint32_t expected_code(uint32_t type, int16_t id, uint8_t **zh)
{
	*zh = NULL;
	if (tb.env.base == NULL && !tb.addr24)
		return tb_guest(tb_resource_bytes(type, id));
	*zh = classic24_GetResource((int32_t)type, id);
	return *zh != NULL ? classic_get32(*zh) & (tb.env.addr_mask ? tb.env.addr_mask : 0xFFFFFFFFu) : 0;
}

/* before: the code address of the resource before the Memory Manager made room; after the run it is the same, and where 68k code was started */
static void check_kind(const char *what, uint32_t type, int16_t id, uint32_t before, uint8_t *zh, uint32_t seen)
{
	char label[160];
	const uint32_t lo = tb.at + TB_ZONE, hi = lo + TB_ZONE_SIZE;
	const uint32_t mask = tb.env.addr_mask ? tb.env.addr_mask : 0xFFFFFFFFu;

	snprintf(label, sizeof label, "%s: 68k code is run at the address of the resource's bytes", what);
	CHECK(label, seen != 0 && seen == before);
	if (zh != NULL) {
		snprintf(label, sizeof label, "%s: that address is in the program's zone, whatever the host's own pointer is", what);
		CHECK(label, seen >= lo && seen < hi);
		snprintf(label, sizeof label, "%s: the copy is locked, so it is still there after the Memory Manager made room", what);
		CHECK(label, (classic_zone_get_state(tb.heap.zone, tb_guest(zh)) & CLASSIC_FLAG_LOCKED) != 0 && (classic_get32(zh) & mask) == before);
		snprintf(label, sizeof label, "%s: the copy holds the resource's bytes", what);
		CHECK(label, memcmp(tb_host(seen), tb_resource_bytes(type, id), 4) == 0);
		if (tb.addr24) {
			snprintf(label, sizeof label, "%s: with 24-bit addressing the master pointer has flags in its top byte, which are not in the address", what);
			CHECK(label, (classic_get32(zh) & ~mask) != 0);
		}
	} else {
		snprintf(label, sizeof label, "%s: Darling's handle was locked", what);
		CHECK(label, tb_resource_locked(type, id));
		snprintf(label, sizeof label, "%s: the bytes are those of the resource", what);
		CHECK(label, memcmp(tb_host(seen), tb_resource_bytes(type, id), 8) == 0);
	}
}

static int run(void)
{
	static const uint8_t wdef_code[8] = { 0x4E, 0x56, 0x00, 0x00, 0x4E, 0x5E, 0x4E, 0x75 };
	static const uint8_t cdef_code[8] = { 0x4E, 0x56, 0x11, 0x11, 0x4E, 0x5E, 0x4E, 0x75 };
	static const uint8_t ldef_code[8] = { 0x4E, 0x56, 0x22, 0x22, 0x4E, 0x5E, 0x4E, 0x75 };
	struct classic_glue_env e;
	uint8_t *zh, *record = NULL;
	void *proc = NULL;
	uint32_t cls, attributes, before, copies;
	int refused, ok;

	if ((refused = tb_open()) != 0)
		return refused;
	if (tb.addr24)
		classic_zone_publish(tb.heap.zone);  /* 68k code is running: the master pointers of the zone carry flags */
	tb_add_resource(TYPE('W', 'D', 'E', 'F'), 2, wdef_code, sizeof wdef_code);
	tb_add_resource(TYPE('C', 'D', 'E', 'F'), 3, cdef_code, sizeof cdef_code);
	tb_add_resource(TYPE('L', 'D', 'E', 'F'), 4, ldef_code, sizeof ldef_code);
	/* where a guest address reaches a block (classic_run.c gives a PowerPC routine the address of a block): not for one on the host's stack or heap */
	CHECK("cg_reaches: a block in guest memory", cg_reaches(&tb.env, tb.mem + TB_SCRATCH, 8));
	CHECK("cg_reaches: a block of size 0 in guest memory", cg_reaches(&tb.env, tb.mem + TB_SCRATCH, 0));
	if (sizeof(void *) == 8) {  /* also at base 0: a host pointer above 4 GiB has no guest address */
		const uintptr_t base = (uintptr_t)tb.env.base;

		CHECK("cg_reaches: a block 4 GiB above the base is not reached", !cg_reaches(&tb.env, (const void *)(base + 0x100000000ull), 8));
		if (base != 0)
			CHECK("cg_reaches: a block below the window is not reached", !cg_reaches(&tb.env, (const void *)(base - 16), 8));
		CHECK("cg_reaches: a block that ends past 4 GiB is not reached", !cg_reaches(&tb.env, (const void *)(base + 0xFFFFFFF8ull), 16));
		CHECK("cg_reaches: the last 8 bytes below 4 GiB are", cg_reaches(&tb.env, (const void *)(base + 0xFFFFFFF8ull), 8));
	}
	e = tb.env;
	e.call68k = mock_call68k;
	classic_windows_bind(&e, tb.mem + TB_LOWMEM);
	classic_controls_bind(&e);
	classic_lists_bind(&e);
	CHECK("the three resolvers are given to Darling", wdef_resolver != NULL && cdef_loader != NULL && ldef_resolver != NULL);
	record = tb_scratch(64);  /* the window, the control and the list that Darling gives a definition function: records in guest memory */

	/* WDEF: the window definition ID is the resource ID times 16 */
	ok = ((uint8_t (*)(int16_t, void **, uint32_t *, uint32_t *))wdef_resolver)(2 << 4, &proc, &cls, &attributes);
	CHECK("a 'WDEF' of the program resolves", ok == 1 && proc != NULL);
	before = expected_code(TYPE('W', 'D', 'E', 'F'), 2, &zh);
	ok = ((uint8_t (*)(int16_t))cdef_loader)(3);
	CHECK("a 'CDEF' of the program is registered", ok == 1 && cdef_thunk != NULL);
	proc_ldef = ((void *(*)(int16_t))ldef_resolver)(4);
	CHECK(tb.addr24 ? "an 'LDEF' is not served with 24-bit addressing" : "an 'LDEF' of the program resolves", (proc_ldef == NULL) == (tb.addr24 != 0));
	if (tb.addr24)
		classic_zone_publish(tb.heap.zone);  /* the launch publishes the master pointers with their flags before 68k code runs */
	/* the program asks for the same definitions again: with 24-bit addressing the master pointers now carry their flags, and the code is the same one */
	{
		void *again = NULL;

		ok = ((uint8_t (*)(int16_t, void **, uint32_t *, uint32_t *))wdef_resolver)(2 << 4, &again, &cls, &attributes);
		CHECK("the same 'WDEF' asked again is the same function", ok == 1 && again == proc);
		ok = ((uint8_t (*)(int16_t))cdef_loader)(3);
		CHECK("the same 'CDEF' asked again is registered again", ok == 1);
		if (!tb.addr24)
			CHECK("the same 'LDEF' asked again is the same function", ((void *(*)(int16_t))ldef_resolver)(4) == proc_ldef);
	}
	tb_churn();  /* the Memory Manager needs room: what is purgeable and not locked goes */
	ran_at = 0;
	if (proc != NULL)
		((int32_t (*)(int16_t, void *, int16_t, int32_t))proc)(0, record, 0, 0);
	check_kind("WDEF", TYPE('W', 'D', 'E', 'F'), 2, before, zh, ran_at);
	CHECK("WDEF: the window is given as its guest address", ran_args[1] == tb_guest(record));

	/* CDEF: the loader registers a function with the Control Manager, and the function runs the code */
	before = expected_code(TYPE('C', 'D', 'E', 'F'), 3, &zh);
	ran_at = 0;
	if (cdef_thunk != NULL)
		((int32_t (*)(int16_t, void *, int16_t, int32_t))cdef_thunk)(0, record, 0, 0);
	check_kind("CDEF", TYPE('C', 'D', 'E', 'F'), 3, before, zh, ran_at);
	CHECK("CDEF: the control is given as its guest address", ran_args[1] == tb_guest(record));

	/* LDEF */
	if (!tb.addr24) {
		before = expected_code(TYPE('L', 'D', 'E', 'F'), 4, &zh);
		ran_at = 0;
		if (proc_ldef != NULL) {
			void *list = classic_NewHandle(64);  /* _RecordNewMMHandle: a handle of the program's zone, when the records are in it */

			ran_list = tb_guest(list);
			((void (*)(int16_t, uint8_t, void *, uint32_t, int16_t, int16_t, void *))proc_ldef)(0, 0, tb_scratch(8), 0, 0, 0, list);
		}
		check_kind("LDEF", TYPE('L', 'D', 'E', 'F'), 4, before, zh, ran_at);
		CHECK("LDEF: the list, a handle of the zone, is given as its guest address", ran_args[6] == ran_list && ran_list != 0);
	}

	/* the same resource asked again gives the same code: one copy per resource */
	copies = tb.env.base != NULL || tb.addr24 ? (uint32_t)tb.heap.rh.count : 0;
	ok = ((uint8_t (*)(int16_t, void **, uint32_t *, uint32_t *))wdef_resolver)(2 << 4, &proc, &cls, &attributes);
	CHECK("asking for a resource again makes no second copy", ok == 1 && (tb.env.base == NULL && !tb.addr24 ? 1 : tb.heap.rh.count == copies));
	if (tb.env.base == NULL && !tb.addr24)
		CHECK("at base 0 Darling's handle is used", tb.carbon_gets >= 3 && tb.hlocks >= 3);
	else
		CHECK("over a base or with a mask Darling's own handle is not asked for", tb.carbon_gets == 0);
	CHECK("no import was left unresolved", unresolved == 0);
	tb_close();
	return failures != 0;
}

/* the same checks in a process each: 32-bit addressing (over a base, or at base 0 where a low address is free), then 24-bit addressing */
int main(void)
{
	int mode;

	for (mode = 0; mode < 2; mode++) {
		pid_t pid;
		int status = 0;

		fflush(stdout);
		if ((pid = fork()) == 0) {
			tb.addr24 = mode;
			tb.host_handles = 1;  /* Darling's handles of data are the host's size, a 64-bit host also at base 0 */
			mode = run();
			fflush(stdout);
			_exit(mode);
		}
		waitpid(pid, &status, 0);
		CHECK(mode ? "24-bit addressing: all checks pass" : "32-bit addressing: all checks pass", WIFEXITED(status) && WEXITSTATUS(status) == 0);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
