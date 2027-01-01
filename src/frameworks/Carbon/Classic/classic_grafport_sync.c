/* SPDX-License-Identifier: GPL-3.0-only */
/* Two-way synchronization between 68k shadow GrafPort/CGrafPort memory and Carbon QuickDraw ports.
   Sources: Inside Macintosh: Imaging With QuickDraw, ch. 2 and ch. 4; Darling QD.h / QDPortState.c. */
#include "classic_grafport_internal.h"
#include "classic_qdprocs.h"

#include <stdint.h>
#include <string.h>

static struct classic_qd_point get_pt(const uint8_t *p)
{
	return (struct classic_qd_point){ (int16_t)classic_get16(p), (int16_t)classic_get16(p + 2) };
}

static void put_pt(uint8_t *p, struct classic_qd_point pt)
{
	classic_put16(p, (uint16_t)pt.v);
	classic_put16(p + 2, (uint16_t)pt.h);
}

static struct classic_qd_rgb get_rgb(const uint8_t *p)
{
	return (struct classic_qd_rgb){ classic_get16(p), classic_get16(p + 2), classic_get16(p + 4) };
}

static void put_rgb(uint8_t *p, struct classic_qd_rgb c)
{
	classic_put16(p, c.red);
	classic_put16(p + 2, c.green);
	classic_put16(p + 4, c.blue);
}

static int rect_eq(struct classic_qd_rect a, struct classic_qd_rect b)
{
	return a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right;
}

static int pt_eq(struct classic_qd_point a, struct classic_qd_point b)
{
	return a.v == b.v && a.h == b.h;
}

static int rgb_eq(struct classic_qd_rgb a, struct classic_qd_rgb b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

#define SYNC_I16(off, fld, getter, setter) do { \
	int16_t v = (int16_t)classic_get16(s + (off)); \
	if (v != e->base.fld) { \
		if (q->setter) q->setter(q->ctx, cp, v); \
		e->base.fld = v; \
	} else if (pull && q->getter) { \
		v = q->getter(q->ctx, cp); \
		classic_put16(s + (off), (uint16_t)v); \
		e->base.fld = v; \
	} \
} while (0)

#define SYNC_PT(off, fld, getter, setter) do { \
	struct classic_qd_point pt = get_pt(s + (off)); \
	if (!pt_eq(pt, e->base.fld)) { \
		if (q->setter) q->setter(q->ctx, cp, pt); \
		e->base.fld = pt; \
	} else if (pull && q->getter) { \
		q->getter(q->ctx, cp, &pt); \
		put_pt(s + (off), pt); \
		e->base.fld = pt; \
	} \
} while (0)

/* A color number the program stored goes to QuickDraw (where it takes one); QuickDraw's goes to the record when it has changed, so that
   what a program stored itself stays until a call sets the color */
#define SYNC_COLOR_INDEX(off, fld, qd, getter, setter) do { \
	int32_t v = (int32_t)classic_get32(s + (off)); \
	if (v != e->base.fld) { \
		if (q->setter) q->setter(q->ctx, cp, v); \
		e->base.fld = v; \
	} else if (pull && q->getter) { \
		v = q->getter(q->ctx, cp); \
		if (v != e->base.qd) { \
			classic_put32(s + (off), (uint32_t)v); \
			e->base.fld = e->base.qd = v; \
		} \
	} \
} while (0)

#define SYNC_RGB(off, fld, getter, setter) do { \
	struct classic_qd_rgb c = get_rgb(s + (off)); \
	if (!rgb_eq(c, e->base.fld)) { \
		if (q->setter) q->setter(q->ctx, cp, &c); \
		e->base.fld = c; \
	} else if (pull && q->getter) { \
		q->getter(q->ctx, cp, &c); \
		put_rgb(s + (off), c); \
		e->base.fld = c; \
	} \
} while (0)

