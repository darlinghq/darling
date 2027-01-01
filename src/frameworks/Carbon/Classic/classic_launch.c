/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_launch.h"
#include "classic_files.h"
#include "classic_driver.h"
#include "classic_vbl.h"
#include "classic_sound.h"
#include "classic_toolbox.h"

#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../LaunchCFMApp/cfm_initblock.h"
#include "../LaunchCFMApp/cfm_resfork.h"
#include "classic_cfm68k.h"
#include "classic_be.h"
#include "classic_cfm68k_load.h"
#include "classic_gestalt.h"
#include "classic_internal.h"
#include "classic_mouse.h"
#include "classic_screen.h"
#ifdef CLASSIC_RUN_LOOP
#include "classic_run.h"
#include "classic_init.h"
#include "classic_menus.h"
#include "classic_print.h"
#include "classic_scrap.h"
#include "classic_qd_carbon.h"
#include "classic_windows.h"
#include "classic_lists.h"
#include "classic_procs.h"
#include "classic_controls.h"
#include "classic_callable.h"
#endif

#define NAME_MAX_BYTES 31  /* CurApName is a Str31 */

struct launch_io {
	const struct cfm_host *host;
	FILE *err;
	const char *path;
};

/* Snapshot of CarbonCore's current resource file and ResError taken before cfm_resfork_open, so CLASSIC_LAUNCH_NOT_CLASSIC
   and early errors close any fork opened here and leave CurResFile and ResErr untouched. */
struct res_guard {
	int16_t (*cur)(void);
	int16_t (*err)(void);
	void (*set_err)(int16_t);
	void (*use)(int16_t);
	void (*close)(int16_t);
	int16_t prev_ref, prev_err;
};

#ifdef CLASSIC_RUN_LOOP
static void bind_scrap(const struct cfm_host *host, uint8_t *lowmem)
{
	classic_scrap_bind(lowmem);
	if (host->find_routine) {
		/* Start the display's clipboard bridge before the first scrap lookup. */
		uint32_t (*main_display)(void) = (uint32_t (*)(void))host->find_routine(host->ctx, "CGMainDisplayID");
		void (*set_refresh)(void (*)(int)) =
			(void (*)(void (*)(int)))host->find_routine(host->ctx, "_HIClassicSetScrapRefresh");

		if (main_display)
			main_display();
		if (set_refresh)
			set_refresh(classic_scrap_refresh);
	}
}
#endif

/* 24-bit addressing: the 1-bit screen (qd.screenBits.baseAddr, a direct write to it) is a block of the display's own mapping above
   16 MiB, which the program cannot address, so the block goes in a region below 16 MiB that CoreGraphics is asked to use instead
   (_CGSDisplaySetFramebufferMemory). The region is the size of the 1-bit block: Inside Macintosh gives the rows a whole number of
   16-bit words. Nothing happens where the routines are not there (the host tests) or the display has no size. */
/* The size of the 1-bit block of the main display (rows of whole 16-bit words), or 0 where the routines are not there or the display
   has no size. */
static uint64_t display_block_length(const struct cfm_host *host, uint32_t *display_out, int depth)
{
	typedef uint32_t (*display_fn)(void);
	typedef size_t (*size_fn)(uint32_t);
	display_fn main_display;
	size_fn wide, high;
	uint32_t display;

	if (!host->find_routine)
		return 0;
	main_display = (display_fn)host->find_routine(host->ctx, "CGMainDisplayID");
	wide = (size_fn)host->find_routine(host->ctx, "CGDisplayPixelsWide");
	high = (size_fn)host->find_routine(host->ctx, "CGDisplayPixelsHigh");
	if (!main_display || !wide || !high)
		return 0;
	display = main_display();
	if (display_out)
		*display_out = display;
	/* the rows of the depth (CoreGraphics' framebuffer: below 8 bits a row is a number of 16-bit words) */
	if (depth < 8)
		return (uint64_t)(((uint64_t)wide(display) * (unsigned)depth + 15) / 16 * 2) * high(display);
	return (uint64_t)wide(display) * (unsigned)(depth / 8) * high(display);
}

static void place_screen_block(const struct classic_host *ch, const struct cfm_host *host, int depth)
{
	typedef int32_t (*set_fn)(uint32_t, void *, size_t);
	set_fn place;
	struct classic_region screen;
	struct classic_error e = { 0 };
	uint32_t display = 0;
	uint64_t length;

	if (!host->find_routine)
		return;
	place = (set_fn)host->find_routine(host->ctx, "_CGSDisplaySetFramebufferMemory");
	length = display_block_length(host, &display, depth);
	if (!place || length == 0 || length > UINT32_MAX || classic_map(ch, 1ull << 24, (uint32_t)length, &screen, &e))
		return;
	place(display, screen.host, screen.length);
}

static int records_map(void *ctx, uint32_t length, uint8_t **memory, uint32_t *address)
{
	const struct cfm_host *host = ctx;

	return host->map(host->ctx, length, memory, address);
}

/* The record heap's regions are full (classic_mem_record_source): one more, where the program can address it */
static int more_records(void *ctx, uint32_t length, uint32_t *address, uint32_t *got)
{
	struct classic_launch *l = ctx;
	struct classic_host ch = { (void *)l->records_host, records_map, NULL, NULL };
	struct classic_region region;
	struct classic_error e = { 0 };

	if (classic_map(&ch, l->records_limit, length, &region, &e))
		return 0;
	*address = region.address;
	*got = region.length;
	return 1;
}

/* The room of the record heap's pointer blocks, below 16 MiB like the zone: the pixels of the window ports (a window's port is the
   display's memory, as large as the display or as the window), the windows and the ports. These are the system's memory and must not use
   up the application's partition (a window that fills a large display does that at once, and the program then finds no room to load its
   next code segment). The room is a few displays of 1 bit, and at least 1 MiB, and the heap gets more when it is full (more_records);
   when that much address space is not left, the records take their room from the zone. */
