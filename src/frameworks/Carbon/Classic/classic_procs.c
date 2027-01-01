/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Toolbox calls with procedures of a 68k program, or whose 68k form differs from Darling's function (classic_procs.h). Darling's functions call a
   procedure as a native function, so each 68k routine is given to them as a native thunk that runs it on the 68k engine with the parameters
   laid out as its Mixed Mode procInfo says (Inside Macintosh: PowerPC System Software, Mixed Mode Manager). The launcher links no framework
   (classic_late.h). */
#include <stddef.h>
#include <stdint.h>

#include "classic_be.h"
#include "classic_callable.h"
#include "classic_callback.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_procs.h"

/* a Point as Darling's functions take it by value */
struct point {
	int16_t v, h;
};

typedef void (*drag_proc)(void);
typedef int16_t (*search_proc)(void *cell_data, void *search_data, int16_t cell_len, int16_t search_len);
typedef void *(*icon_getter)(uint32_t type, void *data);
typedef int16_t (*icon_action)(uint32_t type, void **icon, void *data);

CLASSIC_LATE(long, DragGrayRgn, (void *rgn, struct point start, const void *limit, const void *slop, uint16_t axis, drag_proc action),
	(rgn, start, limit, slop, axis, action))
CLASSIC_LATE(uint8_t, LSearch, (const void *data, int16_t len, search_proc proc, void *cell, void *list), (data, len, proc, cell, list))
/* a Cell: a Point, the row first */
struct list_cell { int16_t v, h; };
CLASSIC_LATE(struct list_cell, LLastClick, (void *list), (list))
CLASSIC_LATE_VOID(SeedCFill, (const void *src, const void *dst, const void *src_rect, const void *dst_rect, int16_t h, int16_t v,
	void *match, long data), (src, dst, src_rect, dst_rect, h, v, match, data))
CLASSIC_LATE_VOID(CalcCMask, (const void *src, const void *dst, const void *src_rect, const void *dst_rect, const void *rgb, void *match,
	long data), (src, dst, src_rect, dst_rect, rgb, match, data))
CLASSIC_LATE(int16_t, PlotIconMethod, (const void *rect, int16_t align, int16_t transform, icon_getter method, void *data),
	(rect, align, transform, method, data))
CLASSIC_LATE(int16_t, ForEachIconDo, (void *suite, uint32_t selector, icon_action action, void *data), (suite, selector, action, data))
CLASSIC_LATE(int16_t, IconMethodToRgn, (void *rgn, const void *rect, int16_t align, icon_getter method, void *data),
	(rgn, rect, align, method, data))
CLASSIC_LATE(uint8_t, PtInIconMethod, (struct point pt, const void *rect, int16_t align, icon_getter method, void *data),
	(pt, rect, align, method, data))
CLASSIC_LATE(uint8_t, RectInIconMethod, (const void *test, const void *rect, int16_t align, icon_getter method, void *data),
	(test, rect, align, method, data))
CLASSIC_LATE(int16_t, MakeIconCache, (void *cache, icon_getter make, void *data), (cache, make, data))
CLASSIC_LATE(int16_t, GetIconCacheProc, (void *cache, icon_getter *proc), (cache, proc))
CLASSIC_LATE(int16_t, SetIconCacheProc, (void *cache, icon_getter proc), (cache, proc))
CLASSIC_LATE(int16_t, SetIconCacheData, (void *cache, void *data), (cache, data))
CLASSIC_LATE(int16_t, AESend, (const void *event, void *reply, int32_t mode, int16_t priority, int32_t timeout, void *idle, void *filter),
	(event, reply, mode, priority, timeout, idle, filter))
CLASSIC_LATE(int16_t, GetFrontProcess, (void *psn), (psn))
CLASSIC_LATE_VOID(TEClick, (struct point pt, uint8_t extend, void *te), (pt, extend, te))