/* A color port draws into the pixel map that its portPixMap leads to (Inside Macintosh: Imaging With QuickDraw, ch. 4, "The Color Graphics
   Port" and "SetPortPix"): a program may edit the map's fields (its way to an offscreen image before offscreen worlds: baseAddr, rowBytes,
   bounds) or store a handle to a map of its own. The Carbon port takes the map over when it differs from what it was last given. A map that
   cannot hold its rows is left alone, as one the program has not finished filling in, and so is a handle or a map in memory that is not
   mapped. */
/* Whether the len bytes at a guest address are mapped. The record's portPixMap may be stale: a record in a stack frame that has returned
   or in a block the program has disposed of, which the program never closed, is memory the program uses for something else by now, and the
   handle and the master pointer read from it can be anything. Without a way to ask, every address is taken as mapped. */
static int guest_mapped(const struct classic_grafport *gp, uint32_t address, uint32_t len)
{
	uint32_t v;

	if (!gp->env->read_guest)
		return 1;
	return len != 0 && address <= UINT32_MAX - (len - 1) && gp->env->read_guest((void *)gp->env, address, 1, &v)
		&& gp->env->read_guest((void *)gp->env, address + len - 1, 1, &v);
}

/* The bytes at a guest address that a record holds (a handle, a master pointer, a base address): an address below 64 KiB is in the low-memory
   block, as for the 68k, not at the host's own page zero (classic_glue.h, cg_ptr) */
static uint8_t *record_host(const struct classic_grafport *gp, uint32_t address)
{
	return cg_host(gp->env, address < CLASSIC_GLUE_LOWMEM_SIZE ? address + gp->env->lowmem : address);
}

static void take_pixmap(struct classic_grafport *gp, struct classic_grafport_entry *e)
{
	uint8_t map[CLASSIC_PIXMAP_SIZE];
	struct classic_qd_rect b;
	uint32_t mask = gp->env->addr_mask ? gp->env->addr_mask : 0xFFFFFFFFu;
	uint32_t handle = classic_get32(e->shadow_host + CLASSIC_CGP_PORTPIXMAP) & mask;
	uint32_t address, base;
	uint16_t row_bytes, depth;

	if (!gp->qd->set_port_pixmap || !handle || !guest_mapped(gp, handle, 4))
		return;
	address = classic_get32(record_host(gp, handle)) & mask;
	if (!address || !guest_mapped(gp, address, CLASSIC_PIXMAP_SIZE))
		return;
	memcpy(map, record_host(gp, address), sizeof map);
	base = classic_get32(map) & mask;
	classic_put32(map, base);
	if (memcmp(map, e->aux + CLASSIC_AUX_CGRAF_TAKEN, sizeof map) == 0)
		return;
	row_bytes = classic_get16(map + CLASSIC_PM_ROWBYTES) & 0x3FFFu;
	depth = classic_get16(map + CLASSIC_PM_PIXELSIZE);
	b = classic_gp_get_rect(map + CLASSIC_PM_BOUNDS);
	if (!base || !(depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 || depth == 32) || b.right <= b.left
		|| b.bottom <= b.top || (int32_t)(b.right - b.left) * depth > (int32_t)row_bytes * 8)
		return;
	memcpy(e->aux + CLASSIC_AUX_CGRAF_TAKEN, map, sizeof map);
	classic_put32(e->aux + CLASSIC_AUX_CGRAF_HANDLE, cg_guest(gp->env, e->aux + CLASSIC_AUX_CGRAF_TAKEN));
	gp->qd->set_port_pixmap(gp->qd->ctx, e->carbon_port, e->aux + CLASSIC_AUX_CGRAF_HANDLE);
}

/* A GrafPort draws into the BitMap of its portBits field, which SetPortBits sets and a program may also write (Inside Macintosh: Imaging
   With QuickDraw, ch. 2, "The GrafPort Record" and "SetPortBits"). The Carbon port takes it over when it differs from what it was last
   given: the screen's BitMap gives the port the screen's pixels again, any other one bit a pixel. A BitMap without a base address or that
   cannot hold its rows is left alone, as one the program has not finished filling in. */