static void place_record_region(const struct classic_host *ch, struct classic_launch *l, const struct cfm_host *host, uint64_t limit,
	int depth)
{
	struct classic_region region;
	struct classic_error e = { 0 };
	uint64_t block = display_block_length(host, NULL, depth), want = CLASSIC_RECORD_REGION_MIN + CLASSIC_RECORD_REGION_DISPLAYS * block;

	if (want > UINT32_MAX || classic_map(ch, limit, (uint32_t)want, &region, &e)) {
		if (want <= CLASSIC_RECORD_REGION_MIN || classic_map(ch, limit, CLASSIC_RECORD_REGION_MIN, &region, &e))
			return;
	}
	if (classic_mem_record_region(&l->mem, region.address, region.length)) {
		l->records_host = host;
		l->records_limit = limit;
		classic_mem_record_source(&l->mem, more_records, l);
	}
}

static void res_guard_save(struct res_guard *g, const struct cfm_host *host)
{
	memset(g, 0, sizeof *g);
	g->prev_ref = -1;
	if (!host->find_routine)
		return;
	g->cur = (int16_t (*)(void))host->find_routine(host->ctx, "CurResFile");
	g->err = (int16_t (*)(void))host->find_routine(host->ctx, "ResError");
	g->set_err = (void (*)(int16_t))host->find_routine(host->ctx, "LMSetResErr");
	g->use = (void (*)(int16_t))host->find_routine(host->ctx, "UseResFile");
	g->close = (void (*)(int16_t))host->find_routine(host->ctx, "CloseResFile");
	if (g->cur)
		g->prev_ref = g->cur();
	if (g->err)
		g->prev_err = g->err();
}

static void res_guard_restore(const struct res_guard *g, int close_opened)
{
	int16_t now = g->cur ? g->cur() : -1;

	if (close_opened && g->close && now != -1 && now != g->prev_ref)
		g->close(now);
	if (g->use && g->cur && g->cur() != g->prev_ref)
		g->use(g->prev_ref);
	if (g->set_err)
		g->set_err(g->prev_err);
}

static int io_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct launch_io *io = ctx;

	return io->host->map(io->host->ctx, length, host, address);
}

static void io_low(void *ctx)
{
	struct launch_io *io = ctx;

	if (io->host->place_low)
		io->host->place_low(io->host->ctx);
}

static void io_warn(void *ctx, const char *message)
{
	struct launch_io *io = ctx;

	fprintf(io->err, "LaunchCFMApp: %s: warning: %s\n", io->path, message);
}

static int fail(struct launch_io *io, const char *what)
{
	fprintf(io->err, "LaunchCFMApp: %s: %s\n", io->path, what);
	return CLASSIC_EXIT_FAILURE;
}

static int res_get(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length)
{
	return classic_carbon_host_get_resource(ctx, type, id, data, length);
}

struct desk_res {
	struct classic_carbon_host *carbon;
	uint8_t code0[24];
};

/* A desk accessory has no application jump table. The image still supplies its Toolbox world and the engine
   used for DRVR entry points, so give the image builder one inert, never-entered jump-table entry. */
static int desk_res_get(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length)
{
	struct desk_res *desk = ctx;

	if (type == CLASSIC_RES_CODE && id == 0) {
		*data = desk->code0;
		*length = sizeof desk->code0;
		return 1;
	}
	return classic_carbon_host_get_resource(desk->carbon, type, id, data, length);
}

static uint8_t *seg_at(void *ctx, uint32_t address, uint32_t length)
{
	struct classic_launch *l = ctx;

	return classic_image_at(&l->img, address, length);
}

/* The heap of a 32-bit program may be Carbon's own memory, which only the host's page tables tell from nothing; a 24-bit program's memory is
   all in the image and its zone */
static int seg_runs(void *ctx, uint32_t address, uint32_t length)
{
	struct classic_launch *l = ctx;
	uintptr_t start;

	if (classic_image_at(&l->img, address, length) != NULL || (l->mem.zone != NULL && classic_zone_owns(l->mem.zone, address)))
		return 1;
	if (l->img.addr24 || address < CLASSIC_LOWMEM_SIZE)
		return 0;
	start = address & ~((uintptr_t)sysconf(_SC_PAGESIZE) - 1);
	return msync((void *)start, address - start + length, MS_ASYNC) == 0;
}

/* A change of a zone handle's lock bit made while a trap is served: the flag bytes the 68k stored into its master pointers are read first and
   the master pointers get their flag bytes again after, as the mirror does around a call into the Toolbox (classic_zone.h), so that the
   change is not undone by the next trap's reading of the master pointers. Inside a call into the Toolbox the mirror has read them already
   and publishes them when the call returns, so they are left to it. */
static void code_handle_lock(struct classic_launch *l, uint32_t handle, int lock)
{
	int published = l->mem.zone->published;

	classic_zone_absorb(l->mem.zone);
	classic_zone_set_flags(l->mem.zone, handle, CLASSIC_FLAG_LOCKED, lock ? CLASSIC_FLAG_LOCKED : 0);
	if (published)
		classic_zone_publish(l->mem.zone);
}

/* A segment that comes in unlocked (its resource's resLocked attribute is clear, or it was in memory and unlocked) is moved toward the top
   of the zone with MoveHHi before it is locked, so that the locked code does not sit in the middle of the heap, where it would keep a
   nonrelocatable block under it from growing (Inside Macintosh: Processes, Segment Manager, "Loading Code Segments"). A segment whose
   resource is resLocked was locked where the Resource Manager put it and stays there. The SegHiEnable global is not consulted (GUESS C45). */
static void code_segment_high(struct classic_launch *l, uint32_t handle)
{
	int flags, published = l->mem.zone->published;

	classic_zone_absorb(l->mem.zone);
	flags = classic_zone_get_state(l->mem.zone, handle);
	if (flags >= 0 && !(flags & CLASSIC_FLAG_LOCKED))
		classic_zone_move_hhi(l->mem.zone, handle);
	if (published)
		classic_zone_publish(l->mem.zone);
}

/* The CODE resource id as a handle of the zone, loaded: the handle the program gets from GetResource for the same resource, since a 24-bit
   program's resource handles are zone handles (classic_reshandle.h). The program's ResLoad setting is left as it was. 0 if there is none. */
