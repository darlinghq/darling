/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Toolbox calls with 68k procedures (classic_procs.c) over mocks of Darling's functions and of the engine: each mock calls the procedure it is
   given the way Darling's function does, and the engine records which 68k routine ran with which parameters. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include "classic_be.h"
#include "classic_callable.h"
#include "classic_glue.h"
#include "classic_procs.h"

static int checks, failures;
#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

/* guest address = offset into this block */
static uint8_t *mem;
enum { MEM_SIZE = 0x40000, LOWMEM = 0x30000, CELL = 0x20000, SEARCH = 0x20100, OUT = 0x20200, HANDLE = 0x20300 };

static struct { uint32_t proc, info, args[4]; unsigned calls; } last;
static uint32_t answer;

static const char *engine(void *ctx, uint32_t proc, uint32_t info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	(void)ctx;
	last.proc = proc;
	last.info = info;
	memcpy(last.args, args, sizeof last.args);
	last.calls++;
	/* an icon action puts a handle of its own into the VAR argument */
	if (nbufs == 1 && bufs[0].arg == 1)
		classic_put32(bufs[0].host, HANDLE);
	*result = answer;
	return NULL;
}

/* No window is in storage of the application's here */
unsigned classic_alias_count;
void *classic_alias_storage(const void *window) { (void)window; return NULL; }
void *classic_alias_window(const void *storage) { (void)storage; return NULL; }

/* ---- Darling ---- */

struct point { int16_t v, h; };
static struct point drag_start;
static void *got_data;
static void *(*cache_getter)(uint32_t, void *);
static void *icon_seen;

static long mock_DragGrayRgn(void *rgn, struct point start, const void *limit, const void *slop, uint16_t axis, void (*action)(void))
{
	(void)rgn; (void)limit; (void)slop; (void)axis;
	drag_start = start;
	if (action)
		action();
	return 0x00020003;
}

static uint8_t mock_LSearch(const void *data, int16_t len, int16_t (*proc)(void *, void *, int16_t, int16_t), void *cell, void *list)
{
	(void)cell; (void)list;
	return proc != NULL && proc(mem + CELL, (void *)data, 5, len) == 0;
}

/* TextEdit: what Darling's TEClick does with the record's click loop, through the Mixed Mode hook the launcher installs */
static uint8_t (*native_click_loop)(void *);
static uint8_t click_loop_result;
static void *(*hook_callable)(void *, void *);

struct callable_hook { void *ctx; void *(*callable)(void *, void *); };

static void mock__MixedModeSetCallableHook(const struct callable_hook *hook)
{
	hook_callable = hook->callable;
}

static void mock_TEClick(struct point pt, uint8_t extend, void *te)
{
	const uint8_t *rec = *(uint8_t **)te;
	const uint32_t proc = classic_get32(rec + 42);

	drag_start = pt;
	(void)extend;
	if (proc != 0) {
		native_click_loop = (uint8_t (*)(void *))hook_callable(NULL, (void *)(uintptr_t)proc);
		click_loop_result = native_click_loop((void *)rec);
	}
}

struct list_cell { int16_t v, h; };

static struct list_cell mock_LLastClick(void *list)
{
	const struct list_cell cell = { 3, -1 };

	(void)list;
	return cell;
}

static int16_t mock_MakeIconCache(void *cache, void *(*getter)(uint32_t, void *), void *data)
{
	(void)cache;
	cache_getter = getter;
	got_data = data;
	return 0;
}

static int16_t mock_GetIconCacheProc(void *cache, void *(**proc)(uint32_t, void *))
{
	(void)cache;
	*proc = cache_getter;
	return 0;
}

static int16_t mock_ForEachIconDo(void *suite, uint32_t selector, int16_t (*action)(uint32_t, void **, void *), void *data)
{
	void *icon = NULL;
	int16_t err;

	(void)suite; (void)selector;
	err = action(0x49434E23u, &icon, data);
	icon_seen = icon;
	return err;
}