void classic_grafport_take_bits(struct classic_grafport *gp, struct classic_grafport_entry *e)
{
	const struct classic_qd_host *q = gp->qd;
	const uint8_t *bits = e->shadow_host + CLASSIC_GP_PORTBITS;
	struct classic_qd_screen screen;
	struct classic_qd_rect b;
	uint32_t base;
	uint16_t row_bytes;

	if (memcmp(bits, e->bits_taken, CLASSIC_BITMAP_SIZE) == 0)
		return;
	base = classic_get32(bits);
	if (gp->env->addr_mask)
		base &= gp->env->addr_mask;
	row_bytes = classic_get16(bits + 4);
	b = classic_gp_get_rect(bits + 6);
	if (!base || (row_bytes & 0xC000u) != 0 || b.right <= b.left || b.bottom <= b.top || (b.right - b.left + 7) / 8 > row_bytes)
		return;
	if (q->screen_view && q->use_screen && q->screen_view(q->ctx, &screen) && base == classic_get32(screen.pixmap)) {
		if (!q->use_screen(q->ctx, e->carbon_port))
			return;
	} else if (!q->set_port_pixels
		|| !q->set_port_pixels(q->ctx, e->carbon_port, &e->pixels_cookie, record_host(gp, base), row_bytes, &b)) {
		return;
	}
	memcpy(e->bits_taken, bits, CLASSIC_BITMAP_SIZE);
	e->base.pix_bounds = b;
}

/* The visible and clip regions are the port's: a program may change them through the record with the region routines, which work on the
   handles of the record (Inside Macintosh: Imaging With QuickDraw, "The CGrafPort Record") */
static void take_region(struct classic_grafport *gp, void *cp, void *handle, uint32_t *taken,
	void (*set)(void *ctx, void *port, void *region_handle))
{
	uint32_t sum = classic_grafport_region_sum(gp, handle);

	if (sum == *taken || !set)
		return;
	*taken = sum;
	if (sum)
		set(gp->qd->ctx, cp, handle);
}