static uint32_t code_zone_handle(struct classic_launch *l, int16_t id, uint32_t *size)
{
	const struct classic_carbon *c = &l->carbon.carbon;
	uint8_t program_load = classic_LMGetResLoad(&l->lm);
	int16_t current;
	void *zh;
	uint32_t handle;
	int32_t length;

	classic_LMSetResLoad(&l->lm, 1);
	classic_mirror_before(&l->mirror);
	current = c->cur_res_file(c->ctx);
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, l->carbon.app_ref);
	zh = classic24_Get1Resource((int32_t)CLASSIC_RES_CODE, id);
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, current);
	/* a segment of a second file that the program opened (get_app_code, classic_carbon_host.c) */
	if (zh == NULL)
		zh = classic24_GetResource((int32_t)CLASSIC_RES_CODE, id);
	classic_mirror_after(&l->mirror);
	classic_LMSetResLoad(&l->lm, program_load);
	if (zh == NULL)
		return 0;
	handle = cg_guest(&l->env, zh);
	length = classic_zone_handle_size(l->mem.zone, handle);
	if (length <= 0 || classic_zone_deref(l->mem.zone, handle) == 0)
		return 0;
	*size = (uint32_t)length;
	return handle;
}

/* 24-bit addressing: the zone is the heap the program's resource handles are in, so a CODE resource is a handle of the zone, and the segment
   runs from that handle's own block, which is locked while the segment is loaded (the jump table points into it) and unlocked by UnloadSeg
   (seg_release), as the Segment Loader of a Mac does. The handle is the one that the program's check-load vector gave, else the one GetResource
   gives for the same resource, so that a program that gets its CODE resources itself does not hold each one twice. Only when no handle can be
   had is the segment a copy in a nonrelocatable block, which UnloadSeg gives back. */
static int seg_load_copy(struct classic_launch *l, int16_t id, uint8_t **host, uint32_t *address, uint32_t *length)
{
	const uint8_t *data = NULL;
	uint32_t size = 0, at, handle = 0;

	if (!(l->code_hook != NULL && l->code_hook(l->code_hook_ctx, id, &data, &size, &handle)))
		handle = code_zone_handle(l, id, &size);
	if (handle == 0 && !classic_carbon_host_get_code(&l->carbon, id, &data, &size))
		return 0;
	if (size == 0)
		return 0;
	if (l->ncode == l->capcode) {
		size_t cap = l->capcode ? l->capcode * 2 : 16;
		struct classic_code_block *n = realloc(l->code, cap * sizeof *n);

		if (!n)
			return 0;
		l->code = n;
		l->capcode = cap;
	}
	if (handle != 0 && (at = classic_zone_deref(l->mem.zone, handle)) != 0 && classic_zone_owns(l->mem.zone, at)) {
		code_segment_high(l, handle);
		at = classic_zone_deref(l->mem.zone, handle);
		code_handle_lock(l, handle, 1);
		l->code[l->ncode++] = (struct classic_code_block){ id, 0, handle };
		*host = cg_host(&l->env, at);
		*address = at;
		*length = size;
		return 1;
	}
	if (data == NULL && !classic_carbon_host_get_code(&l->carbon, id, &data, &size))
		return 0;
	at = classic_zone_new_ptr(l->mem.zone, (int32_t)size, 0);
	if (!at)
		return 0;
	l->code[l->ncode++] = (struct classic_code_block){ id, at, 0 };
	*host = cg_host(&l->env, at);
	memcpy(*host, data, size);
	*address = at;
	*length = size;
	return 1;
}

/* The resources of the application's resource file that have the resPreload attribute are read into the heap when the file is opened,
   before the program runs (Inside Macintosh: More Macintosh Toolbox, Resource Manager, resource attributes), so they are low in the zone, under
   whatever the program allocates, and locked where resLocked says so. The launcher opens the file before the zone exists, so they are read when
   the first segment is loaded, before the program's first instruction; that is the program's view of a file opened at launch. */
static void preload_resources(struct classic_launch *l)
{
	enum { RES_ATTR_PRELOAD = 0x04 };  /* resPreload in the attribute byte (Inside Macintosh: More Macintosh Toolbox, Resource Manager) */
	const struct classic_carbon *c = &l->carbon.carbon;
	const struct classic_res_ops *o = &l->carbon.res;
	uint8_t program_load = classic_LMGetResLoad(&l->lm);
	int16_t current, types, t, count, i;

	l->preloaded = 1;
	if (o->get == NULL || o->get_attrs == NULL)
		return;
	classic_mirror_before(&l->mirror);
	current = c->cur_res_file(c->ctx);
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, l->carbon.app_ref);
	types = classic_carbon_host_count1_types(&l->carbon);
	for (t = 1; t <= types; t++) {
		uint32_t type = classic_carbon_host_get1_ind_type(&l->carbon, t);

		count = classic_carbon_host_count1_resources(&l->carbon, type);
		for (i = 1; i <= count; i++) {
			void *h;

			/* the attributes come from CarbonCore's handle, so a resource that is not preloaded gets no handle in the zone */
			c->set_res_load(c->ctx, 0);
			h = o->get(o->ctx, CLASSIC_RES_GET1_IND, type, i, NULL);
			c->set_res_load(c->ctx, 1);
			if (h != NULL && (o->get_attrs(o->ctx, h) & RES_ATTR_PRELOAD)) {
				classic_LMSetResLoad(&l->lm, 1);
				classic24_Get1IndResource((int32_t)type, i);
			}
		}
	}
	if (current != l->carbon.app_ref)
		c->use_res_file(c->ctx, current);
	classic_mirror_after(&l->mirror);
	classic_LMSetResLoad(&l->lm, program_load);
}

static int seg_load(void *ctx, int16_t id, uint8_t **host, uint32_t *address, uint32_t *length)
{
	struct classic_launch *l = ctx;

	if (l->mem.zone && !l->preloaded)
		preload_resources(l);
	if (l->mem.zone)
		return seg_load_copy(l, id, host, address, length);
	return classic_carbon_host_load_code(&l->carbon, id, l->img.address_limit, host, address, length);
}

