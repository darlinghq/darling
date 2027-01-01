/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The QuickDraw seam of the classic layer (struct classic_qd_host, classic_grafport.h) over Darling's QuickDraw, for the launcher,
   which links no framework: the functions are found by name when first called (classic_late.h).

   A Carbon port of the 32-bit slices is the CGrafPort record of Inside Macintosh: Imaging With QuickDraw, chapter 4, whose fields
   are the port's state (QDPortPrivate.h in QD), big-endian in the PowerPC process. The pen, text and colour state is therefore read
   and written in the record through the offsets of classic_grafport.h; the calls are for what the record does not say (creating
   and disposing a port, the current port, the port's bounds). */
#include "classic_mem.h"
#include "classic_qd_carbon.h"

#include "classic_be.h"
#include "classic_grafport.h"
#include "classic_late.h"
#include "classic_qd_native.h"
#include "classic_qdprocs.h"

/* QuickDraw (QDPorts.c): a world whose pixels are the system's, not a block of the program's heap */
CLASSIC_LATE_VOID(_QDPortUseColorNumbers, (void *port), (port))
CLASSIC_LATE(int16_t, _QDNewSystemGWorld, (void **world, int16_t depth, const void *bounds), (world, depth, bounds))
CLASSIC_LATE_VOID(DisposeGWorld, (void *world), (world))
CLASSIC_LATE_VOID(_QDSetClassicAddressMask, (uint32_t mask, unsigned char (*owns)(const void *)), (mask, owns))
CLASSIC_LATE_VOID(SetPort, (void *port), (port))
CLASSIC_LATE_VOID(GetPort, (void **port), (port))
CLASSIC_LATE(uint8_t, IsValidPort, (void *port), (port))
CLASSIC_LATE(void *, GetMainDevice, (void), ())
CLASSIC_LATE(void *, GetGDevice, (void), ())
CLASSIC_LATE(const void *, GetPortBitMapForCopyBits, (void *port), (port))
/* QuickDraw (QDPorts.c): for the Window Manager and this seam, a port draws into a pixel map's memory and has its format */
CLASSIC_LATE_VOID(_QDPortUsePixels, (void *port, void **pixels), (port, pixels))
CLASSIC_LATE_VOID(_QDPortSetProgramAddress, (void *port, void *address), (port, address))
CLASSIC_LATE(void *, _QDPortAtAddress, (const void *address), (address))
CLASSIC_LATE(void **, NewPixMap, (void), ())
CLASSIC_LATE_VOID(DisposePixMap, (void **pm), (pm))
CLASSIC_LATE_VOID(SetPortPix, (void **pm), (pm))
/* QuickDraw (QDPorts.c): SetPortBits for a window port; the Rect is top, left, bottom, right */
CLASSIC_LATE(uint8_t, _QDPortSetBitMap, (void *port, char *baseAddr, int16_t rowBytes, const int16_t *bounds), (port, baseAddr, rowBytes, bounds))
CLASSIC_LATE(long, GetQDGlobalsRandomSeed, (void), ())
CLASSIC_LATE_VOID(SetQDGlobalsRandomSeed, (long seed), (seed))

/* The standard bottleneck procedures of Darling's QuickDraw, which a port's record of procedures names when the application left a field
   at its standard value (classic_qdprocs.h) */
CLASSIC_LATE_VOID(StdText, (int16_t n, const void *text, struct classic_qd_point num, struct classic_qd_point den), (n, text, num, den))
CLASSIC_LATE_VOID(StdLine, (struct classic_qd_point to), (to))
CLASSIC_LATE_VOID(StdRect, (int8_t verb, const void *r), (verb, r))
CLASSIC_LATE_VOID(StdRRect, (int8_t verb, const void *r, int16_t w, int16_t h), (verb, r, w, h))
CLASSIC_LATE_VOID(StdOval, (int8_t verb, const void *r), (verb, r))
CLASSIC_LATE_VOID(StdArc, (int8_t verb, const void *r, int16_t start, int16_t arc), (verb, r, start, arc))
CLASSIC_LATE_VOID(StdPoly, (int8_t verb, void *poly), (verb, poly))
CLASSIC_LATE_VOID(StdRgn, (int8_t verb, void *rgn), (verb, rgn))
CLASSIC_LATE_VOID(StdBits, (const void *src, const void *srcr, const void *dstr, int16_t mode, void *mask), (src, srcr, dstr, mode, mask))
CLASSIC_LATE_VOID(StdComment, (int16_t kind, int16_t size, void *h), (kind, size, h))
CLASSIC_LATE(int16_t, StdTxMeas, (int16_t n, const void *text, struct classic_qd_point *num, struct classic_qd_point *den, void *info),
	(n, text, num, den, info))
CLASSIC_LATE_VOID(StdGetPic, (void *data, int16_t count), (data, count))
CLASSIC_LATE_VOID(StdPutPic, (const void *data, int16_t count), (data, count))
CLASSIC_LATE_VOID(StdOpcode, (const void *from, const void *to, uint16_t opcode, int16_t version), (from, to, opcode, version))

CLASSIC_LATE_VOID(PackBits, (void **src, void **dst, int16_t n), (src, dst, n))
CLASSIC_LATE_VOID(UnpackBits, (void **src, void **dst, int16_t n), (src, dst, n))

CLASSIC_LATE_VOID(SetPortGrafProcs, (void *port, const void *procs), (port, procs))
CLASSIC_LATE_VOID(SetPortVisibleRegion, (void *port, void *region), (port, region))
CLASSIC_LATE_VOID(SetPortClipRegion, (void *port, void *region), (port, region))

static void q_set_port_procs(void *port, const void *procs)
{
	SetPortGrafProcs(port, procs);
}

static int q_port_valid(void *port)
{
	return IsValidPort(port);
}

static uint8_t *rec(void *port)
{
	return port;
}

static void *q_new_port(void *ctx, struct classic_qd_rect *bounds, int is_color)
{
	void *world = NULL;

	(void)ctx;
	/* A classic GrafPort is a 1-bit port (Imaging With QuickDraw, "The GrafPort Record"); the port of OpenCPort keeps the screen's depth. The port
	   of OpenPort and OpenCPort draws into the screen on a Mac, with no pixel image of its own in the program's heap (Imaging With QuickDraw,
	   "Basic QuickDraw": its portBits is screenBits), so the pixels Darling gives it are the system's, not a block of the application zone, which
	   a port the size of the screen would take a large part of. */
	if (_QDNewSystemGWorld(&world, is_color ? 0 : 1, bounds) != 0)
		return NULL;
	if (!is_color)
		_QDPortUseColorNumbers(world);
	return world;
}

static void q_dispose_port(void *ctx, void *port)
{
	(void)ctx;
	DisposeGWorld(port);
}

static void q_set_port(void *ctx, void *port)
{
	(void)ctx;
	SetPort(port);
}

static void *q_get_port(void *ctx)
{
	void *port = NULL;

	(void)ctx;
	GetPort(&port);
	return port != NULL ? _QDPortAtAddress(port) : NULL;
}

static void q_set_program_address(void *ctx, void *port, void *address)
{
	(void)ctx;
	_QDPortSetProgramAddress(port, address);
}

static int q_is_valid_port(void *ctx, void *port)
{
	(void)ctx;
	return port != NULL && IsValidPort(port);
}

static struct classic_qd_rect get_rect(const uint8_t *p)
{
	return (struct classic_qd_rect){ (int16_t)classic_get16(p), (int16_t)classic_get16(p + 2), (int16_t)classic_get16(p + 4),
		(int16_t)classic_get16(p + 6) };
}

static void q_get_port_bounds(void *ctx, void *port, struct classic_qd_rect *out)
{
	(void)ctx;
	*out = get_rect(rec(port) + CLASSIC_GP_PORTRECT);
}

/* The bounds of the port's pixels, which MovePortTo and SetOrigin move (Inside Macintosh: Imaging With QuickDraw, "MovePortTo"): the
   program finds them in portBits.bounds, or in the bounds of its portPixMap. The BitMap QuickDraw gives for CopyBits has them at 6. */
static void q_get_pix_bounds(void *ctx, void *port, struct classic_qd_rect *out)
{
	const uint8_t *bits = GetPortBitMapForCopyBits(port);

	if (!bits) {
		q_get_port_bounds(ctx, port, out);
		return;
	}
	*out = get_rect(bits + 6);
}

static void q_set_port_bounds(void *ctx, void *port, const struct classic_qd_rect *r)
{
	uint8_t *p = rec(port) + CLASSIC_GP_PORTRECT;

	(void)ctx;
	classic_put16(p, (uint16_t)r->top);
	classic_put16(p + 2, (uint16_t)r->left);
	classic_put16(p + 4, (uint16_t)r->bottom);
	classic_put16(p + 6, (uint16_t)r->right);
}

static void q_set_vis_region(void *ctx, void *port, void *region_handle)
{
	(void)ctx;
	SetPortVisibleRegion(port, region_handle);
}

static void q_set_clip_region(void *ctx, void *port, void *region_handle)
{
	(void)ctx;
	SetPortClipRegion(port, region_handle);
}

static void q_get_pen_location(void *ctx, void *port, struct classic_qd_point *out)
{
	const uint8_t *p = rec(port) + CLASSIC_GP_PNLOC;

	(void)ctx;
	out->v = (int16_t)classic_get16(p);
	out->h = (int16_t)classic_get16(p + 2);
}

static void q_set_pen_location(void *ctx, void *port, struct classic_qd_point pt)
{
	uint8_t *p = rec(port) + CLASSIC_GP_PNLOC;

	(void)ctx;
	classic_put16(p, (uint16_t)pt.v);
	classic_put16(p + 2, (uint16_t)pt.h);
}

static void q_get_pen_size(void *ctx, void *port, struct classic_qd_point *out)
{
	const uint8_t *p = rec(port) + CLASSIC_GP_PNSIZE;

	(void)ctx;
	out->v = (int16_t)classic_get16(p);
	out->h = (int16_t)classic_get16(p + 2);
}

static void q_set_pen_size(void *ctx, void *port, struct classic_qd_point pt)
{
	uint8_t *p = rec(port) + CLASSIC_GP_PNSIZE;

	(void)ctx;
	classic_put16(p, (uint16_t)pt.v);
	classic_put16(p + 2, (uint16_t)pt.h);
}

#define I16_FIELD(name, off) \
	static int16_t q_get_##name(void *ctx, void *port) { (void)ctx; return (int16_t)classic_get16(rec(port) + (off)); } \
	static void q_set_##name(void *ctx, void *port, int16_t v) { (void)ctx; classic_put16(rec(port) + (off), (uint16_t)v); }
I16_FIELD(pen_mode, CLASSIC_GP_PNMODE)
I16_FIELD(pen_vis, CLASSIC_GP_PNVIS)
I16_FIELD(text_font, CLASSIC_GP_TXFONT)
I16_FIELD(text_mode, CLASSIC_GP_TXMODE)
I16_FIELD(text_size, CLASSIC_GP_TXSIZE)

static uint8_t q_get_text_face(void *ctx, void *port)
{
	(void)ctx;
	return rec(port)[CLASSIC_GP_TXFACE];
}

static void q_set_text_face(void *ctx, void *port, uint8_t face)
{
	(void)ctx;
	rec(port)[CLASSIC_GP_TXFACE] = face;
}

static void get_rgb(const uint8_t *p, struct classic_qd_rgb *out)
{
	out->red = classic_get16(p);
	out->green = classic_get16(p + 2);
	out->blue = classic_get16(p + 4);
}

static void put_rgb(uint8_t *p, const struct classic_qd_rgb *c)
{
	classic_put16(p, c->red);
	classic_put16(p + 2, c->green);
	classic_put16(p + 4, c->blue);
}

static void q_get_fore_color(void *ctx, void *port, struct classic_qd_rgb *out)
{
	(void)ctx;
	get_rgb(rec(port) + CLASSIC_CGP_RGBFGCOLOR, out);
}

static void q_set_fore_color(void *ctx, void *port, const struct classic_qd_rgb *c)
{
	(void)ctx;
	put_rgb(rec(port) + CLASSIC_CGP_RGBFGCOLOR, c);
}

static void q_get_back_color(void *ctx, void *port, struct classic_qd_rgb *out)
{
	(void)ctx;
	get_rgb(rec(port) + CLASSIC_CGP_RGBBKCOLOR, out);
}

static int32_t q_get_fg_color_index(void *ctx, void *port)
{
	(void)ctx;
	return (int32_t)classic_get32(rec(port) + CLASSIC_GP_FGCOLOR);
}

static int32_t q_get_bk_color_index(void *ctx, void *port)
{
	(void)ctx;
	return (int32_t)classic_get32(rec(port) + CLASSIC_GP_BKCOLOR);
}

static void q_set_back_color(void *ctx, void *port, const struct classic_qd_rgb *c)
{
	(void)ctx;
	put_rgb(rec(port) + CLASSIC_CGP_RGBBKCOLOR, c);
}

static int32_t q_get_rand_seed(void *ctx)
{
	(void)ctx;
	return (int32_t)GetQDGlobalsRandomSeed();
}

static void q_set_rand_seed(void *ctx, int32_t seed)
{
	(void)ctx;
	SetQDGlobalsRandomSeed(seed);
}

static int q_is_record(void *ctx, void *port)
{
	(void)ctx;
	(void)port;
	return 1;  /* every port of the 32-bit QuickDraw starts with the CGrafPort record */
}

/* The pixel map of a 1-bit image of the application: the fields of Imaging With QuickDraw, "The PixMap Record", written in the record.
   The handle the port keeps is made once per port and refilled by each call (the port remembers the handle). */
static int q_set_port_pixels(void *ctx, void *port, void **cookie, void *base, uint16_t row_bytes, const struct classic_qd_rect *bounds)
{
	void **pm = *cookie;
	uint8_t *p;

	(void)ctx;
	if (pm == NULL && (pm = NewPixMap()) == NULL)
		return 0;
	if (pm != *cookie)
		*cookie = pm;
	p = (uint8_t *)*pm;
	classic_put32(p, (uint32_t)(uintptr_t)base);
	classic_put16(p + CLASSIC_PM_ROWBYTES, (uint16_t)(0x8000u | row_bytes));
	classic_put16(p + CLASSIC_PM_BOUNDS, (uint16_t)bounds->top);
	classic_put16(p + CLASSIC_PM_BOUNDS + 2, (uint16_t)bounds->left);
	classic_put16(p + CLASSIC_PM_BOUNDS + 4, (uint16_t)bounds->bottom);
	classic_put16(p + CLASSIC_PM_BOUNDS + 6, (uint16_t)bounds->right);
	/* NewPixMap made a 1-bit indexed map of a component of 1 bit with the table of white and black (a clear bit is white) */
	{
		void *cur = NULL;

		GetPort(&cur);
		SetPort(port);
		SetPortPix(pm);
		SetPort(cur);
	}
	return 1;
}

static int q_set_record_bits(void *ctx, void *port, void *base, uint16_t row_bytes, const struct classic_qd_rect *bounds)
{
	int16_t r[4] = { (int16_t)bounds->top, (int16_t)bounds->left, (int16_t)bounds->bottom, (int16_t)bounds->right };

	(void)ctx;
	return _QDPortSetBitMap(port, (char *)base, (int16_t)row_bytes, r);
}

/* The main graphics device is a GDevice record (Imaging With QuickDraw, "The Graphics Device Record"): Darling's own, laid out as the host does (gdPMap, the
   handle of its pixel map, and gdRect: classic_qd_native.h). What the seam gives is the classic 50-byte big-endian pixel map, with guest
   addresses, and the rectangle as native numbers, in a record of its own (valid until the next call, as the callers use it at once) */
static const struct classic_glue_env *screen_env(void)
{
	static const struct classic_glue_env none;
	const struct classic_glue_env *env = classic_mem_env();

	return env != NULL ? env : &none;
}

static struct classic_qd_rect native_rect(const uint8_t *p)
{
	return (struct classic_qd_rect){ cqn_short(p), cqn_short(p + 2), cqn_short(p + 4), cqn_short(p + 6) };
}

static int q_screen_view(void *ctx, struct classic_qd_screen *out)
{
	static uint8_t pixmap[CLASSIC_PIXMAP_SIZE];
	uint8_t **device = GetMainDevice(), **pixels;

	(void)ctx;
	if (!device || !*device)
		return 0;
	pixels = cqn_pointer(*device + CQN_GD_PMAP);
	if (!pixels || !*pixels || cqn_pointer(*pixels) == NULL)
		return 0;
	cqn_pixmap_to_classic(screen_env(), *pixels, pixmap);
	if (classic_get32(pixmap) == 0)  /* the pixels are not in guest memory */
		return 0;
	out->pixmap = pixmap;
	out->rect = native_rect(*device + CQN_GD_RECT);
	return 1;
}

static int q_use_screen(void *ctx, void *port)
{
	uint8_t **device = GetMainDevice();

	(void)ctx;
	if (!device || !*device)
		return 0;
	_QDPortUsePixels(port, cqn_pointer(*device + CQN_GD_PMAP));
	return 1;
}

static const uint8_t *q_device_pixmap(void *ctx)
{
	static uint8_t pixmap[CLASSIC_PIXMAP_SIZE];
	uint8_t **device = GetGDevice(), **pixels;

	(void)ctx;
	if (!device || !*device || device == GetMainDevice())
		return NULL;
	pixels = cqn_pointer(*device + CQN_GD_PMAP);
	if (!pixels || !*pixels)
		return NULL;
	cqn_pixmap_to_classic(screen_env(), *pixels, pixmap);
	/* a map whose baseAddr is NULL in Darling's own record is a map without pixels (NewGDevice makes one, with a color table of its own) and is given,
	   as before; only a base that is not NULL and has no guest address (outside the program's memory) gives no map */
	if (classic_get32(pixmap) == 0 && cqn_pointer(*pixels) != NULL)
		return NULL;
	return pixmap;
}

static void q_set_port_pixmap(void *ctx, void *port, void *pm)
{
	void *cur = NULL;

	(void)ctx;
	GetPort(&cur);
	SetPort(port);
	SetPortPix(pm);
	SetPort(cur);
}

static void q_set_address_mask(void *ctx, uint32_t mask, unsigned char (*owns)(const void *))
{
	(void)ctx;
	_QDSetClassicAddressMask(mask, owns);
}

static void q_dispose_pixels(void *ctx, void *cookie)
{
	(void)ctx;
	DisposePixMap(cookie);
}

static const struct classic_qd_host carbon_qd = {
	.new_port = q_new_port, .dispose_port = q_dispose_port, .set_port = q_set_port, .get_port = q_get_port,
	.is_valid_port = q_is_valid_port, .set_program_address = q_set_program_address, .get_port_bounds = q_get_port_bounds, .set_port_bounds = q_set_port_bounds,
	.get_pix_bounds = q_get_pix_bounds, .set_vis_region = q_set_vis_region, .set_clip_region = q_set_clip_region,
	.get_pen_location = q_get_pen_location, .set_pen_location = q_set_pen_location, .get_pen_size = q_get_pen_size,
	.set_pen_size = q_set_pen_size, .get_pen_mode = q_get_pen_mode, .set_pen_mode = q_set_pen_mode,
	.get_pen_vis = q_get_pen_vis, .set_pen_vis = q_set_pen_vis, .get_text_font = q_get_text_font,
	.set_text_font = q_set_text_font, .get_text_face = q_get_text_face, .set_text_face = q_set_text_face,
	.get_text_mode = q_get_text_mode, .set_text_mode = q_set_text_mode, .get_text_size = q_get_text_size,
	.set_text_size = q_set_text_size, .get_fore_color = q_get_fore_color, .set_fore_color = q_set_fore_color,
	.get_back_color = q_get_back_color, .set_back_color = q_set_back_color, .get_fg_color_index = q_get_fg_color_index,
	.get_bk_color_index = q_get_bk_color_index, .get_rand_seed = q_get_rand_seed,
	.set_rand_seed = q_set_rand_seed, .is_record = q_is_record,
	.set_port_pixels = q_set_port_pixels, .dispose_pixels = q_dispose_pixels, .set_record_bits = q_set_record_bits,
	.screen_view = q_screen_view, .use_screen = q_use_screen,
	.set_port_pixmap = q_set_port_pixmap, .set_address_mask = q_set_address_mask, .device_pixmap = q_device_pixmap,
};

const struct classic_qd_host *classic_qd_carbon_host(void)
{
	static const struct classic_qdprocs_host procs = {
		.std = { (void *)StdText, (void *)StdLine, (void *)StdRect, (void *)StdRRect, (void *)StdOval, (void *)StdArc, (void *)StdPoly,
			(void *)StdRgn, (void *)StdBits, (void *)StdComment, (void *)StdTxMeas, (void *)StdGetPic, (void *)StdPutPic, (void *)StdOpcode },
		.port_valid = q_port_valid,
		.set_port_procs = q_set_port_procs,
	};

	classic_qdprocs_install(&procs);
	return &carbon_qd;
}

/* PackBits and UnpackBits of an application whose heap is a zone (the glue's second table). The two parameters are the application's own
   pointer variables, which the routine reads and advances; with 24-bit addressing such a program may have taken one from a locked handle's
   master pointer, whose high byte holds the Memory Manager's flags and which the CPU ignores (Inside Macintosh volume II, Memory Manager,
   "Master Pointers"). The routine works on copies without the flag bytes and stores the advanced addresses back with the flag bytes the
   variables had. With 32-bit addressing every bit is address (the zone is below 2 GiB, the windows' pixels may be anywhere), and the
   pointers are used as they are. */
static void bits24(void (*run)(void **, void **, int16_t), void *srcp, void *dstp, int16_t count, unsigned src_factor, unsigned dst_factor)
{
	uint8_t *sv = srcp, *dv = dstp;
	const struct classic_glue_env *env = classic_mem_env();
	uint32_t src, dst, mask = classic_mem_addr_mask();
	void *s, *d;

	if (!sv || !dv)
		return;
	src = classic_get32(sv);
	dst = classic_get32(dv);
	if (mask == 0)
		mask = 0xFFFFFFFFu;
	/* the variables hold guest addresses: Darling's routine takes host pointers, which are the guest address past the base of a window */
	/* The routine reads src_factor * count bytes at most from the source and writes dst_factor * count at most (PackBits: one and two, a literal of
	   one byte takes two; UnpackBits: two and one). A block that would pass the 4 GiB of the guest is not run: past them lie the guard page of the window
	   and then the host's own memory, and the routine is not under the engine's fault guard. The variables keep their values, as for a NULL pointer. */
	if (count > 0 && env != NULL && ((uint64_t)(src & mask) + (uint64_t)src_factor * (uint32_t)count > 0x100000000ull
		|| (uint64_t)(dst & mask) + (uint64_t)dst_factor * (uint32_t)count > 0x100000000ull))
		return;
	s = (src & mask) == 0 ? NULL : env != NULL ? (void *)cg_host(env, src & mask) : (void *)(uintptr_t)(src & mask);
	d = (dst & mask) == 0 ? NULL : env != NULL ? (void *)cg_host(env, dst & mask) : (void *)(uintptr_t)(dst & mask);
	run(&s, &d, count);
	classic_put32(sv, (src & ~mask) | ((env != NULL ? cg_guest(env, s) : (uint32_t)(uintptr_t)s) & mask));
	classic_put32(dv, (dst & ~mask) | ((env != NULL ? cg_guest(env, d) : (uint32_t)(uintptr_t)d) & mask));
}

void classic24_PackBits(void *srcp, void *dstp, int16_t count)
{
	bits24(PackBits, srcp, dstp, count, 1, 2);
}

void classic24_UnpackBits(void *srcp, void *dstp, int16_t count)
{
	bits24(UnpackBits, srcp, dstp, count, 2, 1);
}