void classic_grafport_sync_entry(struct classic_grafport *gp, struct classic_grafport_entry *e, int pull)
{
	const struct classic_qd_host *q = gp->qd;
	uint8_t *s = e->shadow_host;
	void *cp = e->carbon_port;
	struct classic_qd_rect old_pr = e->base.port_rect, old_pb = e->base.pix_bounds;
	struct classic_qd_rect r = classic_gp_get_rect(s + CLASSIC_GP_PORTRECT);
	uint8_t v8;
	uint32_t u32;

	take_region(gp, cp, e->vis_rgn, &e->vis_taken, q->set_vis_region);
	take_region(gp, cp, e->clip_rgn, &e->clip_taken, q->set_clip_region);
	if (!e->is_color)
		classic_grafport_take_bits(gp, e);
	else if (e->aux)
		take_pixmap(gp, e);
	if (!rect_eq(r, e->base.port_rect)) {
		if (q->set_port_bounds) q->set_port_bounds(q->ctx, cp, &r);
		e->base.port_rect = r;
	} else if (pull && q->get_port_bounds) {
		q->get_port_bounds(q->ctx, cp, &r);
		classic_gp_put_rect(s + CLASSIC_GP_PORTRECT, r);
		e->base.port_rect = r;
	}
	/* A BitMap the program gave the port that it has not finished filling in (no base address yet) is not the port's yet: its bounds stay
	   as the program set them, not those of the pixels the port still draws into */
	if (pull && q->get_pix_bounds && (e->is_color || memcmp(s + CLASSIC_GP_PORTBITS, e->bits_taken, CLASSIC_BITMAP_SIZE) == 0)) {
		q->get_pix_bounds(q->ctx, cp, &r);
		if (e->is_color) {
			if (e->aux) {
				classic_gp_put_rect(e->aux + CLASSIC_AUX_CGRAF_PIXMAP + CLASSIC_PM_BOUNDS, r);
				classic_gp_put_rect(e->aux + CLASSIC_AUX_CGRAF_TAKEN + CLASSIC_PM_BOUNDS, r);
			}
		} else {
			classic_gp_put_rect(s + CLASSIC_GP_PORTBITS_BOUNDS, r);
			classic_gp_put_rect(e->bits_taken + 6, r);
		}
		e->base.pix_bounds = r;
		if (e->vis_rgn && (e->base.port_rect.left - old_pr.left) == (r.left - old_pb.left)
			&& (e->base.port_rect.top - old_pr.top) == (r.top - old_pb.top)
			&& (r.left != old_pb.left || r.top != old_pb.top)) {
			uint8_t *rgn = classic_grafport_region(gp, e->vis_rgn);
			int16_t dh = (int16_t)(r.left - old_pb.left), dv = (int16_t)(r.top - old_pb.top);

			if (rgn) {
				struct classic_qd_rect vr = classic_gp_get_rect(rgn + 2);

				classic_grafport_set_region(gp, e->vis_rgn, (struct classic_qd_rect){
					(int16_t)(vr.top + dv), (int16_t)(vr.left + dh),
					(int16_t)(vr.bottom + dv), (int16_t)(vr.right + dh) });
				e->vis_taken = classic_grafport_region_sum(gp, e->vis_rgn);
			}
		}
	}
	SYNC_PT(CLASSIC_GP_PNLOC, pn_loc, get_pen_location, set_pen_location);
	SYNC_PT(CLASSIC_GP_PNSIZE, pn_size, get_pen_size, set_pen_size);
	SYNC_I16(CLASSIC_GP_PNMODE, pn_mode, get_pen_mode, set_pen_mode);
	SYNC_I16(CLASSIC_GP_PNVIS, pn_vis, get_pen_vis, set_pen_vis);
	SYNC_I16(CLASSIC_GP_TXFONT, tx_font, get_text_font, set_text_font);
	v8 = s[CLASSIC_GP_TXFACE];
	if (v8 != e->base.tx_face) {
		if (q->set_text_face) q->set_text_face(q->ctx, cp, v8);
		e->base.tx_face = v8;
	} else if (pull && q->get_text_face) {
		v8 = q->get_text_face(q->ctx, cp);
		s[CLASSIC_GP_TXFACE] = v8;
		e->base.tx_face = v8;
	}
	SYNC_I16(CLASSIC_GP_TXMODE, tx_mode, get_text_mode, set_text_mode);
	SYNC_I16(CLASSIC_GP_TXSIZE, tx_size, get_text_size, set_text_size);
	u32 = classic_get32(s + CLASSIC_GP_GRAFPROCS);
	if (u32 != e->base.graf_procs) {
		if (q->set_graf_procs) q->set_graf_procs(q->ctx, cp, u32);
		e->base.graf_procs = u32;
	} else if (pull && q->get_graf_procs) {
		u32 = q->get_graf_procs(q->ctx, cp);
		classic_put32(s + CLASSIC_GP_GRAFPROCS, u32);
		e->base.graf_procs = u32;
	}
	if (e->is_color) {
		SYNC_RGB(CLASSIC_CGP_RGBFGCOLOR, fg_rgb, get_fore_color, set_fore_color);
		SYNC_RGB(CLASSIC_CGP_RGBBKCOLOR, bk_rgb, get_back_color, set_back_color);
		SYNC_I16(CLASSIC_CGP_PNLOCHFRAC, pn_loc_h_frac, get_frac_hpen, set_frac_hpen);
		if (pull && q->get_ch_extra) {
			int16_t ce = q->get_ch_extra(q->ctx, cp);
			classic_put16(s + CLASSIC_CGP_CHEXTRA, (uint16_t)ce);
			e->base.ch_extra = ce;
		}
	}
	/* after the colors themselves, which give these their values */
	SYNC_COLOR_INDEX(CLASSIC_GP_FGCOLOR, fg_index, fg_qd, get_fg_color_index, set_fg_color_index);
	SYNC_COLOR_INDEX(CLASSIC_GP_BKCOLOR, bk_index, bk_qd, get_bk_color_index, set_bk_color_index);
}