/* The procInfos (Pascal stack; the codes of the result and of each parameter are 2 for two bytes and 3 for four) */
enum {
	DRAG_PROC_INFO = 0x0,       /* PROCEDURE actionProc */
	SEARCH_PROC_INFO = 0x2BE0,  /* FUNCTION searchProc(cellDataPtr, searchDataPtr: Ptr; cellDataLen, searchDataLen: INTEGER): INTEGER */
	GETTER_PROC_INFO = 0x3F0,   /* FUNCTION iconGetter(theType: ResType; yourDataPtr: Ptr): Handle */
	ACTION_PROC_INFO = 0xFE0    /* FUNCTION iconAction(theType: ResType; VAR theIcon: Handle; yourDataPtr: Ptr): OSErr */
};

enum { GETTER_POOL = 32 };

static const struct classic_glue_env *env;

void classic_procs_bind(const struct classic_glue_env *e)
{
	env = e;
}

/* The program's own value of a data argument that was translated as a pointer: a value below 64 KiB was moved into the block of low memory */
static uint32_t own_value(const void *host)
{
	uint32_t guest = cg_guest(env, host);

	if (env != NULL && env->lowmem != 0 && guest >= env->lowmem && guest - env->lowmem < CLASSIC_GLUE_LOWMEM_SIZE)
		guest -= env->lowmem;
	return guest;
}

static void *own_data(const void *host)
{
	return (void *)(uintptr_t)own_value(host);
}

/* The 68k routine at addr with the flag bits of a 24-bit program removed, 0 when there is no engine to run it */
static uint32_t routine(uint32_t addr)
{
	if (env == NULL || env->call68k == NULL)
		return 0;
	return env->addr_mask ? addr & env->addr_mask : addr;
}

/* Runs a routine of the program; 0 and the result when it did not run */
static uint32_t run(uint32_t proc, uint32_t info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs)
{
	const struct classic_cb_slot slot = { proc, *env };

	return classic_cb_invoke(&slot, info, args, bufs, nbufs);
}

/* ---- Window Manager ---- */

static uint32_t drag_action;  /* the action procedure of the drag that is running */

static void drag_thunk(void)
{
	static const uint32_t none[1];

	run(drag_action, DRAG_PROC_INFO, none, NULL, 0);
}

int32_t classic_DragGrayRgn(void *rgn, uint32_t start_pt, void *limit, void *slop, int16_t axis, uint32_t action)
{
	const struct point start = { (int16_t)(start_pt >> 16), (int16_t)(start_pt & 0xFFFF) };
	const uint32_t outer = drag_action;
	/* -1 is no procedure, as NIL is (a program passes either) */
	const uint32_t proc = action == 0xFFFFFFFFu ? 0 : routine(action);
	int32_t moved;

	drag_action = proc;
	moved = (int32_t)DragGrayRgn(rgn, start, limit, slop, (uint16_t)axis, proc != 0 ? drag_thunk : NULL);
	drag_action = outer;
	return moved;
}

/* DragTheRgn is DragGrayRgn with the pattern of the DragPattern global for the outline (Inside Macintosh volume I, Window Manager); Darling's
   outline is always gray */
int32_t classic_DragTheRgn(void *rgn, uint32_t start_pt, void *limit, void *slop, int16_t axis, uint32_t action)
{
	return classic_DragGrayRgn(rgn, start_pt, limit, slop, axis, action);
}

/* ---- List Manager ---- */

static uint32_t search_routine;

static int16_t search_thunk(void *cell_data, void *search_data, int16_t cell_len, int16_t search_len)
{
	const uint32_t args[4] = { cg_guest(env, cell_data), own_value(search_data), (uint32_t)(uint16_t)cell_len,
		(uint32_t)(uint16_t)search_len };

	return (int16_t)run(search_routine, SEARCH_PROC_INFO, args, NULL, 0);
}

uint8_t classic_LSearch(void *data, int16_t data_len, void *proc, void *cell, void *list)
{
	const uint32_t outer = search_routine;
	const uint32_t code = proc == NULL ? 0 : routine(own_value(proc));
	uint8_t found;

	if (proc != NULL && code == 0)
		return 0;
	search_routine = code;
	found = LSearch(data, data_len, code != 0 ? search_thunk : NULL, cell, list);
	search_routine = outer;
	return found;
}