static void seg_release(void *ctx, int16_t id)
{
	struct classic_launch *l = ctx;
	size_t i;

	if (l->mem.zone) {
		for (i = 0; i < l->ncode; i++)
			if (l->code[i].id == id) {
				if (l->code[i].handle != 0)  /* a CODE handle of the zone: unlocked, so that the Memory Manager may move or purge it as its attributes say */
					code_handle_lock(l, l->code[i].handle, 0);
				else
					classic_zone_dispose_ptr(l->mem.zone, l->code[i].at);
				l->code[i] = l->code[--l->ncode];
				break;
			}
		return;
	}

	classic_carbon_host_release_code(&l->carbon, id);
}

/* DARLING_M68K_MODEL: a number from enum classic_model, exactly. */
static int model_from_env(enum classic_model *model, char *why, size_t cap)
{
	static const enum classic_model all[] = { CLASSIC_MODEL_68000, CLASSIC_MODEL_68010, CLASSIC_MODEL_68020, CLASSIC_MODEL_68030,
		CLASSIC_MODEL_68040 };
	const char *v = getenv(CLASSIC_MODEL_ENV);
	char name[8];
	size_t i;

	if (!v) {
		*model = CLASSIC_DEFAULT_MODEL;
		return 1;
	}
	for (i = 0; i < sizeof all / sizeof all[0]; i++) {
		snprintf(name, sizeof name, "%d", (int)all[i]);
		if (!strcmp(v, name)) {
			*model = all[i];
			return 1;
		}
	}
	snprintf(why, cap, "%s=\"%.40s\" is not a CPU model: use 68000, 68010, 68020, 68030 or 68040", CLASSIC_MODEL_ENV, v);
	return 0;
}

/* The Unicode character of each Mac OS Roman byte from 0x80 to 0xFF (the Unicode Consortium's mapping table of Mac OS Roman; the
   Euro sign takes the place of the currency sign, $DB, as in System 8.5 and later) */
static const uint16_t mac_roman_high[128] = {
	0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1, 0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
	0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3, 0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
	0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF, 0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
	0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211, 0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
	0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB, 0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
	0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA, 0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
	0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
	0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC, 0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,
};

/* The Mac OS Roman byte of a Unicode character, or -1 when it has none */
static int mac_roman_byte(uint32_t c)
{
	unsigned i;

	if (c < 0x80)
		return (int)c;
	for (i = 0; i < 128; i++)
		if (mac_roman_high[i] == c)
			return (int)(0x80 + i);
	if (c == 0x00A4)
		return 0xDB;  /* the currency sign that the Euro sign replaced */
	return -1;
}

/* CurApName: the file name as Mac OS Roman bytes. The host's name is UTF-8 and is converted to Mac OS Roman (Inside Macintosh:
   Processes, CurApName is a Str31 in the system script); a character that Mac OS Roman does not have, or a byte that is not UTF-8,
   becomes '?', and a name over 31 bytes is cut (GUESS C51), each with a warning. */
static void app_name(const char *path, char out[NAME_MAX_BYTES + 1], struct launch_io *io)
{
	const unsigned char *p, *base = (const unsigned char *)strrchr(path, '/');
	size_t n = 0;
	int replaced = 0;

	base = base ? base + 1 : (const unsigned char *)path;
	p = base;
	while (*p && n < NAME_MAX_BYTES) {
		uint32_t c = *p;
		unsigned more = 0, k;
		int b;

		if (c >= 0xF0 && c < 0xF8) { c &= 0x07; more = 3; }
		else if (c >= 0xE0) { c &= 0x0F; more = 2; }
		else if (c >= 0xC2) { c &= 0x1F; more = 1; }
		else if (c >= 0x80) more = 4;  /* a continuation or an invalid byte */
		for (k = 0; k < more && k < 3; k++) {
			if ((p[1 + k] & 0xC0) != 0x80) { more = 4; break; }
			c = c << 6 | (p[1 + k] & 0x3F);
		}
		if (more == 4) {
			p++;
			b = -1;
		} else {
			p += 1 + more;
			b = mac_roman_byte(c);
		}
		replaced |= b < 0;
		out[n++] = b < 0 ? '?' : (char)b;
	}
	out[n] = 0;
	if (*p)
		io_warn(io, "the file name is over 31 bytes: CurApName is cut to its first 31");
	if (replaced)
		io_warn(io, "the file name has characters that Mac OS Roman does not have: CurApName shows them as '?'");
}

void classic_launch_free(struct classic_launch *l)
{
	classic_gestalt_reset();  /* the selector functions it registered run on its engine */
#ifdef CLASSIC_RUN_LOOP
	classic_driver_shutdown();
	classic_grafport_free(&l->qd);
	classic_grafport_install(NULL);
	classic_files_bind(NULL, NULL);
#endif
	if (l->set_record_heap)
		l->set_record_heap(NULL);
	if (l->mem.carbon)
		classic_mem_install(NULL);
	if (l->cfm68k)
		classic_cfm68k_free(l->cfm68k);
	free(l->cfm68k);
	free(l->code);
	classic_mem_free(&l->mem);
	classic_segload_free(&l->seg);
	classic_image_free(&l->img);
	if (l->opened_res_ref > 0)
		classic_carbon_host_close_res_file(&l->carbon, l->opened_res_ref);
	memset(l, 0, sizeof *l);
}

/* Whether the application file's data fork carries PowerPC code (classic_addressing_carries_powerpc, GUESS A2): the fork as the launcher loaded it
   (a MacBinary file's), else the file at path read in chunks that overlap by a container header less a byte, so that no header is cut */
static int carries_powerpc(const char *path, const struct cfm_file *file)
{
	enum { CHUNK = 64 * 1024, KEEP = 39 };
	uint8_t *buf;
	size_t have = 0, got;
	int found = 0;
	FILE *f;

	if (file != NULL)
		return classic_addressing_carries_powerpc(file->data, file->length);
	if ((f = fopen(path, "rb")) == NULL)
		return 0;
	if ((buf = malloc(CHUNK)) != NULL) {
		while (!found && (got = fread(buf + have, 1, CHUNK - have, f)) > 0) {
			have += got;
			found = classic_addressing_carries_powerpc(buf, have);
			if (have > KEEP) {
				memmove(buf, buf + have - KEEP, KEEP);
				have = KEEP;
			}
		}
		free(buf);
	}
	fclose(f);
	return found;
}