/* qd.randSeed against Carbon's seed. Before a trap, a value the 68k stored in the slot goes to Carbon; after it, Carbon's seed (Random
   advanced it) goes to the slot. */
static void rand_seed_before(struct classic_grafport *gp)
{
	int32_t v;

	if (!gp->rand_seed_slot || !gp->qd->set_rand_seed)
		return;
	v = (int32_t)classic_get32(gp->rand_seed_slot);
	if (v != gp->rand_seed_base) {
		gp->qd->set_rand_seed(gp->qd->ctx, v);
		gp->rand_seed_base = v;
	}
}

static void rand_seed_after(struct classic_grafport *gp)
{
	if (!gp->rand_seed_slot || !gp->qd->get_rand_seed)
		return;
	gp->rand_seed_base = gp->qd->get_rand_seed(gp->qd->ctx);
	classic_put32(gp->rand_seed_slot, (uint32_t)gp->rand_seed_base);
}

/* The Carbon ports behind the program's own port records draw through the procedures the records name: any trap may draw into any of
   them (a TextEdit record draws into its inPort, which need not be the current port) */
static void port_procs(struct classic_grafport *gp)
{
	size_t i;

	for (i = 0; i < gp->count; i++) {
		struct classic_grafport_entry *e = &gp->entries[i];
		uint32_t record;

		if (gp->qd->is_valid_port && !gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port))
			continue;
		record = classic_get32(e->shadow_host + CLASSIC_GP_GRAFPROCS);
		if (gp->env->addr_mask)
			record &= gp->env->addr_mask;
		classic_qdprocs_port(gp->env, e->carbon_port, record, e->is_color);
	}
}

void classic_grafport_sync_current(struct classic_grafport *gp, int pull)
{
	struct classic_grafport_entry *e;
	void *cur;

	if (!gp || !gp->qd)
		return;
	cur = gp->qd->get_port(gp->qd->ctx);
	e = classic_grafport_find_carbon(gp, cur);
	if (e && (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, cur)))
		classic_grafport_sync_entry(gp, e, pull);
	classic_grafport_update_slot(gp);
}

void classic_grafport_before(struct classic_grafport *gp)
{
	struct classic_grafport_entry *e;

	if (!gp || !gp->qd)
		return;
	rand_seed_before(gp);
	{
		void *cur = gp->qd->get_port(gp->qd->ctx);

		/* the port's bottleneck procedures (the 68k routines of its QDProcs) are for Darling's QuickDraw to call while the trap runs */
		classic_qdprocs_enter(gp->env, classic_grafport_is_record(gp, cur) ? cur : NULL);
	}
	port_procs(gp);
	e = classic_grafport_find_carbon(gp, gp->qd->get_port(gp->qd->ctx));
	if (e && gp->qd->is_valid_port && !gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port)) {
		e->owns_carbon = 0;
		classic_grafport_remove(gp, e);
		classic_grafport_update_slot(gp);
		return;
	}
	if (e)
		classic_grafport_sync_entry(gp, e, 0);
}

void classic_grafport_after(struct classic_grafport *gp)
{
	void *cur;
	struct classic_grafport_entry *e;

	if (!gp || !gp->qd)
		return;
	classic_qdprocs_leave();
	rand_seed_after(gp);
	cur = gp->qd->get_port(gp->qd->ctx);
	e = classic_grafport_find_carbon(gp, cur);
	if (e && gp->qd->is_valid_port && !gp->qd->is_valid_port(gp->qd->ctx, cur)) {
		e->owns_carbon = 0;
		classic_grafport_remove(gp, e);
		e = NULL;
		cur = NULL;
	}
	if (e)
		classic_grafport_sync_entry(gp, e, 1);
	else if (cur && !classic_grafport_is_record(gp, cur) && (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, cur)))
		classic_grafport_wrap(gp, cur, NULL, 1, 0);  /* a port that is its own record (a window, an offscreen world) needs no shadow */
	classic_grafport_update_slot(gp);
}