/* LLastClick returns the Cell (Inside Macintosh: More Macintosh Toolbox, List Manager); the 68k caller takes it as a long, v in the high word */
int32_t classic_LLastClick(void *list)
{
	const struct list_cell cell = LLastClick(list);

	return (int32_t)((uint32_t)(uint16_t)cell.v << 16 | (uint16_t)cell.h);
}

/* ---- TextEdit ---- */

/* The click-loop routine of an edit record is a routine of assembly-language convention: no parameters, the result in D0 (1 to go on, 0 to end
   TEClick), D2 preserved (Inside Macintosh: Text, TextEdit, "Customizing Automatic Scrolling"). The program may store it in the clikLoop field
   directly, so it is taken from the record at each TEClick. */
enum {
	CLICK_LOOP_PROC_INFO = 0x12,  /* Mixed Mode: kRegisterBased, a one byte result in D0 */
	TEREC_CLICK_LOOP = 42         /* the offset of clikLoop in the 68k edit record */
};

/* What Darling's TEClick calls for a 68k click loop, with the edit record */
static uint8_t click_loop_thunk(void *te)
{
	static const uint32_t none[1];
	const uint32_t proc = routine(classic_get32((const uint8_t *)te + TEREC_CLICK_LOOP));

	return proc != 0 ? (uint8_t)run(proc, CLICK_LOOP_PROC_INFO, none, NULL, 0) : 1;
}

void classic_TEClick(uint32_t pt, uint8_t extend, void *te)
{
	const struct point point = { (int16_t)(pt >> 16), (int16_t)(pt & 0xFFFF) };

	if (te != NULL) {
		/* the record itself, not a copy: TEClick reads the field as the address of a routine and asks classic_callable for the native one */
		const uint32_t proc = classic_get32((const uint8_t *)*(void **)te + TEREC_CLICK_LOOP);

		if (proc != 0 && routine(proc) != 0)
			classic_callable_register_or_end(proc, (void *)click_loop_thunk);
	}
	TEClick(point, extend, te);
}

/* ---- QuickDraw ---- */

/* Darling's SeedCFill and CalcCMask do not call a match procedure, so the program's is not handed to them */
void classic_SeedCFill(void *src_bits, void *dst_bits, void *src_rect, void *dst_rect, int16_t seed_h, int16_t seed_v, uint32_t match_proc,
	int32_t match_data)
{
	(void)match_proc;
	SeedCFill(src_bits, dst_bits, src_rect, dst_rect, seed_h, seed_v, NULL, match_data);
}

void classic_CalcCMask(void *src_bits, void *dst_bits, void *src_rect, void *dst_rect, void *seed_rgb, uint32_t match_proc, int32_t match_data)
{
	(void)match_proc;
	CalcCMask(src_bits, dst_bits, src_rect, dst_rect, seed_rgb, NULL, match_data);
}

/* ---- Icon Utilities ---- */

static struct classic_cb_slot getter_slots[GETTER_POOL];
static unsigned getter_cursor;

/* A getter stays with its icon cache, so each routine has a thunk of its own */
static void *call_getter(unsigned n, uint32_t type, void *data)
{
	const uint32_t args[2] = { type, (uint32_t)(uintptr_t)data };
	const uint32_t handle = classic_cb_invoke(&getter_slots[n], GETTER_PROC_INFO, args, NULL, 0);

	return handle == 0 ? NULL : cg_host(&getter_slots[n].env, handle);
}

#define GETTER(n) \
	static void *getter_##n(uint32_t type, void *data) \
	{ \
		return call_getter(n, type, data); \
	}
#define GETTERS(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19) X(20) \
	X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) X(30) X(31)