/* The block that the application's initialization routine receives (RT 1-35, layout GUESS L1; GUESS C106 for what locates a CFM-68K fragment): the
   container is in memory, so a copy of rseg 1's PEF container follows the block in the guest's memory for the locator to name */
static enum classic_status make_init_block(struct classic_launch *l, const struct classic_host *ch, const struct classic_res *res, const char *path, struct classic_error *err)
{
	enum { CONTAINER_AT = (CFM_INIT_BLOCK_AREA + 15) & ~15 };
	struct classic_cfm68k_rseg r;
	const char *base = strrchr(path, '/');

	if (classic_cfm68k_find(res, &r, err) != CLASSIC_OK)
		return err->status;
	if (classic_map(ch, l->img.address_limit, CONTAINER_AT + r.length, &l->init_block, err) != CLASSIC_OK)
		return err->status;
	memcpy(l->init_block.host + CONTAINER_AT, r.container, r.length);
	cfm_init_block_fill(l->init_block.host, l->init_block.address, l->init_block.address + CONTAINER_AT, r.length, base != NULL ? base + 1 : path);
	return CLASSIC_OK;
}

/* Mac OS Runtime Architectures, chapter 1: the PowerPC application is a member with that architecture, the application usage, the data
   fork locator and an update level of kIsCompleteCFrag (an update is not a fragment of its own). Of several, the first in resource order
   (GUESS L13). The two locator words hold an offset and length here. */
static int select_ppc(void *ctx, const struct classic_cfrg_member *m)
{
	struct classic_ppc_range *ppc = ctx;

	if (m->arch != CLASSIC_FOURCC('p', 'w', 'p', 'c') || m->update != 0 || m->usage != 1 || m->where != 1)
		return 0;
	ppc->found = 1;
	ppc->offset = m->type;
	ppc->length = m->id;
	return 1;
}

int classic_ppc_application(const char *path, const struct cfm_host *host, struct classic_ppc_range *ppc, FILE *err)
{
	static struct classic_carbon_host carbon;
	struct launch_io io = { host, err, path };
	struct classic_res res = { &carbon, res_get };
	struct res_guard guard;
	struct classic_error e;
	int present;
	enum classic_status st;

	res_guard_save(&guard, host);
	st = classic_carbon_host_bind(&carbon, host, &e);
	if (st == CLASSIC_OK)
		st = classic_cfrg_walk(&res, select_ppc, ppc, &present, &e);
	res_guard_restore(&guard, 0);
	return st == CLASSIC_OK ? 0 : fail(&io, e.message);
}

