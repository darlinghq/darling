/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: Imaging With QuickDraw, "Customizing QuickDraw Operations" (the QDProcs and CQDProcs records, SetStdProcs,
   SetStdCProcs, the bottleneck procedures and their parameters), Inside Macintosh: PowerPC System Software, Mixed Mode Manager
   (procedure information); Multiversal QuickDraw.yaml (MIT) for the trap words and the procedure types. */
#include "classic_qdprocs.h"

#include <string.h>

#include "classic_be.h"
#include "classic_callback.h"
#include "classic_grafport_internal.h"
#include "classic_image.h"

enum { POOL = 8, RECORDS = 16, KNOWN = 8, PROCS = CLASSIC_QDPROC_COUNT, GRAFPROCS_AT = CLASSIC_GP_GRAFPROCS, NATIVE_SLOTS = 20 };

/* The trap of each standard procedure: the 68k record's field holds the address of its stub when the procedure is the standard one. The
   opcode procedure has no trap (QuickDraw's own is not reachable from 68k code), so the field is NIL, which stands for the standard one. */
static const uint16_t std_trap[PROCS] = { 0xA882, 0xA890, 0xA8A0, 0xA8AF, 0xA8B6, 0xA8BD, 0xA8C5, 0xA8D1, 0xA8EB, 0xA8F1, 0xA8ED, 0xA8EE,
	0xA8F0, 0 };

static struct classic_qdprocs_host host;
static int installed;

static struct classic_cb_slot slots[PROCS][POOL];
static unsigned cursors[PROCS];

struct qdpoint { int16_t v, h; };

#define BITMAP_BYTES 14u
#define PIXMAP_BYTES 50u

static uint32_t pt_long(struct qdpoint p)
{
	return (uint32_t)(uint16_t)p.v << 16 | (uint16_t)p.h;
}

#define BUF(i, p, n, ro) bufs[nb++] = (struct classic_cb_buf){ (i), (void *)(p), (uint32_t)(n), (ro) }

/* A procedure of the program draws for QuickDraw in the middle of a call that the program does not see into (TextEdit sets the port and
   moves the pen itself), and reads where from the current port's record: the record and thePort are brought up to date before the routine
   runs, and what it wrote into the record goes to the port after it */
static uint32_t call_proc(const struct classic_cb_slot *s, uint32_t info, const uint32_t *args, struct classic_cb_buf *bufs, unsigned nb)
{
	uint32_t result;

	classic_grafport_sync_current(classic_grafport_installed(), 1);
	result = (uint32_t)classic_cb_invoke(s, info, args, bufs, nb);
	classic_grafport_sync_current(classic_grafport_installed(), 0);
	return result;
}

static void impl_text(unsigned n, int16_t count, const void *text, struct qdpoint num, struct qdpoint den)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_TEXT][n];
	uint32_t args[4] = { (uint32_t)(uint16_t)count, cg_guest(&s->env, text), pt_long(num), pt_long(den) };
	struct classic_cb_buf bufs[1];
	unsigned nb = 0;

	if (text && count > 0)
		BUF(1, text, count, 1);
	call_proc(s, 0x3F80u, args, bufs, nb);
}

static void impl_line(unsigned n, struct qdpoint to)
{
	uint32_t args[1] = { pt_long(to) };

	call_proc(&slots[CLASSIC_QDPROC_LINE][n], 0xC0u, args, NULL, 0);
}

static void rect_proc(unsigned kind, unsigned n, int8_t verb, const void *r, uint32_t info, uint32_t a2, uint32_t a3)
{
	const struct classic_cb_slot *s = &slots[kind][n];
	uint32_t args[4] = { (uint32_t)(uint8_t)verb, cg_guest(&s->env, r), a2, a3 };
	struct classic_cb_buf bufs[1];
	unsigned nb = 0;

	if (r)
		BUF(1, r, 8, 1);
	call_proc(s, info, args, bufs, nb);
}

static void impl_rect(unsigned n, int8_t verb, const void *r) { rect_proc(CLASSIC_QDPROC_RECT, n, verb, r, 0x340u, 0, 0); }
static void impl_oval(unsigned n, int8_t verb, const void *r) { rect_proc(CLASSIC_QDPROC_OVAL, n, verb, r, 0x340u, 0, 0); }
static void impl_rrect(unsigned n, int8_t verb, const void *r, int16_t w, int16_t h)
{
	rect_proc(CLASSIC_QDPROC_RRECT, n, verb, r, 0x2B40u, (uint32_t)(uint16_t)w, (uint32_t)(uint16_t)h);
}
static void impl_arc(unsigned n, int8_t verb, const void *r, int16_t start, int16_t arc)
{
	rect_proc(CLASSIC_QDPROC_ARC, n, verb, r, 0x2B40u, (uint32_t)(uint16_t)start, (uint32_t)(uint16_t)arc);
}