GETTERS(GETTER)
#define GETTER_ENTRY(n) (void *)getter_##n,
static void *const getter_thunks[GETTER_POOL] = { GETTERS(GETTER_ENTRY) };

static icon_getter getter_of(uint32_t proc)
{
	if (env == NULL || proc == 0 || proc == 0xFFFFFFFFu)
		return NULL;
	return (icon_getter)classic_cb_bind(getter_slots, getter_thunks, GETTER_POOL, &getter_cursor, env, proc);
}

int16_t classic_PlotIconMethod(void *rect, int16_t align, int16_t transform, uint32_t method, void *data)
{
	return PlotIconMethod(rect, align, transform, getter_of(method), own_data(data));
}

int16_t classic_IconMethodToRgn(void *rgn, void *rect, int16_t align, uint32_t method, void *data)
{
	return IconMethodToRgn(rgn, rect, align, getter_of(method), own_data(data));
}

uint8_t classic_PtInIconMethod(uint32_t test_pt, void *rect, int16_t align, uint32_t method, void *data)
{
	const struct point pt = { (int16_t)(test_pt >> 16), (int16_t)(test_pt & 0xFFFF) };

	return PtInIconMethod(pt, rect, align, getter_of(method), own_data(data));
}

uint8_t classic_RectInIconMethod(void *test_rect, void *rect, int16_t align, uint32_t method, void *data)
{
	return RectInIconMethod(test_rect, rect, align, getter_of(method), own_data(data));
}

int16_t classic_MakeIconCache(void *cache, uint32_t make_icon, void *data)
{
	return MakeIconCache(cache, getter_of(make_icon), own_data(data));
}

int16_t classic_SetIconCacheProc(void *cache, uint32_t proc)
{
	return SetIconCacheProc(cache, getter_of(proc));
}

int16_t classic_SetIconCacheData(void *cache, void *data)
{
	return SetIconCacheData(cache, own_data(data));
}

int16_t classic_GetIconCacheProc(void *cache, void *proc)
{
	icon_getter native = NULL;
	const int16_t err = GetIconCacheProc(cache, proc != NULL ? &native : NULL);

	if (err == 0 && proc != NULL)
		classic_put32(proc, classic_cb_unbind(getter_slots, getter_thunks, GETTER_POOL, env, (void *)native));
	return err;
}

static uint32_t action_routine;

static int16_t action_thunk(uint32_t type, void **icon, void *data)
{
	uint8_t handle[4];
	uint32_t args[3] = { type, 0, (uint32_t)(uintptr_t)data };
	const struct classic_cb_buf buf = { 1, handle, sizeof handle, 0 };  /* VAR theIcon: a copy the 68k can reach */
	uint32_t after;
	int16_t err;

	classic_put32(handle, cg_guest(env, *icon));
	err = (int16_t)run(action_routine, ACTION_PROC_INFO, args, &buf, 1);
	after = classic_get32(handle);
	*icon = after == 0 ? NULL : cg_host(env, after);
	return err;
}

int16_t classic_ForEachIconDo(void *suite, uint32_t selector, uint32_t action, void *data)
{
	const uint32_t outer = action_routine;
	const uint32_t code = routine(action);
	int16_t err;

	action_routine = code;
	err = ForEachIconDo(suite, selector, code != 0 ? action_thunk : NULL, own_data(data));
	action_routine = outer;
	return err;
}

/* ---- Apple Event Manager, Process Manager ---- */

/* Darling's AESend calls neither an idle nor a filter procedure, so the program's are not handed to it */
int16_t classic_AESend(void *event, void *reply, int32_t send_mode, int16_t priority, int32_t timeout, uint32_t idle_proc, uint32_t filter_proc)
{
	(void)idle_proc;
	(void)filter_proc;
	return AESend(event, reply, send_mode, priority, timeout, NULL, NULL);
}

/* The 68k call has a second argument, which callers pass as -1 and which is not used */
int16_t classic_GetFrontProcess(void *psn, int32_t unused)
{
	(void)unused;
	return GetFrontProcess(psn);
}