int classic_launch_prepare(struct classic_launch *l, const char *path, const struct cfm_file *file, const struct cfm_host *host,
	FILE *err)
{
	struct launch_io io = { host, err, path };
	struct classic_host ch = { &io, io_map, io_warn, io_low };
	struct classic_res res = { &l->carbon, res_get };
	struct desk_res desk = { .carbon = &l->carbon };
	struct classic_res desk_resources = { &desk, desk_res_get };
	struct classic_segio segio = { l, seg_at, seg_runs, seg_load, seg_release };
	struct classic_options opt = { 0 };
	struct res_guard guard;
	struct classic_error e;
	enum cfm_resfork_status rfs;
	enum classic_kind kind;
	const uint8_t *code0;
	uint32_t code0_length;
	int16_t cur_ref;
	int depth = 0;
	char name[NAME_MAX_BYTES + 1], why[CLASSIC_ERROR_MESSAGE];

	memset(l, 0, sizeof *l);
	l->opened_res_ref = -1;
	l->res_path = path;
	l->res_file = file;
	res_guard_save(&guard, host);
	rfs = cfm_resfork_open(path, file, host, why, sizeof why);
	if (rfs == CFM_RESFORK_NONE) {
		res_guard_restore(&guard, 0);
		return CLASSIC_LAUNCH_NOT_CLASSIC;
	}
	if (rfs == CFM_RESFORK_FAILED) {
		res_guard_restore(&guard, 1);
		return fail(&io, why);
	}
	if (classic_carbon_host_bind(&l->carbon, host, &e) || classic_kind(&res, &kind, &e)) {
		res_guard_restore(&guard, 1);
		return fail(&io, e.message);
	}
	if (kind == CLASSIC_KIND_PPC) {
		int present;
		enum classic_status st = classic_cfrg_walk(&res, select_ppc, &l->ppc, &present, &e);

		res_guard_restore(&guard, 1);
		return st == CLASSIC_OK ? CLASSIC_LAUNCH_NOT_CLASSIC : fail(&io, e.message);
	}
	if (kind == CLASSIC_KIND_CODE && !res_get(&l->carbon, CLASSIC_RES_CODE, 0, &code0, &code0_length)
		&& classic_carbon_host_count1_resources(&l->carbon, 0x44525652u) > 0) {
		classic_put32(desk.code0, 40);
		classic_put32(desk.code0 + 4, 0x400);
		classic_put32(desk.code0 + 8, 8);
		classic_put32(desk.code0 + 12, 32);
		classic_put16(desk.code0 + 16, 0);
		classic_put16(desk.code0 + 18, 0x4E75); /* RTS; the host never enters this jump table */
		kind = CLASSIC_KIND_DESK;
		res = desk_resources;
	} else if ((kind != CLASSIC_KIND_CODE && kind != CLASSIC_KIND_CFM68K)
		|| !res_get(&l->carbon, CLASSIC_RES_CODE, 0, &code0, &code0_length)) {
		res_guard_restore(&guard, 1);
		return CLASSIC_LAUNCH_NOT_CLASSIC;
	}
	if (!model_from_env(&l->model, why, sizeof why)) {
		res_guard_restore(&guard, 1);
		return fail(&io, why);
	}
	cur_ref = l->carbon.carbon.cur_res_file(l->carbon.carbon.ctx);
	l->carbon.app_ref = cur_ref;
	app_name(path, name, &io);
	opt = (struct classic_options){ .model = l->model, .app_name = name, .refnum = cur_ref, .res = &res,
		.addressing = getenv(CLASSIC_ADDRESSING_ENV),
		/* the data fork is read only where its answer can matter: no override, and a CPU that has 32-bit addressing */
		.carries_powerpc = getenv(CLASSIC_ADDRESSING_ENV) == NULL && l->model >= CLASSIC_MODEL_68020 && carries_powerpc(path, file) };
	if (classic_build_image(&ch, &opt, &l->img, &e)
		|| classic_segload_init(&l->seg, &ch, &l->img, &segio, &e)
		|| classic_lm_bind(&l->lm, l->img.lowmem.host, &e)) {
		classic_launch_free(l);
		res_guard_restore(&guard, 1);
		return fail(&io, e.message);
	}
	l->kind = kind;
	if (kind == CLASSIC_KIND_CFM68K) {
		struct classic_cfm68k_adapter adapter;  /* used only while the container is prepared */

		l->cfm68k = calloc(1, sizeof *l->cfm68k);
		classic_cfm68k_host_init(&adapter, &l->img, &ch);
		if (!l->cfm68k)
			classic_fail(&e, CLASSIC_ERR_HOST, "out of memory");
		if (!l->cfm68k || classic_cfm68k_load(&l->img, &res, &adapter.host, l->cfm68k, &e)) {
			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			return fail(&io, e.message);
		}
		if (make_init_block(l, &ch, &res, path, &e) != CLASSIC_OK) {
			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			return fail(&io, e.message);
		}
	}
	if (classic_gestalt_init(kind, l->model)) {
		classic_launch_free(l);
		res_guard_restore(&guard, 1);
		return fail(&io, "the Gestalt answers do not know the CPU model");
	}
	l->carbon.address_limit = l->img.address_limit;
	l->env = (struct classic_glue_env){ .base = (uint8_t *)host->guest_base, .lowmem = l->img.lowmem.address,
		.addr_mask = l->img.addr24 ? 0x00FFFFFFu : 0 };
	/* The heap is a zone of the classic layer's own: below 16 MiB for 24-bit addressing, below 2 GiB for 32-bit. That is where the RAM
	   of the Macs of the era was, and code written for them takes the top address bit for a flag and clears it from the address of a
	   block (the way 24-bit mode marked a locked block), which gives the wrong address for memory above 2 GiB. Where no such region
	   is free, a 32-bit application keeps Carbon's heap. */
	{
		struct classic_region zone;
		uint64_t want = (uint64_t)l->img.partition_size + CLASSIC_ZONE_HEADROOM;
		uint64_t limit = l->img.addr24 ? l->img.address_limit : CLASSIC_RAM_LIMIT;
		int zoned;

		/* the room under the stack, mapped with it (classic_world.c), else a region of its own */
		if (l->img.heap.length >= want) {
			zone = l->img.heap;
			/* The heap and the stack share the room between ApplZone and the globals, and SetApplLimit decides where one ends and the
			   other begins (Inside Macintosh: Memory, "Organization of Memory" and SetApplLimit): a program that keeps a small stack
			   puts ApplLimit a little under CurStackBase. The zone may therefore grow into the stack above it, all but its last
			   CLASSIC_STACK_KEPT bytes; how far it does is the program's choice, as on the Mac. */
			if (zone.address + zone.length == l->img.stack.address && l->img.stack.length > CLASSIC_STACK_KEPT)
				zone.length += l->img.stack.length - CLASSIC_STACK_KEPT;
		}
		zoned = want <= UINT32_MAX && (l->img.heap.length >= want || !classic_map(&ch, limit, (uint32_t)want, &zone, &e))
			&& !classic_mem_init_zone(&l->mem, &l->carbon.carbon, &l->env, &l->lm, l->img.partition_size, zone.address, zone.length, &e);

		if (!zoned && l->img.addr24) {
			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			return fail(&io, e.message[0] ? e.message : "the application zone does not fit below 16 MiB");
		}
		/* over a base the records, handles and code that 68k code reads are guest memory (cg_handle_data): Carbon's heap has none of it */
		if (!zoned && l->env.base != NULL) {
			char why[512];

			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			snprintf(why, sizeof why, "%s; a program in a window needs a zone",
				e.message[0] ? e.message : "the zone of the application's memory cannot be placed below 2 GiB");
			return fail(&io, why);
		}
		if (!zoned && classic_mem_init(&l->mem, &l->carbon.carbon, &l->env, &l->lm, l->img.partition_size, &e)) {
			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			return fail(&io, e.message);
		}
	}
	l->mem.rh.ops = &l->carbon.res;
	classic_mem_seam(&l->mem, &l->seam);
	l->opened_res_ref = cur_ref != guard.prev_ref ? cur_ref : -1;
	classic_mem_install(&l->mem);
	/* the records the frameworks make for the program (windows, ports, pixels, region handles) are in the zone as well */
	if (l->mem.zone && host->find_routine) {
		struct classic_record_heap heap;
		void (*set_heap)(const struct classic_record_heap *) = (void (*)(const struct classic_record_heap *))
			host->find_routine(host->ctx, "_MemorySetRecordHeap");

		if (set_heap && classic_mem_record_heap(&l->mem, &heap)) {
			set_heap(&heap);
			l->set_record_heap = set_heap;
		}
	}
	/* the classic screen, if the application gets it, is the display from now on: before the 24-bit screen block is sized, for the
	   depth that the screen gets below (1 when nothing chose one) */
	classic_screen_choose(path, file, host, name, l->img.lowmem.host, 0, 0, l->kind == CLASSIC_KIND_DESK, err, &depth);
	if (!depth)
		depth = 1;
	/* before the screen block and the record region, which a launch can do without */
	if (l->env.base != NULL && classic_map(&ch, l->img.address_limit, CLASSIC_FILES_NAMES_SIZE, &l->file_names, &e) != CLASSIC_OK) {
		classic_launch_free(l);
		res_guard_restore(&guard, 1);
		return fail(&io, e.message);
	}
	if (l->img.addr24)
		place_screen_block(&ch, host, depth);
	if (l->mem.zone)  /* the records are below 16 MiB for 24-bit addressing, below 2 GiB for 32-bit like the zone */
		place_record_region(&ch, l, host, l->img.addr24 ? 1ull << 24 : CLASSIC_RAM_LIMIT, depth);
	if (host->find_routine) {
		/* also for 24-bit addressing: the screen's memory is then the block below 16 MiB */
		cfm_host_window_ports_on_screen(host);
		cfm_host_port_bits_on_screen(host);
		cfm_host_classic_pixels(host);
	}
	/* Get1Resource probes for absent optional resources (cfrg 0, SIZE 0, SIZE 1) leave ResError at resNotFound (-192);
	   clear MemErr and ResErr so the guest enters CODE 1 with noErr. */
	l->carbon.carbon.set_mem_error(l->carbon.carbon.ctx, 0);
	l->carbon.carbon.set_res_error(l->carbon.carbon.ctx, 0);
	classic_mirror_init(&l->mirror, &l->carbon.carbon, &l->lm, &l->mem);
	/* SysMap is the reference number of the System resource file, the file below the application's own in the chain (the launcher opens the
	   System resources first); programs ask the File Manager about that access path to find the System Folder */
	if (host->find_routine) {
		typedef int16_t (*next_fn)(int16_t, int16_t *);
		next_fn next = (next_fn)host->find_routine(host->ctx, "GetNextResourceFile");
		int16_t sys = 0;

		if (next && cur_ref > 0 && next(cur_ref, &sys) == 0 && sys > 0)
			classic_LMSetSysMap(&l->lm, sys);
	}
#ifdef CLASSIC_RUN_LOOP
	/* the application's QuickDraw ports: shadow records over Darling's QuickDraw, which InitGraf points at the application's globals */
	if (classic_grafport_init(&l->qd, classic_qd_carbon_host(), &l->seam, &l->env, &e) != CLASSIC_OK) {
		classic_launch_free(l);
		res_guard_restore(&guard, 1);
		return fail(&io, e.message);
	}
	classic_grafport_install(&l->qd);
	classic_mirror_attach_qd(&l->mirror, &l->qd);
	l->mirror.menus_before = classic_menus_before;
	l->mirror.dialog_font_before = classic_dialog_font_before;
	l->mirror.menus_after = classic_menus_after;
	l->mirror.screen_before = classic_screen_before;
	l->mirror.screen_after = classic_screen_after;
	classic_menus_bind(&l->env, l->img.lowmem.host);
	bind_scrap(host, l->img.lowmem.host);
	if (host->find_routine) {
		void (*set_suspend_resume)(uint8_t) =
			(void (*)(uint8_t))host->find_routine(host->ctx, "_HIClassicSetSuspendResumeEvents");

		if (set_suspend_resume)
			set_suspend_resume(!l->img.size_found || (l->img.size_flags & CLASSIC_SIZE_ACCEPT_SUSPEND_RESUME) != 0);
	}
	classic_print_bind(l->img.lowmem.host);
	classic_init_bind(&l->env, &l->qd, l->img.a5, l->img.lowmem.host, depth);
	classic_init_screen();
	classic_windows_bind(&l->env, l->img.lowmem.host);
	classic_controls_bind(&l->env);
	classic_files_bind(&l->env, l->file_names.host);
	classic_driver_bind(&l->env, l->img.lowmem.host);
	l->fork_read = classic_fork_read;
	classic_lists_bind(&l->env);
	classic_procs_bind(&l->env);
	classic_files_publish_tables(&l->env);
	classic_files_publish_top_map(l->mem.zone, &l->env, cur_ref);
	if (classic_mouse_bind(l->img.lowmem.host, &e) != CLASSIC_OK) {
		classic_launch_free(l);
		res_guard_restore(&guard, 1);
		return fail(&io, e.message);
	}
	if (host->observe_mouse != NULL)
		host->observe_mouse(host->ctx, classic_mouse_observe);
	/* programs walk the VBL queue through low memory (Inside Macintosh: Processes, "Vertical Retrace Manager", VBLQueue), so it lives there */
	{
		uint8_t *header = classic_lowmem_at(&l->img, "VBLQueue", 10, &e);

		if (header == NULL) {
			classic_launch_free(l);
			res_guard_restore(&guard, 1);
			return fail(&io, e.message);
		}
		classic_tb_set_vbl_header(classic_tb_process(), header);
	}
	classic_vbl_bind(&l->env);
	classic_callable_install();
	{
		uint8_t *task = classic_NewPtrSysClear(14);

		if (task != NULL)
			classic_tb_set_vbl_system_task(classic_tb_process(), cg_guest(&l->env, task), task);
	}
	classic_sound_bind(&l->env);
#endif
	if (l->mem.zone)  /* the master pointers the setup made carry their flag bytes when the 68k first looks */
		classic_zone_publish(l->mem.zone);
	return 0;
}