static void handle_proc(unsigned kind, unsigned n, int8_t verb, void *h)
{
	const struct classic_cb_slot *s = &slots[kind][n];
	uint32_t args[2] = { (uint32_t)(uint8_t)verb, cg_guest(&s->env, h) };

	call_proc(s, 0x340u, args, NULL, 0);
}

static void impl_poly(unsigned n, int8_t verb, void *h) { handle_proc(CLASSIC_QDPROC_POLY, n, verb, h); }
static void impl_rgn(unsigned n, int8_t verb, void *h) { handle_proc(CLASSIC_QDPROC_RGN, n, verb, h); }

static void impl_bits(unsigned n, const void *src, const void *srcr, const void *dstr, int16_t mode, void *mask)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_BITS][n];
	uint32_t args[5] = { cg_guest(&s->env, src), cg_guest(&s->env, srcr), cg_guest(&s->env, dstr), (uint32_t)(uint16_t)mode,
		cg_guest(&s->env, mask) };
	struct classic_cb_buf bufs[3];
	unsigned nb = 0;

	/* the source is a BitMap, or a PixMap when the high bit of its rowBytes is set (Inside Macintosh: Imaging With QuickDraw, "CopyBits"):
	   the procedure passes it on to StdBits, which reads all of it */
	if (src)
		BUF(0, src, (classic_get16((const uint8_t *)src + 4) & 0xC000u) == 0x8000u ? PIXMAP_BYTES : BITMAP_BYTES, 1);
	if (srcr)
		BUF(1, srcr, 8, 1);
	if (dstr)
		BUF(2, dstr, 8, 1);
	call_proc(s, 0xEFC0u, args, bufs, nb);
}

static void impl_comment(unsigned n, int16_t kind, int16_t size, void *h)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_COMMENT][n];
	uint32_t args[3] = { (uint32_t)(uint16_t)kind, (uint32_t)(uint16_t)size, cg_guest(&s->env, h) };

	call_proc(s, 0xE80u, args, NULL, 0);
}

static int16_t impl_txmeas(unsigned n, int16_t count, const void *text, struct qdpoint *num, struct qdpoint *den, void *info)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_TXMEAS][n];
	uint32_t args[5] = { (uint32_t)(uint16_t)count, cg_guest(&s->env, text), cg_guest(&s->env, num), cg_guest(&s->env, den),
		cg_guest(&s->env, info) };
	struct classic_cb_buf bufs[4];
	unsigned nb = 0;

	if (text && count > 0)
		BUF(1, text, count, 1);
	if (num)
		BUF(2, num, 4, 0);
	if (den)
		BUF(3, den, 4, 0);
	if (info)
		BUF(4, info, 8, 0);
	return (int16_t)call_proc(s, 0xFFA0u, args, bufs, nb);
}

static void impl_getpic(unsigned n, void *data, int16_t count)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_GETPIC][n];
	uint32_t args[2] = { cg_guest(&s->env, data), (uint32_t)(uint16_t)count };
	struct classic_cb_buf bufs[1];
	unsigned nb = 0;

	if (data && count > 0)
		BUF(0, data, count, 0);
	call_proc(s, 0x2C0u, args, bufs, nb);
}

static void impl_putpic(unsigned n, const void *data, int16_t count)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_PUTPIC][n];
	uint32_t args[2] = { cg_guest(&s->env, data), (uint32_t)(uint16_t)count };
	struct classic_cb_buf bufs[1];
	unsigned nb = 0;

	if (data && count > 0)
		BUF(0, data, count, 1);
	call_proc(s, 0x2C0u, args, bufs, nb);
}

static void impl_opcode(unsigned n, const void *from, const void *to, uint16_t opcode, int16_t version)
{
	const struct classic_cb_slot *s = &slots[CLASSIC_QDPROC_OPCODE][n];
	uint32_t args[4] = { cg_guest(&s->env, from), cg_guest(&s->env, to), opcode, (uint32_t)(uint16_t)version };
	struct classic_cb_buf bufs[2];
	unsigned nb = 0;

	if (from)
		BUF(0, from, 8, 1);
	if (to)
		BUF(1, to, 8, 1);
	call_proc(s, 0x2BC0u, args, bufs, nb);
}