static void unresolved(void)
{
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
#define E(n) { #n, (void (*)(void))mock_##n }
		E(_MixedModeSetCallableHook), E(DragGrayRgn), E(TEClick), E(LSearch), E(LLastClick), E(MakeIconCache), E(GetIconCacheProc), E(ForEachIconDo) };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			return t[i].f;
	return unresolved;
}

int main(void)
{
	static struct classic_glue_env env;
	void *h;

	mem = mmap(NULL, MEM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mem == MAP_FAILED)
		return 1;
	env.base = mem;
	env.lowmem = LOWMEM;
	env.call68k = engine;
	classic_callable_install();
	classic_callable_begin(&env);
	classic_procs_bind(&env);

	CHECK("drag result", classic_DragGrayRgn(NULL, 0x0010FFFEu, NULL, NULL, 0, 0x3000) == 0x00020003);
	CHECK("drag start point", drag_start.v == 16 && drag_start.h == -2);
	CHECK("drag action ran", last.calls == 1 && last.proc == 0x3000 && last.info == 0);
	classic_DragTheRgn(NULL, 0, NULL, NULL, 0, 0);
	classic_DragGrayRgn(NULL, 0, NULL, NULL, 0, 0xFFFFFFFFu);
	CHECK("no drag action for NIL and -1", last.calls == 1);

	{
		static uint8_t record[80];
		static uint8_t *te = record;
		const unsigned before = last.calls;

		classic_put32(record + 42, 0x7000);
		answer = 0;
		classic_TEClick(0x0004000Au, 0, &te);
		CHECK("click point", drag_start.v == 4 && drag_start.h == 10);
		CHECK("click loop runs the program's routine", last.calls == before + 1 && last.proc == 0x7000);
		CHECK("click loop is register based with a byte result in D0", last.info == 0x12);
		CHECK("click loop FALSE ends TEClick", click_loop_result == 0);
		answer = 1;
		classic_TEClick(0, 0, &te);
		CHECK("click loop TRUE goes on", click_loop_result == 1);
		classic_put32(record + 42, 0);
		classic_TEClick(0, 0, &te);
		CHECK("no click loop for NIL", last.calls == before + 2);
	}

	answer = 0;
	CHECK("search found", classic_LSearch(mem + SEARCH, 7, mem + 0x4000, NULL, NULL) == 1);
	CHECK("search routine", last.proc == 0x4000 && last.info == 0x2BE0);
	CHECK("search arguments", last.args[0] == CELL && last.args[1] == SEARCH && last.args[2] == 5 && last.args[3] == 7);
	answer = 1;
	CHECK("search not found", classic_LSearch(mem + SEARCH, 7, mem + 0x4000, NULL, NULL) == 0);

	CHECK("last click is the cell", classic_LLastClick(NULL) == 0x0003FFFF);

	/* the data of a getter is the program's own value, a small one included (the glue moved it into low memory) */
	CHECK("make cache", classic_MakeIconCache(NULL, 0x5000, mem + LOWMEM + 128) == 0);
	CHECK("cache data", (uintptr_t)got_data == 128);
	answer = HANDLE;
	h = cache_getter(0x49434E23u, got_data);
	CHECK("getter routine", last.proc == 0x5000 && last.info == 0x3F0 && last.args[0] == 0x49434E23u && last.args[1] == 128);
	CHECK("getter handle", h == mem + HANDLE);
	CHECK("get cache proc", classic_GetIconCacheProc(NULL, mem + OUT) == 0 && classic_get32(mem + OUT) == 0x5000);

	answer = 0;
	CHECK("for each icon", classic_ForEachIconDo(NULL, 1, 0x6000, NULL) == 0);
	CHECK("icon action", last.proc == 0x6000 && last.info == 0xFE0);
	CHECK("icon the action set", icon_seen == mem + HANDLE);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