#ifndef CLASSIC_RUN_LOOP
static void report(const struct classic_launch *l, struct launch_io *io)
{
	const struct classic_image *img = &l->img;
	uint32_t below = img->a5 - img->world.address;

	fprintf(io->err, "LaunchCFMApp: %s: classic 68k application, CPU model %d\n", io->path, (int)l->model);
	fprintf(io->err, "LaunchCFMApp: %s: A5 0x%08x, %u bytes of globals below it, jump table of %u bytes at %u(A5), start 0x%08x\n",
		io->path, img->a5, below, img->jt_length, img->jt_offset, img->pc);
	fprintf(io->err, "LaunchCFMApp: %s: stack 0x%08x to 0x%08x, ApplLimit 0x%08x\n", io->path, img->stack.address, img->stack_base,
		img->appl_limit);
	fprintf(io->err, "LaunchCFMApp: %s: partition %u bytes (minimum %u), SIZE flags 0x%04x\n", io->path, img->partition_size,
		img->partition_min, img->size_flags);
	fprintf(io->err, "LaunchCFMApp: %s: low memory at 0x%08x, dispatcher at 0x%08x, %u native stubs at 0x%08x\n", io->path,
		img->lowmem.address, img->dispatcher, img->nstubs, img->native_base);
}

#endif

/* The generated list's address of a low-memory global, for the classic Toolbox state (classic_toolbox.h) */
static int resolve_lowmem(const char *name, uint32_t size, uint32_t *address)
{
	struct classic_error e;

	return classic_lowmem_address(name, size, address, &e) == CLASSIC_OK;
}

/* The Window Manager's list of windows changed (a WindowPtr is the window's address, which is 32 bits in a PowerPC process) */
static void window_list_changed(uint32_t front)
{
	classic_tb_note_window_list(classic_tb_process(), front);
}