/* The native thunks: POOL of each kind, the one of slot n calling the 68k routine bound to slot n */
#define UNP(...) __VA_ARGS__
#define VOIDTHUNKS(NAME, PARAMS, ARGS) THUNKS_V(NAME, PARAMS, ARGS)
#define TV(NAME, PARAMS, ARGS, N) static void NAME##_##N PARAMS { impl_##NAME (N, UNP ARGS); }
#define THUNKS_V(NAME, PARAMS, ARGS) \
	TV(NAME, PARAMS, ARGS, 0) TV(NAME, PARAMS, ARGS, 1) TV(NAME, PARAMS, ARGS, 2) TV(NAME, PARAMS, ARGS, 3) \
	TV(NAME, PARAMS, ARGS, 4) TV(NAME, PARAMS, ARGS, 5) TV(NAME, PARAMS, ARGS, 6) TV(NAME, PARAMS, ARGS, 7) \
	static void *const NAME##_pool[POOL] = { (void *)NAME##_0, (void *)NAME##_1, (void *)NAME##_2, (void *)NAME##_3, (void *)NAME##_4, \
		(void *)NAME##_5, (void *)NAME##_6, (void *)NAME##_7 };

VOIDTHUNKS(text, (int16_t c, const void *t, struct qdpoint a, struct qdpoint b), (c, t, a, b))
VOIDTHUNKS(line, (struct qdpoint p), (p))
VOIDTHUNKS(rect, (int8_t v, const void *r), (v, r))
VOIDTHUNKS(rrect, (int8_t v, const void *r, int16_t w, int16_t h), (v, r, w, h))
VOIDTHUNKS(oval, (int8_t v, const void *r), (v, r))
VOIDTHUNKS(arc, (int8_t v, const void *r, int16_t s, int16_t a), (v, r, s, a))
VOIDTHUNKS(poly, (int8_t v, void *h), (v, h))
VOIDTHUNKS(rgn, (int8_t v, void *h), (v, h))
VOIDTHUNKS(bits, (const void *s, const void *sr, const void *dr, int16_t m, void *k), (s, sr, dr, m, k))
VOIDTHUNKS(comment, (int16_t k, int16_t z, void *h), (k, z, h))
VOIDTHUNKS(getpic, (void *d, int16_t c), (d, c))
VOIDTHUNKS(putpic, (const void *d, int16_t c), (d, c))
VOIDTHUNKS(opcode, (const void *f, const void *t, uint16_t o, int16_t v), (f, t, o, v))
#define TM(N) static int16_t txmeas_##N(int16_t c, const void *t, struct qdpoint *a, struct qdpoint *b, void *i) { return impl_txmeas(N, c, t, a, b, i); }
TM(0) TM(1) TM(2) TM(3) TM(4) TM(5) TM(6) TM(7)
static void *const txmeas_pool[POOL] = { (void *)txmeas_0, (void *)txmeas_1, (void *)txmeas_2, (void *)txmeas_3, (void *)txmeas_4,
	(void *)txmeas_5, (void *)txmeas_6, (void *)txmeas_7 };

static void *const *const pools[PROCS] = { text_pool, line_pool, rect_pool, rrect_pool, oval_pool, arc_pool, poly_pool, rgn_pool, bits_pool,
	comment_pool, txmeas_pool, getpic_pool, putpic_pool, opcode_pool };

/* The native record made for a 68k record, and what is swapped in a port */
struct native_record {
	uint32_t guest;
	int valid;
	void *proc[NATIVE_SLOTS];
};

static struct native_record records[RECORDS];
static unsigned record_cursor;

struct swapped {
	uint8_t *port;
	uint32_t guest;  /* what the application stored in the port's grafProcs */
};

static struct swapped swapped[KNOWN];
static unsigned nswapped, depth;
static uint8_t *known[KNOWN];
static unsigned nknown;

void classic_qdprocs_install(const struct classic_qdprocs_host *h)
{
	host = *h;
	installed = 1;
}

static uint32_t std_stub(const struct classic_glue_env *env, unsigned kind)
{
	if (std_trap[kind] == 0)
		return 0;
	return classic_get32(cg_host(env, env->lowmem + CLASSIC_TOOLBOX_TABLE + 4u * (std_trap[kind] & 0x3FFu)));
}

/* Whether the whole record at guest can be read. The grafProcs field of a port record is read at every trap, not only when QuickDraw draws in
   the port, and the record of a port the program never closed (one that was a local variable, or a block it freed) holds whatever the memory
   holds now: a field that is not the address of a readable record stands for no record. */
static int record_readable(const struct classic_glue_env *env, uint32_t guest, unsigned bytes)
{
	uint32_t v;

	if (env->read_guest == NULL)
		return 1;
	return env->read_guest((void *)env, guest, 4, &v) && env->read_guest((void *)env, guest + bytes - 4u, 4, &v);
}

static struct native_record *native_for(const struct classic_glue_env *env, uint32_t guest, int color)
{
	struct native_record *r = NULL;
	const uint8_t *src = cg_ptr(env, guest);
	unsigned i;

	if (!record_readable(env, guest, 4u * (color ? PROCS : PROCS - 1u)))
		return NULL;
	for (i = 0; i < RECORDS; i++)
		if (records[i].valid && records[i].guest == guest)
			r = &records[i];
	if (!r) {
		r = &records[record_cursor++ % RECORDS];
		r->guest = guest;
		r->valid = 1;
	}
	memset(r->proc, 0, sizeof r->proc);
	for (i = 0; i < (color ? PROCS : PROCS - 1u); i++) {
		uint32_t a = classic_get32(src + 4u * i);

		if (env->addr_mask && a != 0xFFFFFFFFu)
			a &= env->addr_mask;
		/* $FFFFFFFF is not the address of a routine: a program may fill the fields it expects nothing to use with it */
		if (a == 0 || a == 0xFFFFFFFFu || a == std_stub(env, i))
			r->proc[i] = host.std[i];
		else
			r->proc[i] = classic_cb_bind(slots[i], pools[i], POOL, &cursors[i], env, a);
	}
	if (!color)
		r->proc[PROCS - 1] = host.std[PROCS - 1];
	return r;
}

const void *const *classic_qdprocs_native_record(uint32_t guest)
{
	unsigned i;

	for (i = 0; i < RECORDS; i++)
		if (records[i].valid && records[i].guest == guest)
			return (const void *const *)records[i].proc;
	return NULL;
}

static int is_native_field(uint32_t field)
{
	unsigned i;

	for (i = 0; i < RECORDS; i++)
		if (records[i].valid && (uint32_t)(uintptr_t)records[i].proc == field)
			return 1;
	return 0;
}

static void swap_in(const struct classic_glue_env *env, uint8_t *port)
{
	uint32_t field = classic_get32(port + GRAFPROCS_AT);
	struct native_record *r;
	unsigned i;
	int color = (classic_get16(port + CLASSIC_CGP_PORTVERSION) & CLASSIC_CGRAFPORT_MASK) == CLASSIC_CGRAFPORT_MASK;

	for (i = 0; i < nswapped; i++)
		if (swapped[i].port == port)
			return;
	if (field == 0 || is_native_field(field) || nswapped == KNOWN)
		return;
	if ((r = native_for(env, field, color)) == NULL)
		return;
	swapped[nswapped++] = (struct swapped){ port, field };
	classic_put32(port + GRAFPROCS_AT, (uint32_t)(uintptr_t)r->proc);
	for (i = 0; i < nknown; i++)
		if (known[i] == port)
			return;
	if (nknown < KNOWN)
		known[nknown++] = port;
}

void classic_qdprocs_port(const struct classic_glue_env *env, void *port, uint32_t record, int color)
{
	struct native_record *r = NULL;

	if (!installed || !host.set_port_procs || !port)
		return;
	if (record != 0)
		r = native_for(env, record, color);
	host.set_port_procs(port, r ? r->proc : NULL);
}

void classic_qdprocs_enter(const struct classic_glue_env *env, uint8_t *current_port)
{
	unsigned i;

	if (!installed)
		return;
	depth++;
	if (current_port)
		swap_in(env, current_port);
	for (i = 0; i < nknown; i++) {
		if (host.port_valid && !host.port_valid(known[i])) {
			known[i] = known[--nknown];
			i--;
			continue;
		}
		swap_in(env, known[i]);
	}
}

void classic_qdprocs_leave(void)
{
	unsigned i;

	if (!installed || depth == 0)
		return;
	if (--depth != 0)
		return;
	for (i = 0; i < nswapped; i++) {
		if (host.port_valid && !host.port_valid(swapped[i].port))
			continue;
		if (is_native_field(classic_get32(swapped[i].port + GRAFPROCS_AT)))
			classic_put32(swapped[i].port + GRAFPROCS_AT, swapped[i].guest);
	}
	nswapped = 0;
}

static void fill_std(const struct classic_glue_env *env, uint8_t *rec, unsigned count)
{
	unsigned i;

	for (i = 0; i < count; i++)
		classic_put32(rec + 4u * i, std_stub(env, i));
}

void classic_SetStdProcs(void *procs)
{
	if (procs)
		fill_std(classic_grafport_active()->env, procs, PROCS - 1);
}

void classic_SetStdCProcs(void *procs)
{
	if (procs) {
		memset(procs, 0, 80);
		fill_std(classic_grafport_active()->env, procs, PROCS);
	}
}