int classic_process_screen(const char *path, const struct cfm_file *file, const struct cfm_host *host, int carbon)
{
	const char *base = strrchr(path, '/');
	char name[NAME_MAX_BYTES + 1];

	snprintf(name, sizeof name, "%s", base != NULL ? base + 1 : path);
	return classic_screen_choose(path, file, host, name, NULL, 1, carbon, 0, stderr, NULL);
}

int classic_process_lowmem(const char *path, const struct cfm_host *host, int16_t app_refnum, FILE *err)
{
	const char *why;

	struct classic_error e;
	uint8_t *block;
	uint32_t address;
	const char *base = strrchr(path, '/');

	if (host->register_lowmem == NULL)
		return 1;
	base = base != NULL ? base + 1 : path;
	if (!host->map(host->ctx, CLASSIC_LOWMEM_SIZE, &block, &address)) {
		fprintf(err, "LaunchCFMApp: %s: cannot map the low-memory block\n", path);
		return 0;
	}
	memset(&e, 0, sizeof e);
	/* a name longer than a Mac file name's 31 bytes is cut, as CurApName of the Toolbox calls is */
	{
		char name[32];

		snprintf(name, sizeof name, "%s", base);
		if (classic_lowmem_fill_process(block, name, app_refnum, &e) != CLASSIC_OK) {
			fprintf(err, "LaunchCFMApp: %s: %s\n", path, e.message);
			return 0;
		}
	}
	/* SoundBase points to the main sound buffer of the Sound Driver, 370 words that a classic program fills with samples (an 8-bit sample in the
	   high byte of each word) or with silence, whatever Sound Manager it uses; the buffer is one page, filled with 0x80, the silence of 8-bit unsigned
	   samples (Inside Macintosh: Sound, the sound buffers) */
	{
		uint8_t *buffer;
		uint32_t buffer_at;

		if (!host->map(host->ctx, CFM_PAGE_SIZE, &buffer, &buffer_at)) {
			fprintf(err, "LaunchCFMApp: %s: cannot map the main sound buffer\n", path);
			return 0;
		}
		memset(buffer, 0x80, CFM_PAGE_SIZE);
		if (classic_lowmem_set_sound_base(block, buffer_at, &e) != CLASSIC_OK) {
			fprintf(err, "LaunchCFMApp: %s: %s\n", path, e.message);
			return 0;
		}
	}
	/* the window is the one backing store of the globals the classic Toolbox state owns (CurDirStore, WindowList, TheZone ...) */
	if ((why = classic_tb_bind_lowmem(classic_tb_process(), block, resolve_lowmem)) != NULL) {
		fprintf(err, "LaunchCFMApp: %s: %s\n", path, why);
		return 0;
	}
	if (!host->register_lowmem(host->ctx, address, CLASSIC_LOWMEM_SIZE)) {
		fprintf(err, "LaunchCFMApp: %s: cannot register the low-memory window\n", path);
		return 0;
	}
	/* WindowList in low memory follows the Window Manager's list of windows, which a program reads without a call */
	if (host->observe_windows != NULL)
		host->observe_windows(host->ctx, window_list_changed);
	/* and the mouse's globals follow the mouse, which moves where a program puts it by them */
	if (classic_mouse_bind(block, &e) != CLASSIC_OK) {
		fprintf(err, "LaunchCFMApp: %s: %s\n", path, e.message);
		return 0;
	}
#ifdef CLASSIC_RUN_LOOP
	bind_scrap(host, block);
#endif
	if (host->observe_mouse != NULL)
		host->observe_mouse(host->ctx, classic_mouse_observe);
	return 1;
}

/* Hands the documents of the launch to the application as the Finder does when they are opened with it: one AppFile record each in the
   Finder information (classic_segload_set_files), with the working directory, file type and name the launcher looked up (cfm_app_files.h) and a version
   number of 0, which Inside Macintosh gives as the only one. Returns 0, or 1 after a message to err. */
static int set_documents(struct classic_launch *l, const struct cfm_app_files *documents, struct launch_io *io)
{
	struct classic_app_file files[CLASSIC_MAX_APP_FILES];
	struct classic_error e;
	unsigned i;

	for (i = 0; i < documents->count && i < CLASSIC_MAX_APP_FILES; i++) {
		files[i] = (struct classic_app_file){ documents->file[i].vref, documents->file[i].type, 0, { 0 } };
		memcpy(files[i].name, documents->file[i].name, sizeof files[i].name);
	}
	if (classic_segload_set_files(&l->seg, files, documents->count, &e) != CLASSIC_OK) {
		fprintf(io->err, "LaunchCFMApp: %s: %s\n", io->path, e.message);
		return 1;
	}
	classic_put16(l->img.app_files.host + 4, documents->message);
	return 0;
}

int classic_launch(const char *path, const struct cfm_file *file, const struct cfm_host *host, const struct cfm_app_files *documents,
	FILE *err, struct classic_ppc_range *ppc)
{
	static struct classic_launch state;  /* the Memory Manager and the accessors point into it for the life of the process */
	static struct launch_io io;  /* as long as state: a thread of the run may use the host */
	int status;

	io = (struct launch_io){ host, err, path };
	classic_launch_free(&state);
	status = classic_launch_prepare(&state, path, file, host, err);
	if (status == CLASSIC_LAUNCH_NOT_CLASSIC)
		*ppc = state.ppc;
	if (status != 0)
		return status;
	if (documents->count > 0 && set_documents(&state, documents, &io) != 0) {
		classic_launch_free(&state);
		return 1;
	}
	state.ppc_host = host;
	/* a CFM-68K application starts at its init and main vectors (classic_run), not at CODE 0's entry, which runs into CODE 6 (CFM68K.md 7.5) */
#ifdef CLASSIC_RUN_LOOP
	/* the launcher's process is the application's: the run loop's status is the process's exit status */
	{
		static struct classic_host run_host;

		run_host = (struct classic_host){ &io, io_map, io_warn, io_low };
		return classic_run(&state, &run_host, path, err);
	}
#else
	report(&state, &io);
	fprintf(err, "LaunchCFMApp: %s: 68k run loop not built yet (task L5b)\n", path);
	return CLASSIC_EXIT_RUN_LOOP_PENDING;
#endif
}
